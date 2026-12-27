#include "../src/walletmatch.h"
#include "check.h"

using namespace walletmatch;

// Jason's wallet and the officer's. The game may show the new character's wallet a moment before or after the character.
static Kept kept(int carried, long long yours = 1210)
{
  Kept k;
  k.carried = carried, k.yours = yours, k.who = 11;
  return k;
}

struct FakeGame
{
  long long own = 1210, officer = 0;
  bool uniform = false;    // who you play
  bool walletOf = false;   // whose wallet is read and paid: catches up with uniform after `lag`
  double lag = 0, switchAt = 0, now = 0, landsIn = 0.2;
  uint64_t officerId = 100;
  uint64_t character = 11; // Jason; 22 is Lucia
  bool alive = true, modelKnown = true;
  bool refuses = false, unreadable = false, neverLands = false, share = true;
  long long coming = 0;
  double comesAt = 0;
  bool comesTo = false;
  int asked = 0;
  long long spendNext = 0; // right after the plugin's turn
  Match m;

  long long& wallet(bool officers)
  {
    return officers ? officer : own;
  }
  void change(bool toUniform)
  {
    uniform = toUniform, switchAt = now + lag;
  }
  void newOfficer()
  {
    ++officerId, officer = 0;
  }
  void play(double seconds)
  {
    for (int i = 0; i < int(seconds * 4 + 0.5); ++i)
    {
      now += 0.25;
      if (now >= switchAt)
        walletOf = uniform;
      if (coming && now >= comesAt)
        wallet(comesTo) += coming, coming = 0;
      Now n;
      n.time = now, n.a = uniform ? officerId : character, n.b = 7, n.share = share, n.alive = alive;
      n.who = uniform || !modelKnown ? 0 : character;
      Wallet w;
      w.balance = [this] { return unreadable ? -1ll : wallet(walletOf); };
      w.add = [this](long long amount) {
        ++asked;
        if (refuses)
          return false;
        if (neverLands)
          return true;
        if (landsIn == 0)
          wallet(walletOf) += amount;
        else
          coming = amount, comesAt = now + landsIn, comesTo = walletOf;
        return true;
      };
      m.tick(n, w);
      if (spendNext)
        wallet(walletOf) -= spendNext, spendNext = 0;
    }
  }
};

static void theOfficerHasYourMoney()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  CHECK(g.officer == 1210 && g.own == 1210 && g.m.carried() == 0 && g.m.matched());
  g.change(false);
  g.play(5);
  CHECK(g.own == 1210 && g.m.settled());
}

static void spendingComesOutOfYours()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.officer -= 60;
  g.play(3);
  CHECK(g.m.carried() == -60 && g.officer == 1150);
  g.change(false);
  g.play(5);
  CHECK(g.own == 1150 && g.m.carried() == 0 && g.m.settled());
}

static void payShowsAtOnceAndComesAlong()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.m.pay(150);
  CHECK(g.m.total() == 1360);
  g.play(5);
  CHECK(g.officer == 1360 && g.m.carried() == 150);
  g.officer -= 60;
  g.play(3);
  g.change(false);
  g.play(5);
  CHECK(g.own == 1300 && g.m.carried() == 0);
}

static void spendingWhileMoneyIsOnItsWay()
{
  FakeGame g;
  g.landsIn = 2;
  g.play(3);
  g.change(true);
  g.play(2); // the balance is on its way
  g.officer += 40; // found some
  g.play(10);
  g.change(false);
  g.play(10);
  CHECK(g.own == 1250);
}

// Whichever way round the game switches them, one wallet is never taken for the other's loss.
static void theWalletSwitchesLate()
{
  for (double lag : {-0.5, 0.25, 0.5, 0.75, 1.25, 1.5, 4.0})
  {
    FakeGame g;
    g.lag = lag > 0 ? lag : 0;
    g.play(3);
    if (lag < 0)
      g.walletOf = true, g.switchAt = 1e9, g.play(0.5), g.switchAt = 0; // the wallet first
    g.change(true);
    g.play(10);
    CHECK(g.officer == 1210 && g.m.carried() == 0);
    if (lag < 0)
      g.walletOf = false, g.switchAt = 1e9, g.play(0.5), g.switchAt = 0;
    g.change(false);
    g.play(10);
    CHECK(g.own == 1210 && g.m.carried() == 0);
  }
}

static void aNewOfficerGetsItAgain()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.officer -= 10;
  g.play(3);
  g.newOfficer();
  g.play(5);
  CHECK(g.officer == 1200 && g.m.carried() == -10);
}

// The game may keep the officer's wallet for the next shift: it then holds just what yours does, and is still theirs.
static void theOfficersWalletIsKeptBetweenShifts()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.change(false);
  g.play(5);
  ++g.officerId; // another officer, the same wallet
  g.change(true);
  g.play(20);
  CHECK(g.m.matched());
  g.m.pay(150);
  g.play(5);
  CHECK(g.officer == 1360 && g.m.carried() == 150);
  g.officer -= 60;
  g.play(3);
  g.change(false);
  g.play(5);
  CHECK(g.own == 1300 && g.m.carried() == 0);
}

static void aCrashSettlesNextTime()
{
  for (int carried : {-60, 150})
  {
    FakeGame g;
    g.m = Match(kept(carried));
    g.play(5);
    CHECK(g.own == 1210 + carried && g.m.carried() == 0 && g.m.settled());
  }
}

static void staysBetweenNothingAndFull()
{
  FakeGame poor;
  poor.own = 20, poor.m = Match(kept(-60, 20));
  poor.play(5);
  CHECK(poor.own == 0 && poor.m.carried() == 0 && poor.m.settled());
  FakeGame rich;
  rich.own = 19900, rich.m = Match(kept(150, 19900));
  rich.play(12);
  CHECK(rich.own == 20000 && rich.m.carried() == 50 && rich.m.settled());
}

static void aRefusalLeavesItAll()
{
  FakeGame g;
  g.play(3);
  g.refuses = true;
  g.change(true);
  g.play(8);
  CHECK(!g.m.matched());
  g.officer = 500; // the officer's own business
  g.play(5);
  g.refuses = false;
  g.change(false);
  g.play(5);
  CHECK(g.own == 1210 && g.m.carried() == 0);
}

static void moneyThatNeverLandsIsntTracked()
{
  FakeGame g;
  g.play(3);
  g.neverLands = true;
  g.change(true);
  g.play(12);
  CHECK(!g.m.matched() && g.m.carried() == 0 && g.asked == 1);
}

static void notSharedLeavesTheOfficerAlone()
{
  FakeGame g;
  g.share = false;
  g.play(3);
  g.change(true);
  g.play(5);
  g.officer = 30;
  g.play(5);
  g.change(false);
  g.play(5);
  CHECK(g.own == 1210 && g.asked == 0 && g.m.carried() == 0);
}

static void anUnknownBalanceIsntShared()
{
  FakeGame g;
  g.uniform = g.walletOf = true; // loaded while you're already in uniform
  g.play(5);
  CHECK(!g.m.matched() && g.asked == 0);
  FakeGame blind;
  blind.unreadable = true;
  blind.play(20);
  CHECK(blind.m.settled() && blind.asked == 0); // pay to the bank needn't wait for it
}

// ---- Readings that aren't what they seem ----
static void whatYouEarnedWaitsForYourOwnWallet()
{
  for (int amount : {150, -60})
  {
    FakeGame g;
    g.play(3);
    g.change(true);
    g.play(5);
    amount > 0 ? g.m.pay(amount) : void(g.officer += amount);
    g.play(4);
    g.lag = 1.5;
    g.change(false);
    g.play(10);
    CHECK(g.own == 1210 + amount && g.officer == 1210 + amount && g.m.carried() == 0);
  }
}

static void theDeadHaveNothingToSay()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.alive = false, g.officer = 0;
  g.play(8);
  g.newOfficer(), g.alive = true;
  g.play(5);
  CHECK(g.officer == 1210 && g.m.carried() == 0);
  g.change(false);
  g.play(5);
  CHECK(g.own == 1210);
}

static void nothingLeftMustLast()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.officer = 0; // unreadable for a moment, and VISE says 0
  g.play(3);
  CHECK(g.m.carried() == 0);
  g.officer = 1210;
  g.play(5);
  CHECK(g.m.carried() == 0 && g.officer == 1210);
  g.officer = 0; // spent it all
  g.play(8);
  g.change(false);
  g.play(5);
  CHECK(g.own == 0);
}

static void anEmptyWalletWhileLoadingIsntYours()
{
  for (int carried : {-60, 150})
  {
    FakeGame g;
    g.own = 0, g.m = Match(kept(carried));
    g.play(5);
    CHECK(g.asked == 0 && g.m.carried() == carried);
    g.own = 1210; // the save is there
    g.play(5);
    CHECK(g.own == 1210 + carried && g.m.carried() == 0);
  }
  FakeGame broke; // another save, with nothing: the debt is kept, and pay isn't held up
  broke.own = 0, broke.m = Match(kept(-60));
  broke.play(25);
  CHECK(broke.m.settled() && broke.m.carried() == -60 && broke.own == 0);
}

static void aReloadInUniformGoesOn()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.m = Match(g.m.kept()), g.share = false; // and off duty
  g.officer -= 1000;
  g.play(5);
  CHECK(g.m.carried() == -1000);
  g.change(false);
  g.play(5);
  CHECK(g.own == 210);

  FakeGame quick; // straight back on duty: your own wallet is never read for long
  quick.play(3);
  quick.change(true);
  quick.play(5);
  quick.m = Match(quick.m.kept()), quick.share = false;
  quick.play(3);
  quick.change(false);
  quick.play(0.5);
  quick.newOfficer(), quick.share = true;
  quick.change(true);
  quick.play(8);
  CHECK(quick.officer == 1210 && quick.m.matched() && quick.m.carried() == 0);
}

static void aPurchaseAsTheMoneyLands()
{
  FakeGame g;
  g.landsIn = 0;
  g.play(3);
  g.change(true);
  g.play(5);
  g.m.pay(150);
  g.spendNext = 200;
  g.play(10);
  g.officer -= 500;
  g.play(5);
  g.change(false);
  g.play(5);
  CHECK(g.own == 660);
}

static void aRefusalLaterStillCounts()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.refuses = true;
  g.m.pay(150);
  g.play(10);
  g.officer -= 60;
  g.play(3);
  CHECK(g.m.matched() && g.m.carried() == 90);
  g.refuses = false;
  g.change(false);
  g.play(5);
  CHECK(g.own == 1300);
}

static void spendingJustBeforeYouChange()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.officer -= 300;
  g.play(0.75);
  g.change(false);
  g.play(5);
  CHECK(g.own == 910);
}

static void onlyYoursPays()
{
  FakeGame g;
  g.play(3);
  g.change(true);
  g.play(5);
  g.officer -= 60;
  g.play(3);
  const long long jasons = g.own;
  g.character = 22, g.own = 5000; // Lucia
  g.change(false);
  g.play(25);
  CHECK(g.own == 5000 && g.m.carried() == -60 && g.m.settled());
  g.change(true), g.newOfficer(); // hers isn't matched while Jason's is open
  g.play(8);
  CHECK(!g.m.matched() && g.officer == 0);
  g.character = 11, g.own = jasons;
  g.change(false);
  g.play(25);
  CHECK(g.own == jasons - 60 && g.m.carried() == 0);
}

static void knowsYouALittleLater()
{
  FakeGame g;
  g.modelKnown = false;
  g.play(0.5);
  g.modelKnown = true;
  g.play(5);
  CHECK(g.m.settled());
}

int main()
{
  whatYouEarnedWaitsForYourOwnWallet();
  theDeadHaveNothingToSay();
  nothingLeftMustLast();
  anEmptyWalletWhileLoadingIsntYours();
  aReloadInUniformGoesOn();
  aPurchaseAsTheMoneyLands();
  aRefusalLaterStillCounts();
  spendingJustBeforeYouChange();
  onlyYoursPays();
  knowsYouALittleLater();
  theOfficerHasYourMoney();
  spendingComesOutOfYours();
  payShowsAtOnceAndComesAlong();
  spendingWhileMoneyIsOnItsWay();
  theWalletSwitchesLate();
  aNewOfficerGetsItAgain();
  theOfficersWalletIsKeptBetweenShifts();
  aCrashSettlesNextTime();
  staysBetweenNothingAndFull();
  aRefusalLeavesItAll();
  moneyThatNeverLandsIsntTracked();
  notSharedLeavesTheOfficerAlone();
  anUnknownBalanceIsntShared();
  return finish("match_test");
}
