#include "../src/payrules.h"
#include "check.h"

#include <string>

using namespace payrules;

static void wages()
{
  const int want[] = {150, 200, 250, 325, 400, 500, 600};
  for (int r = 0; r < 7; ++r)
    CHECK(wage(r) == want[r]);
  CHECK(wage(-1) == 150 && wage(99) == 600);
}

static void rankNames()
{
  CHECK(rankName(0) == std::string("Probationary Officer") && rankName(4) == std::string("Sergeant"));
  CHECK(rankName(-1) == rankName(0) && rankName(99) == std::string("Captain"));
}

static void partPeriods()
{
  CHECK(partPay(0, 300) == 75 && partPay(0, 599) == 149 && partPay(3, 60) == 32);
  CHECK(partPay(0, -5) == 0 && partPay(0, 9999) == 150);
}

static void fines()
{
  CHECK(fineFor(Ruling::None, 0) == 0 && fineFor(Ruling::Reprimand, 0) == 150);
  CHECK(fineFor(Ruling::Suspension, 1) == 400 && fineFor(Ruling::Demotion, 6) == 1800);
}

static void halfGoesToAFine()
{
  CHECK(split(150, 0).net == 150 && split(150, 0).toFine == 0);
  CHECK(split(150, 300).net == 75 && split(150, 300).toFine == 75);
  CHECK(split(325, 300).net == 163 && split(325, 300).toFine == 162);
  CHECK(split(150, 20).net == 130 && split(150, 20).toFine == 20);
}

static void busyTimePaysEveryTenMinutes()
{
  Clock c;
  int paid = 0;
  for (int i = 0; i < 2400; ++i) // 20 minutes
    paid += advance(c, 0.5, true);
  CHECK(paid == 2 && c.worked < 0.001);
}

static void idleTimeStopsAfterFiveMinutes()
{
  Clock c;
  for (int i = 0; i < 1000; ++i) // 500 s
    advance(c, 0.5, false);
  CHECK(c.worked == 300);
  advance(c, 0.5, true);
  CHECK(c.worked == 300.5 && c.idle == 0);
}

static void aLongGapEarnsOneStepAtMost()
{
  Clock c;
  advance(c, 240, true);
  CHECK(c.worked == 0.5);
  advance(c, -3, true);
  CHECK(c.worked == 0.5);
}

int main()
{
  wages();
  rankNames();
  partPeriods();
  fines();
  halfGoesToAFine();
  busyTimePaysEveryTenMinutes();
  idleTimeStopsAfterFiveMinutes();
  aLongGapEarnsOneStepAtMost();
  return finish("rules_test");
}
