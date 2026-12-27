// What a shift pays in career mode: the wage of each rank, what time counts, fines, and how a paycheck splits between a
// fine and the player. Pure: no game calls, so it is tested without the game.
#pragma once

#include <algorithm>

namespace payrules
{
constexpr double kPeriod = 600; // seconds on duty between paychecks
constexpr double kIdle = 300;   // seconds without moving or touching anything that still count
constexpr double kMaxStep = 0.5; // the most one frame counts: a long load or a pause earns nothing

// Dollars for a whole period, Probationary Officer to Captain.
constexpr int kWages[] = {150, 200, 250, 325, 400, 500, 600};
constexpr int kRanks = int(sizeof(kWages) / sizeof(kWages[0]));

inline int wage(int rank)
{
  return kWages[std::clamp(rank, 0, kRanks - 1)];
}

inline const char* rankName(int rank) // as LPDFR calls them
{
  static const char* const names[kRanks] = {"Probationary Officer", "Officer",    "Senior Officer", "Corporal",
                                            "Sergeant",             "Lieutenant", "Captain"};
  return names[std::clamp(rank, 0, kRanks - 1)];
}

// What SECONDS of a period are worth, rounded down to a dollar.
inline int partPay(int rank, double seconds)
{
  return int(wage(rank) * std::clamp(seconds, 0.0, kPeriod) / kPeriod);
}

struct Clock
{
  double worked = 0; // seconds of this period so far
  double idle = 0;   // seconds since the player last did something
};

// One frame on duty. TRUE when a period is complete: a paycheck is due, and the next period has begun.
inline bool advance(Clock& c, double dt, bool active)
{
  dt = std::clamp(dt, 0.0, kMaxStep);
  c.idle = active ? 0 : c.idle + dt;
  if (c.idle > kIdle)
    return false;
  c.worked += dt;
  if (c.worked < kPeriod)
    return false;
  c.worked -= kPeriod;
  return true;
}

// How a hearing that went against you ended.
enum class Ruling
{
  None,
  Reprimand,
  Suspension,
  Demotion
};

// Whole paychecks at the rank held before the hearing.
inline int fineFor(Ruling r, int rankBefore)
{
  const int paychecks = r == Ruling::Reprimand ? 1 : r == Ruling::Suspension ? 2 : r == Ruling::Demotion ? 3 : 0;
  return paychecks * wage(rankBefore);
}

struct Split
{
  int net, toFine;
};

// Half of a paycheck goes toward a fine until it is paid.
inline Split split(int gross, int fineLeft)
{
  const int toFine = std::clamp(gross / 2, 0, std::max(fineLeft, 0));
  return {gross - toFine, toFine};
}
}
