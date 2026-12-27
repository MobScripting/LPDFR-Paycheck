// Paycheck: pays you for your time on duty in LPDFR's career mode. A wage by rank every ten minutes, into your bank
// account or your wallet, with fines after a hearing that goes against you. In uniform you keep your own money: the
// officer's wallet is matched to yours. Three rows in the police menu (under Plugins): where pay goes, what you're owed,
// and the shared wallet. The rules are in payrules.h, payout.h and walletmatch.h.
// Build: build.bat (or build.sh) in the project folder, then put build\Paycheck.dll in mods\lpdfr\plugins.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "natives.h" // ViceHook's SDK

#include "../sdk/lpdfr/lpdfr.hpp"
#include "payout.h"
#include "careerfile.h"
#include "ledger.h"

#include <algorithm>
#include <cmath>

using payrules::Ruling;

namespace
{
#ifdef PAYCHECK_TEST
constexpr int kSpeed = 10; // for trying it out: a paycheck every minute, and idle after 30 seconds
#else
constexpr int kSpeed = 1;
#endif

constexpr double kReadEvery = 1, kSaveEvery = 60, kMatchEvery = 0.25; // seconds
constexpr double kBackPayAfter = 10;              // into a shift
constexpr double kChangeBackFor = 5;              // after a shift: how long to wait for your own character
constexpr double kUnreadFor = 20;                 // on duty: a new career's file is first saved a little into the shift

HMODULE g_self;
Ledger g_ledger;
CareerView g_career; // as last read
CareerView g_before; // the last reading that worked: what a hearing is told by
payrules::Clock g_clock;
payout::Payer g_payer;
payout::Door g_door;        // the game's money
payout::Door g_uniformDoor; // the same, but the wallet is the shared one
walletmatch::Match g_match;
bool g_bankAsked = true;  // the payment under way began with the bank
Ped g_payee;              // who it is being paid to
bool g_payDue = false;    // pay what is owed as soon as it's allowed
bool g_touched = false;   // a key or button since the last frame
int g_shiftPay = 0, g_shiftFine = 0;

// A pay card waits for its payment, so it can say where the money went.
struct Card
{
  std::string title;
  std::vector<std::string> lines;
};
std::optional<Card> g_card;

// LPDFR shows one card at a time, its own included: ours wait their turn, so they don't replace the end-of-watch
// summary or a hearing's outcome.
constexpr double kCardFor = 8.5, kSummaryFor = 10.5, kHearingFor = 12.5; // seconds on screen, and a little more
std::vector<Card> g_cards;
double g_cardsFrom = 0;

double seconds()
{
  static const double perTick = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1.0 / double(f.QuadPart);
  }();
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return double(t.QuadPart) * perTick;
}

std::string dollars(int n)
{
  std::string s = std::to_string(n);
  for (int at = int(s.size()) - 3; at > 0; at -= 3)
    s.insert(size_t(at), ",");
  return "$" + s;
}

// ---- Files ----
std::wstring wide(const std::string& s)
{
  std::wstring w(s.size(), L'\0');
  w.resize(size_t(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), &w[0], int(w.size()))));
  return w;
}

std::wstring ledgerPath()
{
  return wide(lpdfr::pluginDir()) + L"Paycheck.ini";
}

std::wstring careerPath() // one folder up from plugins
{
  std::wstring dir = wide(lpdfr::pluginDir());
  while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/'))
    dir.pop_back();
  return dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"career.ini";
}

// The whole file, let go of at once: LPDFR saves its own by replacing them, which an open file would stop.
std::optional<std::string> readFile(const std::wstring& path)
{
  const HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE)
    return std::nullopt;
  std::string text;
  char buf[4096];
  DWORD got = 0;
  BOOL ok = FALSE;
  while ((ok = ReadFile(h, buf, sizeof(buf), &got, nullptr)) != FALSE && got > 0)
    text.append(buf, got);
  CloseHandle(h);
  return ok ? std::optional<std::string>(std::move(text)) : std::nullopt;
}

// Written beside itself, then moved into place: a crash can't leave half of it.
void saveLedger()
{
  g_ledger.worked = g_clock.worked;
  g_ledger.wallets = g_match.kept();
  const std::wstring path = ledgerPath(), next = path + L".tmp";
  const std::string text = writeLedger(g_ledger);
  const HANDLE h = CreateFileW(next.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  bool ok = h != INVALID_HANDLE_VALUE;
  if (ok)
  {
    DWORD put = 0;
    ok = WriteFile(h, text.data(), DWORD(text.size()), &put, nullptr) && put == text.size();
    CloseHandle(h);
    ok = ok && MoveFileExW(next.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
  }
  if (!ok)
    lpdfr::log(g_self, "couldn't save Paycheck.ini (Windows error " + std::to_string(GetLastError()) + ")");
}

// ---- The player ----
void onKey(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL isUpNow)
{
  if (!isUpNow)
    g_touched = true;
}

// Your own character (Lucia or Jason), not the officer LPDFR has you play in uniform. The officer has a wallet of their
// own, which is gone with them: money paid straight into it never reaches you (seen in the game).
uint64_t ownCharacter(const Ped& me) // which one, or 0
{
  const uint64_t model = me.valid() ? vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, me) : 0; // GET_ENTITY_MODEL, all 64 bits
  return model == 0x6B13B6B43F959856ull || model == 0xFBF1DAE41545B75Dull ? model : 0;     // player_story000_00 and _01
}

// Did the player do something since the last frame: a key, a button, a stick, the mouse, or half a metre of ground?
bool active(const Ped& me)
{
  bool did = g_touched;
  g_touched = false;

  VhPad pad{};
  const auto pushed = [](SHORT v) { return v > 8192 || v < -8192; };
  if (getPadState(&pad))
    did = did || pad.buttons || pad.leftTrigger > 64 || pad.rightTrigger > 64 || pushed(pad.thumbLX) ||
          pushed(pad.thumbLY) || pushed(pad.thumbRX) || pushed(pad.thumbRY);

  static VhMouse s_mouse{};
  VhMouse mouse{};
  mouse.size = sizeof(mouse);
  if (getMouseState(&mouse))
  {
    did = did || mouse.buttons || mouse.wheel != s_mouse.wheel || std::fabs(mouse.x - s_mouse.x) > 0.002f ||
          std::fabs(mouse.y - s_mouse.y) > 0.002f;
    s_mouse = mouse;
  }

  static Vector3 s_at;
  const Vector3 at = ENTITY::GET_ENTITY_COORDS(me, FALSE);
  const float dx = at.x - s_at.x, dy = at.y - s_at.y, dz = at.z - s_at.z;
  if (dx * dx + dy * dy + dz * dz > 0.25f)
    did = true, s_at = at;
  return did;
}

// ---- Pay ----
void waitForCard(double until)
{
  g_cardsFrom = std::max(g_cardsFrom, until);
}

void showCards(double now)
{
  if (g_cards.empty() || now < g_cardsFrom)
    return;
  lpdfr::report("PAY", g_cards.front().title, g_cards.front().lines);
  g_cards.erase(g_cards.begin());
  waitForCard(now + kCardFor);
}

// The money for GROSS earned: half toward a fine, the rest owed until it's paid.
payrules::Split earn(int gross)
{
  const payrules::Split s = payrules::split(gross, g_ledger.fine);
  g_ledger.fine -= s.toFine;
  g_ledger.owed += s.net;
  g_shiftPay += gross;
  g_shiftFine += s.toFine;
  return s;
}

void addFineLines(Card& c, int toFine)
{
  if (toFine > 0)
    c.lines.push_back("Toward your fine: -" + dollars(toFine));
  if (g_ledger.fine > 0)
    c.lines.push_back("Fine left: " + dollars(g_ledger.fine));
}

void payday()
{
  const payrules::Split s = earn(payrules::wage(g_career.rank));
  Card c{"Paycheck", {payrules::rankName(g_career.rank)}};
  c.lines.push_back("10 minutes on duty: " + dollars(s.net + s.toFine));
  addFineLines(c, s.toFine);
  g_card = c;
  g_payDue = true;
  saveLedger();
}

void shiftOver()
{
  earn(payrules::partPay(g_career.rank, g_clock.worked));
  g_clock = payrules::Clock{};
  g_card.reset();
  if (g_shiftPay > 0 || g_ledger.owed > 0)
  {
    Card c{"End of shift pay", {payrules::rankName(g_career.rank)}};
    c.lines.push_back("This shift: " + dollars(g_shiftPay));
    addFineLines(c, g_shiftFine);
    g_card = c;
  }
  g_payDue = true;
  saveLedger();
}

// May what is owed be paid now? In uniform only into the shared wallet: whether the bank works then isn't known.
bool payable(bool own)
{
  return own ? g_match.settled() : g_match.matched() && !g_ledger.bank;
}

const payout::Door& door(bool own)
{
  return own ? g_door : g_uniformDoor;
}

// Your wallet and the officer's: what is earned or spent in one shows in the other.
void matchWallets(double now, const Ped& me, uint64_t who, bool duty)
{
  walletmatch::Now n;
  n.time = now, n.a = me.a, n.b = me.b, n.who = who;
  n.alive = !ENTITY::IS_ENTITY_DEAD(me);
  n.share = g_ledger.share && duty;
  static const walletmatch::Wallet s_wallet{[] { return g_door.balance(payout::kWallet); },
                                            [](long long amount) { return g_door.add(payout::kWallet, amount); }};
  const bool matched = g_match.matched();
  const long long held = g_door.balance(payout::kWallet);
  g_match.tick(n, s_wallet);
  if (g_match.matched() && !matched)
    lpdfr::log(g_self, "shared wallet: the officer's held " + std::to_string(held) + ", yours " + std::to_string(g_match.kept().yours));
}

void finishCard(const std::string& how)
{
  if (!g_card)
    return;
  if (!how.empty())
    g_card->lines.push_back(how);
  g_cards.push_back(*g_card);
  g_card.reset();
}

void paid(const payout::Paid& p, bool own)
{
  g_ledger.owed -= p.amount;
  saveLedger();
  lpdfr::log(g_self, "paid " + dollars(p.amount) + (p.which == payout::kChecking ? " to the bank" : " to the wallet") +
                         ", still owed " + dollars(g_ledger.owed));
  if (g_payDue)
    return; // more came due meanwhile: the card is for that payment
  if (!g_card)
    g_card = Card{"Pay you were owed", {}};
  if (p.amount > 0)
    g_card->lines.push_back((p.which == payout::kChecking ? "Paid to your bank account: "
                             : g_bankAsked                ? "Paid to your wallet, not the bank: "
                                                          : "Paid to your wallet: ") +
                            dollars(p.amount));
  std::string kept;
  if (g_ledger.owed > 0)
    kept = (door(own).balance(payout::kWallet) >= payout::kWalletMax ? "Your wallet is full: " : "It couldn't be paid now: ") +
           dollars(g_ledger.owed) + " is kept for you";
  finishCard(kept);
}

void readCareer(double now, bool duty)
{
  static double s_unreadSince = 0;
  static bool s_told = false;
  g_career = parseCareer(readFile(careerPath()).value_or(""));
  if (!duty)
    s_unreadSince = 0;
  if (!g_career.ok)
  {
    if (duty && s_unreadSince == 0)
      s_unreadSince = now;
    if (duty && !s_told && now - s_unreadSince > kUnreadFor)
    {
      s_told = true;
      lpdfr::notify("Paycheck can't read your career, so you aren't being paid.");
      lpdfr::log(g_self, "career.ini is missing, or not as expected: no pay");
    }
    return;
  }
  s_unreadSince = 0;
  const Ruling r = rulingBetween(g_before, g_career);
  if (r != Ruling::None)
  {
    const int fine = payrules::fineFor(r, g_before.rank);
    g_ledger.fine += fine;
    saveLedger();
    waitForCard(now + kHearingFor);
    g_cards.push_back({"Fine", {"Fine: " + dollars(fine) + ". Half of each paycheck goes toward it."}});
    lpdfr::log(g_self, "fined " + dollars(fine) + " after a hearing");
  }
  g_before = g_career;
}

void frame()
{
  static double s_last = seconds(), s_read = -1e9, s_matched = -1e9, s_saved = seconds(), s_backPayAt = 0, s_offAt = 0;
  static bool s_wasOn = false;
  const double now = seconds(), dt = now - s_last;
  s_last = now;
  if (!lpdfr::loaded())
    return;
  const bool duty = lpdfr::onDuty();
  if (now - s_read >= kReadEvery)
  {
    s_read = now;
    readCareer(now, duty);
  }
  showCards(now);
  const bool career = g_career.ok && g_career.mode;
  const Ped me = PLAYER::PLAYER_PED_ID();
  const uint64_t who = ownCharacter(me);
  const bool own = who != 0;
  if (me.valid() && now - s_matched >= kMatchEvery)
  {
    s_matched = now;
    matchWallets(now, me, who, duty);
  }

  if (duty && !s_wasOn)
  {
    g_shiftPay = g_shiftFine = 0;
    g_clock.idle = 0;
    s_backPayAt = now + kBackPayAfter;
  }
  if (!duty && s_wasOn)
  {
    s_offAt = now;
    waitForCard(now + kSummaryFor);
    if (career)
      shiftOver();
    else
      saveLedger();
  }
  s_wasOn = duty;

  if (duty)
  {
    const bool did = active(me);
    if (career)
      for (int i = 0; i < kSpeed; ++i)
        if (payrules::advance(g_clock, dt, did))
          payday();
    if (s_backPayAt > 0 && now >= s_backPayAt)
      s_backPayAt = 0, g_payDue = g_payDue || g_ledger.owed > 0;
    if (now - s_saved >= kSaveEvery)
      s_saved = now, saveLedger();
  }

  if (!(g_match.kept() == g_ledger.wallets))
    saveLedger();

  if (g_payer.busy())
  {
    if (me != g_payee) // changed clothes or character: the rest waits until it's allowed again
    {
      const payout::Paid p = g_payer.stop();
      g_payDue = true;
      if (p.amount > 0)
        paid(p, own);
    }
    else if (const std::optional<payout::Paid> p = g_payer.tick(now, door(own)))
      paid(*p, own);
    return;
  }
  if (!g_payDue || !career)
    return;
  if (g_ledger.owed <= 0)
  {
    g_payDue = false;
    finishCard("");
  }
  else if (payable(own))
  {
    g_payDue = false;
    g_bankAsked = g_ledger.bank;
    g_payee = me;
    g_payer.start(g_ledger.owed, g_ledger.bank, now);
  }
  else if (duty)
    finishCard("Arrives when you go off duty: " + dollars(g_ledger.owed)); // and it stays due
  else if (!own && now - s_offAt > kChangeBackFor)
  {
    g_payDue = false; // still the officer: it stays owed
    finishCard(dollars(g_ledger.owed) + " is kept for your next shift");
  }
}

void scriptMain()
{
  for (;;)
  {
    WAIT(0);
    frame();
  }
}

// The money functions of the hook that runs this plugin: a PC can hold more than one ViceHook.dll. (LPDFR runs on
// hooks older than these, so they can't be linked.)
bool findMoney()
{
  using GetFn = int64_t (*)(int which);
  using AddFn = BOOL (*)(int which, int64_t amount);
  HMODULE hook = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(reinterpret_cast<void*>(&getHookVersion)), &hook))
    return false;
  const auto get = reinterpret_cast<GetFn>(reinterpret_cast<void*>(GetProcAddress(hook, "moneyGet")));
  const auto add = reinterpret_cast<AddFn>(reinterpret_cast<void*>(GetProcAddress(hook, "moneyAdd")));
  if (!get || !add)
    return false;
  g_door.balance = [get](int which) {
    // VISE's stand-in for ViceHook asks its own bank function without the argument that needs, so its moneyGet always
    // says -1 (0.9.10 and 1.0.0). Asked properly here: without a balance, pay into a nearly full account is lost.
    constexpr uint64_t kViseBankBalance = 0x5649534542414E4Bull; // VISE::_GET_BANK_BALANCE
    const long long n = get(which);
    return n < 0 && which == payout::kChecking && nativeExists(kViseBankBalance)
               ? static_cast<long long>(vh::invoke<int64_t>(kViseBankBalance, uint64_t(0)))
               : n;
  };
  g_door.add = [add](int which, long long amount) { return add(which, amount) != FALSE; };
  g_uniformDoor.balance = [](int which) { return which == payout::kWallet ? g_match.total() : g_door.balance(which); };
  g_uniformDoor.add = [](int which, long long amount) {
    if (which != payout::kWallet)
      return g_door.add(which, amount);
    g_match.pay(int(amount));
    return true;
  };
  return true;
}
}

// ---- What LPDFR calls ----
LPDFR_PLUGIN_EXPORT void LpdfrPluginAbout(LpdfrPluginInfo* out)
{
  out->name = kSpeed > 1 ? "Paycheck (test)" : "Paycheck";
  out->version = "1.0";
  out->author = "Mobscripting";
  out->description = "Pays you for your time on duty in career mode.";
}

LPDFR_PLUGIN_EXPORT int LpdfrPluginLoad(const LpdfrApi* api, HMODULE self)
{
  g_self = self;
  if (api->version < 1 || api->size < offsetof(LpdfrApi, getPluginDir) + sizeof(void*))
    return 0; // an LPDFR without what this needs
  if (!findMoney())
  {
    lpdfr::log(self, "this ViceHook can't pay money (moneyAdd, since 0.14.0): update it");
    return 0;
  }
  const std::wstring path = ledgerPath();
  if (const std::optional<std::string> text = readFile(path))
    g_ledger = parseLedger(*text);
  else if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
  {
    lpdfr::log(self, "Paycheck.ini is there but can't be read: not running, so what you're owed isn't written over");
    return 0;
  }
  g_clock.worked = g_ledger.worked;
  g_match = walletmatch::Match(g_ledger.wallets);

  lpdfr::MenuOptions where;
  where.value = [] { return std::string(g_ledger.bank ? "Bank" : "Wallet"); };
  lpdfr::addMenuItem(self, "Pay goes to", "Your bank account, or your wallet. With no account open yet, pay goes to your wallet.",
                     [] {
                       g_ledger.bank = !g_ledger.bank;
                       saveLedger();
                     },
                     where);
  lpdfr::MenuOptions owed;
  owed.value = [] {
    return dollars(g_ledger.owed) + (g_ledger.fine > 0 ? ", fine " + dollars(g_ledger.fine) : std::string());
  };
  lpdfr::addMenuItem(self, "Pay owed", "Earned but not paid out yet. Half of each paycheck goes toward a fine.", [] {}, owed);

  lpdfr::MenuOptions shared;
  shared.value = [] { return std::string(g_ledger.share ? "ON" : "OFF"); };
  lpdfr::addMenuItem(self, "Shared wallet",
                     "In uniform you carry your own money: what you earn or spend moves to your own wallet when you change "
                     "back. Turning it off counts from the next time you change clothes.",
                     [] {
                       g_ledger.share = !g_ledger.share;
                       saveLedger();
                     },
                     shared);

  keyboardHandlerRegister(onKey);
  scriptRegister(self, scriptMain); // ViceHook runs it; LPDFR ends it when the plugin goes
  return 1;
}

LPDFR_PLUGIN_EXPORT void LpdfrPluginUnload()
{
  keyboardHandlerUnregister(onKey);
  g_ledger.owed -= g_payer.stop().amount; // the game took it a moment ago: not paid again after a reload
  saveLedger();
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID)
{
  return TRUE;
}
