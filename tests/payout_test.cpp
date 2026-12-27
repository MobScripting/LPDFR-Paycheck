#include "../src/payout.h"
#include "check.h"

using namespace payout;

// A game to pay into: what each place holds, how it answers, and when the money shows up after a yes.
struct FakeGame
{
  long long bank = 0, wallet = 500; // -1: can't be read
  int bankNo = 0;                   // how many times the bank says no first
  bool bankGives = true;            // FALSE: it says yes, but the money never comes
  double bankDelay = 0.2, walletDelay = 0;
  int spend = 0; // the player buys something for this much, from the place being paid, a second in
  int bankAsked = 0, walletAsked = 0;
  double now = 0;
  long long coming = 0;
  double comesAt = 0;
  int comesTo = kChecking;

  Door door()
  {
    Door d;
    d.balance = [this](int which) { return which == kChecking ? bank : wallet; };
    d.add = [this](int which, long long amount) {
      if (which == kWallet)
      {
        ++walletAsked;
        coming = amount, comesAt = now + walletDelay, comesTo = kWallet;
        return true;
      }
      ++bankAsked;
      if (bankNo > 0)
      {
        --bankNo;
        return false;
      }
      if (bankGives && bank >= 0)
        coming = amount, comesAt = now + bankDelay, comesTo = kChecking;
      return true;
    };
    return d;
  }

  // Plays it in tenths of a second until it answers, 20 s at most. amount -1: it never did.
  Paid pay(int owed, bool bankFirst)
  {
    Payer p;
    p.start(owed, bankFirst, now);
    const Door d = door();
    for (int i = 0; i < 200 && p.busy(); ++i)
    {
      if (coming && now >= comesAt)
        (comesTo == kChecking ? bank : wallet) += coming, coming = 0;
      if (spend && now >= 1)
        (bankFirst ? bank : wallet) -= spend, spend = 0;
      if (const std::optional<Paid> r = p.tick(now, d))
      {
        CHECK(!p.busy());
        return *r;
      }
      now += 0.1;
    }
    return {-1, -1};
  }
};

static bool is(Paid p, int amount, int which)
{
  return p.amount == amount && p.which == which;
}

static void bankPays()
{
  FakeGame g;
  CHECK(is(g.pay(150, true), 150, kChecking));
  CHECK(g.bankAsked == 1 && g.walletAsked == 0 && g.bank == 150);
}
static void walletChosen()
{
  FakeGame g;
  CHECK(is(g.pay(150, false), 150, kWallet));
  CHECK(g.walletAsked == 1 && g.bankAsked == 0 && g.wallet == 650);
}
static void bankRefuses()
{
  FakeGame g;
  g.bankNo = 1000;
  CHECK(is(g.pay(150, true), 150, kWallet));
  CHECK(g.walletAsked == 1 && g.now <= 3.5);
}
static void bankSaysYesButNoMoneyComes()
{
  FakeGame g;
  g.bankGives = false;
  CHECK(is(g.pay(150, true), 150, kWallet));
  CHECK(g.bankAsked == 1 && g.walletAsked == 1 && g.now <= 6.5);
}
static void bankIsSlow()
{
  FakeGame g;
  g.bankDelay = 4;
  CHECK(is(g.pay(150, true), 150, kChecking));
  CHECK(g.bankAsked == 1 && g.walletAsked == 0);
}
static void bankCantBeRead()
{
  FakeGame g;
  g.bank = -1;
  CHECK(is(g.pay(150, true), 150, kChecking));
  CHECK(g.bankAsked == 1 && g.walletAsked == 0);
}
static void bankRefusesAFewFrames()
{
  FakeGame g;
  g.bankNo = 5;
  CHECK(is(g.pay(150, true), 150, kChecking));
  CHECK(g.bankAsked == 6 && g.walletAsked == 0);
}
static void walletNearlyFull()
{
  FakeGame g;
  g.wallet = 19900;
  CHECK(is(g.pay(150, false), 100, kWallet));
  CHECK(g.walletAsked == 1 && g.wallet == 20000);
}
static void walletFull()
{
  FakeGame g;
  g.wallet = 20000;
  CHECK(is(g.pay(150, false), 0, kWallet));
  CHECK(g.walletAsked == 0);
}
static void walletCantBeRead()
{
  FakeGame g;
  g.wallet = -1;
  CHECK(is(g.pay(150, false), 0, kWallet));
  CHECK(g.walletAsked == 0);
}
static void nothingOwed()
{
  Payer p;
  p.start(0, true, 0);
  CHECK(!p.busy());
}

// Buying something before the money shows up must not hide it: it would be paid again.
static void spendingWhileTheBankIsSlow()
{
  FakeGame g;
  g.bank = 1000, g.bankDelay = 3, g.spend = 20;
  CHECK(is(g.pay(150, true), 150, kChecking));
  CHECK(g.bank == 1130 && g.walletAsked == 0);
}
static void spendingWhileTheWalletIsSlow()
{
  FakeGame g;
  g.walletDelay = 3, g.spend = 20;
  CHECK(is(g.pay(150, false), 150, kWallet));
  CHECK(g.wallet == 630 && g.walletAsked == 1);
}

// Stopped between the yes and the money (a reload, another character): what was taken must not be paid again.
static void stoppedHalfWay()
{
  FakeGame g;
  g.bankDelay = 4;
  Payer p;
  const Door d = g.door();
  p.start(150, true, 0);
  CHECK(is(p.stop(), 0, kChecking) && !p.busy()); // not asked yet: nothing was taken
  p.start(150, true, 0);
  p.tick(0, d);
  CHECK(is(p.stop(), 150, kChecking) && !p.busy());
  CHECK(p.stop().amount == 0);
}

int main()
{
  bankPays();
  walletChosen();
  bankRefuses();
  bankSaysYesButNoMoneyComes();
  bankIsSlow();
  bankCantBeRead();
  bankRefusesAFewFrames();
  walletNearlyFull();
  walletFull();
  walletCantBeRead();
  nothingOwed();
  spendingWhileTheBankIsSlow();
  spendingWhileTheWalletIsSlow();
  stoppedHalfWay();
  return finish("payout_test");
}
