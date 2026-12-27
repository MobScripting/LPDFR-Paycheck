// The whole plugin, played against a stand-in for the game, ViceHook and LPDFR, with a clock the test turns.
#define NOMINMAX
#define VICEHOOK_BUILDING // the stand-in exports ViceHook's functions, so the plugin finds moneyAdd in it as it would there
#pragma warning(push, 3)
#include <windows.h>
static LONGLONG g_ticks = 0;
static BOOL fakeCounter(LARGE_INTEGER* t)
{
  t->QuadPart = g_ticks;
  return TRUE;
}
static BOOL fakeFrequency(LARGE_INTEGER* f)
{
  f->QuadPart = 1000;
  return TRUE;
}
#define QueryPerformanceCounter fakeCounter
#define QueryPerformanceFrequency fakeFrequency
#define lpdfrApi realLpdfrApi
#include "../sdk/lpdfr/lpdfr.h"
#undef lpdfrApi
static LpdfrApi g_api;
static const LpdfrApi* lpdfrApi()
{
  return &g_api;
}
#include "../src/paycheck.cpp"
#pragma warning(pop)
#include "check.h"

#include <fstream>
#include <iterator>

// ---- The stand-in ----
static bool g_onDuty, g_uniform, g_walking;
static bool g_bankOpen = true;
static long long g_bank, g_wallet = 500, g_officers; // the officer's wallet is another
static bool g_dead;
static long long g_bankRoom = 1000000; // what the account still takes
static bool g_vise;                   // the hook is VISE's: moneyGet can't read the bank, its own function can
static float g_x;
static std::vector<std::string> g_shown, g_notices;
static std::string g_dir;
static uint64_t g_native, g_cells[16];

VH_API uint32_t getHookVersion() { return 0x001E00; }
VH_API void scriptRegister(HMODULE, void (*)()) {}
VH_API void scriptWait(DWORD) {}
VH_API void keyboardHandlerRegister(KeyboardHandler) {}
VH_API void keyboardHandlerUnregister(KeyboardHandler) {}
VH_API BOOL getPadState(VhPad*) { return FALSE; }
VH_API BOOL getMouseState(VhMouse*) { return FALSE; }
static int g_pushed;
VH_API void nativeInit(uint64_t id) { g_native = id, g_pushed = 0; }
VH_API void nativePush64(uint64_t) { ++g_pushed; }
VH_API BOOL nativeExists(uint64_t id) { return g_vise && id == 0x5649534542414E4Bull; }
VH_API uint64_t* nativeCall()
{
  memset(g_cells, 0, sizeof(g_cells));
  if (g_native == 0x6471F11FF69D8A77ull) // PLAYER_PED_ID
    g_cells[0] = g_uniform ? 2 : 1;
  else if (g_native == 0x6DEF2C9A2589560Cull) // GET_ENTITY_MODEL
    g_cells[0] = g_uniform ? 0x1234 : 0xFBF1DAE41545B75Dull;
  else if (g_native == 0x6C660BB25792A0F9ull) // GET_ENTITY_COORDS
    memcpy(g_cells, &g_x, sizeof(g_x));
  else if (g_native == 0x18AFB44582A4E077ull) // IS_ENTITY_DEAD
    g_cells[0] = g_dead;
  else if (g_native == 0x5649534542414E4Bull && g_vise && g_pushed == 1) // VISE::_GET_BANK_BALANCE
    g_cells[0] = uint64_t(g_bank);
  return g_cells;
}
VH_API int64_t moneyGet(int which) { return which == 2 ? (g_vise ? -1 : g_bank) : which != 0 ? -1 : g_uniform ? g_officers : g_wallet; }
VH_API BOOL moneyAdd(int which, int64_t amount)
{
  if (which == 2 && (!g_bankOpen || g_bankRoom <= 0))
    return FALSE;
  if (which == 2)
  {
    amount = std::min<long long>(amount, g_bankRoom); // the game takes what fits, and says yes
    g_bankRoom -= amount;
  }
  (which == 2 ? g_bank : g_uniform ? g_officers : g_wallet) += amount;
  return TRUE;
}

static void setUp()
{
  char tmp[MAX_PATH];
  GetTempPathA(MAX_PATH, tmp);
  g_dir = std::string(tmp) + "paycheck_test_" + std::to_string(GetCurrentProcessId()) + "\\";
  CreateDirectoryA(g_dir.c_str(), nullptr);
  CreateDirectoryA((g_dir + "plugins\\").c_str(), nullptr);
  g_api.version = 1, g_api.size = sizeof(g_api);
  g_api.isOnDuty = [] { return g_onDuty ? 1 : 0; };
  g_api.getPluginDir = [](char* out, int cap) { return snprintf(out, size_t(cap), "%splugins\\", g_dir.c_str()); };
  g_api.showReport = [](const char*, const char* title, const char* body, uint32_t) {
    g_shown.push_back(std::string(title) + "\n" + body);
  };
  g_api.notify = [](const char* t) { g_notices.push_back(t); };
  g_api.log = [](HMODULE, const char*) {};
  g_api.addMenuItem = [](HMODULE, const LpdfrMenuItem*) { return 1; };
}

static void career(int mode, int rank, int penalty = 0, long long until = 0)
{
  std::ofstream(g_dir + "career.ini") << "penalty=" << penalty << "\nrank_seen=" << rank << "\nsuspended_until=" << until
                                      << "\nmode=" << mode << "\n";
}

static std::string savedText()
{
  std::ifstream f(g_dir + "plugins\\Paycheck.ini");
  return std::string(std::istreambuf_iterator<char>(f), {});
}

// Tenths of a second.
static void play(double secondsLong, bool walking = true)
{
  for (int i = 0; i < int(secondsLong * 10 + 0.5); ++i)
  {
    g_ticks += 100;
    if (walking)
      g_x += 1;
    frame();
  }
}

static bool shown(const char* text)
{
  for (const std::string& s : g_shown)
    if (s.find(text) != std::string::npos)
      return true;
  return false;
}

static void startOver()
{
  g_shown.clear(), g_notices.clear();
  g_bank = 0, g_wallet = 500, g_officers = 0, g_bankOpen = true, g_uniform = false;
  g_ledger.bank = g_ledger.share = true;
  g_match = walletmatch::Match();
  play(3); // your own wallet is read
}

// ---- What a player sees ----
static void ownClothesArePaidDuringTheShift()
{
  startOver();
  career(1, 0);
  play(2);
  g_onDuty = true;
  play(599);
  CHECK(g_bank == 0 && g_shown.empty());
  play(3);
  CHECK(g_bank == 150 && g_wallet == 500);
  CHECK(shown("10 minutes on duty: $150") && shown("Paid to your bank account: $150"));
  play(300); // half a period more
  g_onDuty = false;
  g_shown.clear();
  play(5);
  CHECK(g_bank == 225 && g_shown.empty()); // paid, and the end-of-watch summary is left alone
  play(10);
  CHECK(g_shown.size() == 1 && shown("End of shift pay") && shown("This shift: $225") &&
        shown("Paid to your bank account: $75"));
}

static void uniformWaitsUntilYouChangeBack()
{
  startOver();
  career(1, 4); // Sergeant
  g_onDuty = g_uniform = true;
  play(602);
  CHECK(g_bank == 0 && g_wallet == 500 && g_ledger.owed == 400);
  CHECK(shown("Sergeant") && shown("Arrives when you go off duty: $400") && g_shown.size() == 1);
  g_onDuty = g_uniform = false;
  play(15);
  CHECK(g_bank >= 400 && g_ledger.owed == 0 && shown("This shift: $401") && g_shown.size() == 2);
}

// Pay to the wallet, in uniform: it's there at once, what you spend comes out of the same money, and it all comes along.
static void sharedWalletInUniform()
{
  startOver();
  g_ledger.bank = false;
  career(1, 0);
  g_onDuty = g_uniform = true;
  play(5);
  CHECK(g_officers == 500);
  play(600);
  CHECK(g_officers == 650 && g_ledger.owed == 0 && shown("Paid to your wallet: $150"));
  g_officers -= 40; // lunch
  play(3);
  CHECK(g_wallet == 500 && parseLedger(savedText()).wallets.carried == 110); // kept, should the game crash
  g_onDuty = g_uniform = false;
  play(20);
  CHECK(g_wallet == 612 && g_ledger.wallets.carried == 0 && g_ledger.owed == 0); // and $2 for the last seconds
}

// A dead officer's wallet says nothing: its $0 isn't something you spent.
static void theDeadSpendNothing()
{
  startOver();
  g_ledger.bank = false;
  career(1, 0);
  g_onDuty = g_uniform = true;
  play(5);
  g_dead = true, g_officers = 0;
  play(8);
  CHECK(g_ledger.wallets.carried == 0);
  g_dead = false, g_officers = 500;
  play(3);
  g_onDuty = g_uniform = false;
  play(20);
  CHECK(g_wallet >= 500 && g_wallet < 510);
}

// VISE's moneyGet can't read the bank, so its own function is asked. An account with room for part of the pay takes
// that part, and the rest isn't lost.
static void anAccountThatIsNearlyFull()
{
  startOver();
  g_vise = true, g_bankRoom = 100;
  career(1, 0);
  g_onDuty = true;
  play(620);
  CHECK(g_bank == 100 && g_wallet == 500 && g_ledger.owed == 50 && shown("Paid to your bank account: $100"));
  play(600); // full now: the rest goes to the wallet with the next paycheck
  CHECK(g_bank == 100 && g_wallet == 700 && g_ledger.owed == 0);
  g_onDuty = false; // or the next test starts with this shift's time
  play(20);
  g_vise = false, g_bankRoom = 1000000;
}

static void separateWalletsWait()
{
  startOver();
  g_ledger.bank = g_ledger.share = false;
  career(1, 0);
  g_onDuty = g_uniform = true;
  play(602);
  CHECK(g_officers == 0 && g_ledger.owed == 150 && shown("Arrives when you go off duty: $150"));
  g_onDuty = g_uniform = false;
  play(20);
  CHECK(g_wallet == 650 && g_ledger.owed == 0);
}

static void noBankAccountMeansTheWallet()
{
  startOver();
  g_bankOpen = false;
  career(1, 0);
  g_onDuty = true;
  play(610);
  CHECK(g_wallet == 650 && g_bank == 0 && shown("Paid to your wallet, not the bank: $150"));
  g_onDuty = false;
  play(15);
}

static void stillTheOfficerKeepsItOwed()
{
  startOver();
  career(1, 0);
  g_onDuty = g_uniform = true;
  play(601);
  g_onDuty = false; // and never changes back
  play(20);
  CHECK(g_bank == 0 && g_ledger.owed == 150 && shown("$150 is kept for your next shift"));
  g_uniform = false;
  g_onDuty = true; // the next shift, in own clothes
  g_shown.clear();
  play(12);
  CHECK(g_bank == 150 && g_ledger.owed == 0 && shown("Pay you were owed"));
  g_onDuty = false;
  play(15);
}

static void aHearingTakesHalfOfEachPaycheck()
{
  startOver();
  career(1, 1);
  g_onDuty = true;
  play(5);
  career(1, 1, 50); // a reprimand: one paycheck, $200
  play(5);
  CHECK(g_ledger.fine == 200 && g_shown.empty()); // the hearing's own card first
  play(10);
  CHECK(shown("Fine: $200. Half of each paycheck goes toward it."));
  play(585);
  CHECK(g_bank == 100 && g_ledger.fine == 100 && shown("Toward your fine: -$100") && shown("Fine left: $100"));
  play(600);
  CHECK(g_bank == 200 && g_ledger.fine == 0);
  g_onDuty = false;
  play(15);
}

static void careerModeOffPaysNothing()
{
  startOver();
  career(0, 0, 50);
  g_ledger.owed = 80;
  g_onDuty = true;
  play(1300);
  g_onDuty = false;
  play(15);
  CHECK(g_bank == 0 && g_wallet == 500 && g_ledger.owed == 80 && g_shown.empty() && g_notices.empty());
  g_ledger.owed = 0;
}

static void noCareerFile()
{
  DeleteFileA((g_dir + "career.ini").c_str());
}

static void noCareerFileSaysSoOnce()
{
  startOver();
  noCareerFile();
  g_onDuty = true;
  play(700);
  CHECK(g_bank == 0 && g_notices.size() == 1 && g_shown.empty());
  g_onDuty = false;
  play(5);
}

// A new player has no career.ini until LPDFR first saves one, a few seconds into the shift.
static void aNewCareerIsNoFalseAlarm()
{
  startOver();
  noCareerFile();
  play(30);
  g_onDuty = true;
  play(8);
  career(1, 0);
  play(602);
  CHECK(g_notices.empty() && g_bank == 150);
  g_onDuty = false;
  play(15);
}

// The bank refuses for 3 seconds before the wallet is tried: long enough to be back in uniform.
static void changingWhileBeingPaidWaits()
{
  startOver();
  career(1, 0);
  g_bankOpen = false;
  g_onDuty = g_uniform = true;
  play(601);
  g_onDuty = g_uniform = false;
  play(1);
  g_onDuty = g_uniform = true;
  play(20);
  CHECK(g_wallet == 500 && g_ledger.owed == 150);
  g_onDuty = g_uniform = false;
  play(20);
  CHECK(g_wallet >= 650 && g_ledger.owed == 0);
}

static void standingStillStopsTheClock()
{
  startOver();
  career(1, 0);
  g_clock = payrules::Clock{};
  g_onDuty = true;
  play(900, false);
  CHECK(g_bank == 0 && g_clock.worked > 299 && g_clock.worked < 301);
}

static void quittingKeepsWhatIsOwed()
{
  g_uniform = true;
  play(310); // to the paycheck, in uniform
  CHECK(g_ledger.owed == 150);
  play(61);
  const Ledger kept = parseLedger(savedText()); // as a crash would leave it
  CHECK(kept.owed == 150 && kept.worked > 5 && kept.worked < 75);
}

static void aReloadWhilePayingDoesNotPayTwice()
{
  g_payer.start(150, true, seconds());
  g_payer.tick(seconds(), g_door); // the game has taken it
  CHECK(g_bank == 150);
  LpdfrPluginUnload();
  CHECK(parseLedger(savedText()).owed == 0);
}

int main()
{
  setUp();
  career(1, 0);
  CHECK(LpdfrPluginLoad(&g_api, GetModuleHandleW(nullptr)) == 1);
  ownClothesArePaidDuringTheShift();
  uniformWaitsUntilYouChangeBack();
  sharedWalletInUniform();
  theDeadSpendNothing();
  anAccountThatIsNearlyFull();
  separateWalletsWait();
  noBankAccountMeansTheWallet();
  stillTheOfficerKeepsItOwed();
  aHearingTakesHalfOfEachPaycheck();
  careerModeOffPaysNothing();
  aNewCareerIsNoFalseAlarm();
  changingWhileBeingPaidWaits();
  noCareerFileSaysSoOnce();
  standingStillStopsTheClock();
  quittingKeepsWhatIsOwed();
  aReloadWhilePayingDoesNotPayTwice();
  for (const char* f : {"plugins\\Paycheck.ini", "career.ini", "plugins", ""})
    if (!DeleteFileA((g_dir + f).c_str()))
      RemoveDirectoryA((g_dir + f).c_str());
  return finish("plugin_test");
}
