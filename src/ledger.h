// What the plugin keeps between shifts, as the text of Paycheck.ini: what is owed, the fine, the time worked toward the
// next paycheck, where pay goes, and the shared wallet.
#pragma once

#include "payrules.h"
#include "walletmatch.h"
#include "keyvalue.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>

struct Ledger
{
  int owed = 0, fine = 0;
  double worked = 0; // seconds
  bool bank = true;  // FALSE: the wallet
  bool share = true; // the officer you play in uniform has your money
  walletmatch::Kept wallets; // what they earned or spent of it, until your own wallet has it
};

// A value that is missing or makes no sense counts as nothing owed, nothing fined and no time worked.
inline Ledger parseLedger(const std::string& text)
{
  const auto dollars = [&text](const char* key) {
    const std::optional<long long> n = numberOf(text, key);
    return n && *n > 0 && *n <= INT_MAX ? int(*n) : 0;
  };
  Ledger l;
  l.owed = dollars("owed");
  l.fine = dollars("fine");
  const double worked = std::strtod(valueOf(text, "worked").value_or("0").c_str(), nullptr);
  l.worked = worked > 0 && worked < payrules::kPeriod ? worked : 0;
  l.bank = valueOf(text, "pay_to").value_or("bank") != "wallet";
  l.share = numberOf(text, "shared_wallet").value_or(1) != 0;
  const long long carried = numberOf(text, "carried").value_or(0);
  l.wallets.carried = std::llabs(carried) <= walletmatch::kWalletMax ? int(carried) : 0;
  const auto id = [&text](const char* key) { return std::strtoull(valueOf(text, key).value_or("0").c_str(), nullptr, 16); };
  l.wallets.who = id("carried_for");
  l.wallets.yours = std::max(-1ll, numberOf(text, "your_wallet").value_or(-1));
  const std::string officer = valueOf(text, "officer").value_or("");
  if (std::sscanf(officer.c_str(), "%llX:%llX", &l.wallets.a, &l.wallets.b) == 2)
    l.wallets.officers = std::max(-1ll, numberOf(text, "officers_wallet").value_or(-1));
  else
    l.wallets.a = l.wallets.b = 0;
  return l;
}

inline std::string writeLedger(const Ledger& l)
{
  char buf[640];
  std::snprintf(buf, sizeof(buf),
                "# LPDFR Paycheck. pay_to: bank or wallet. owed, fine and carried (earned or spent in uniform, not yet\n"
                "# in your own wallet) in dollars, worked in seconds.\n"
                "pay_to=%s\nshared_wallet=%d\nowed=%d\nfine=%d\nworked=%.3f\ncarried=%d\n"
                "# For matching the two wallets: whose money is carried, what each wallet held, and which officer.\n"
                "carried_for=%llX\nyour_wallet=%lld\nofficer=%llX:%llX\nofficers_wallet=%lld\n",
                l.bank ? "bank" : "wallet", l.share ? 1 : 0, l.owed, l.fine,
                std::floor(l.worked * 1000) / 1000, // never up to a whole period
                l.wallets.carried, (unsigned long long)l.wallets.who, l.wallets.yours, (unsigned long long)l.wallets.a,
                (unsigned long long)l.wallets.b, l.wallets.officers);
  return buf;
}
