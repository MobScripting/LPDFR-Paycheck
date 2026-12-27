// What the plugin needs from LPDFR's career.ini, which the plugin tools don't offer: career mode, the rank, and how a
// hearing went. Text in, answers out: no game calls.
#pragma once

#include "payrules.h"
#include "keyvalue.h"

struct CareerView
{
  bool ok = false; // everything below was there: nothing is guessed
  bool mode = false;
  int rank = 0, penalty = 0;
  long long suspendedUntil = 0;
};

inline CareerView parseCareer(const std::string& text)
{
  const auto mode = numberOf(text, "mode"), rank = numberOf(text, "rank_seen"), penalty = numberOf(text, "penalty"),
             until = numberOf(text, "suspended_until");
  CareerView v;
  if (!mode || !rank || !penalty || !until)
    return v;
  v.ok = true;
  v.mode = *mode != 0;
  v.rank = *rank < 0 ? 0 : int(*rank); // -1: no rank seen yet
  v.penalty = int(*penalty);
  v.suspendedUntil = *until;
  return v;
}

// The hearing between two readings, if one went against the player. LPDFR adds 50 to the penalty for a reprimand, and
// more for a suspension (which also sets its end) or a demotion.
inline payrules::Ruling rulingBetween(const CareerView& before, const CareerView& after)
{
  if (!before.ok || !after.ok || after.penalty <= before.penalty)
    return payrules::Ruling::None;
  if (after.suspendedUntil > before.suspendedUntil)
    return payrules::Ruling::Suspension;
  return after.penalty - before.penalty == 50 ? payrules::Ruling::Reprimand : payrules::Ruling::Demotion;
}
