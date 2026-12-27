#include "../src/careerfile.h"
#include "../src/ledger.h"
#include "check.h"

using payrules::Ruling;

static void readsTheCareer()
{
  const std::string good = "# LPDFR\npenalty=0\nrank_seen=2\nsuspended_until=0\nmode=1\n";
  CHECK(parseCareer(good).ok && parseCareer(good).mode && parseCareer(good).rank == 2);
  CHECK(!parseCareer("penalty=0\nrank_seen=2\nsuspended_until=0\nmode=0\n").mode);
  CHECK(parseCareer("penalty=0\nrank_seen=-1\nsuspended_until=0\nmode=1\n").rank == 0);
  CHECK(parseCareer("penalty=50\r\nrank_seen = 3\r\nsuspended_until=1798000000\r\nmode=1").rank == 3);
  CHECK(parseCareer("penalty=50\r\nrank_seen = 3\r\nsuspended_until=1798000000\r\nmode=1").suspendedUntil == 1798000000);
}

static void neverGuesses()
{
  CHECK(!parseCareer("").ok && !parseCareer("mode=1\nrank_seen=2\n").ok);
  CHECK(!parseCareer("penalty=x\nrank_seen=2\nsuspended_until=0\nmode=1\n").ok);
  CHECK(!parseCareer("penalty=\nrank_seen=2\nsuspended_until=0\nmode=1\n").ok);
}

static CareerView view(int penalty, long long until)
{
  CareerView v;
  v.ok = v.mode = true;
  v.penalty = penalty;
  v.suspendedUntil = until;
  return v;
}

static void tellsHearingsApart()
{
  CHECK(rulingBetween(view(0, 0), view(0, 0)) == Ruling::None);
  CHECK(rulingBetween(view(250, 0), view(0, 0)) == Ruling::None); // a new career
  CHECK(rulingBetween(view(0, 0), view(50, 0)) == Ruling::Reprimand);
  CHECK(rulingBetween(view(50, 0), view(250, 1798000000)) == Ruling::Suspension);
  CHECK(rulingBetween(view(50, 9), view(250, 9)) == Ruling::Demotion); // an old suspension
  CHECK(rulingBetween(view(0, 0), view(900, 0)) == Ruling::Demotion);
  CHECK(rulingBetween(CareerView{}, view(50, 0)) == Ruling::None);
  CHECK(rulingBetween(view(50, 0), CareerView{}) == Ruling::None);
}

static void keepsWhatIsOwed()
{
  Ledger l;
  l.owed = 225, l.fine = 75, l.worked = 412.5, l.bank = false;
  const Ledger back = parseLedger(writeLedger(l));
  CHECK(back.owed == 225 && back.fine == 75 && back.worked == 412.5 && !back.bank);
  CHECK(parseLedger(writeLedger(Ledger{})).bank);
  l.share = false;
  l.wallets.carried = -60, l.wallets.who = 0xFBF1DAE41545B75Dull, l.wallets.yours = 1210; // spent in uniform, not settled yet
  l.wallets.a = 0xDE5E2DB4E98DA82Cull, l.wallets.b = 0x200206B2F5554ull, l.wallets.officers = 1150;
  CHECK(parseLedger(writeLedger(l)).wallets == l.wallets && !parseLedger(writeLedger(l)).share);
  CHECK(parseLedger("").share && parseLedger("").wallets == walletmatch::Kept{});
  l.worked = 599.99; // a moment before a paycheck
  CHECK(parseLedger(writeLedger(l)).worked > 599);
}

static void aDamagedLedgerPaysNothingExtra()
{
  CHECK(parseLedger("").owed == 0 && parseLedger("").bank);
  const Ledger l = parseLedger("owed=-50\nfine=-1\nworked=99999\n");
  CHECK(l.owed == 0 && l.fine == 0 && l.worked < 600);
  CHECK(parseLedger("owed=abc\nworked=nan\n").owed == 0 && parseLedger("worked=nan\n").worked == 0);
  CHECK(parseLedger("owed=99999999999999999999\n").owed == 0);
  CHECK(parseLedger("carried=999999\n").wallets.carried == 0 && parseLedger("carried=-999999\n").wallets.carried == 0);
}

int main()
{
  readsTheCareer();
  neverGuesses();
  tellsHearingsApart();
  keepsWhatIsOwed();
  aDamagedLedgerPaysNothingExtra();
  return finish("files_test");
}
