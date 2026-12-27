// Paying what the player is owed: into the bank or the wallet, asked again while the game refuses, and counted as paid
// only once the balance shows it. Pure: the game's money comes in through a Door, so it is tested without the game.
#pragma once

#include <algorithm>
#include <functional>
#include <optional>

namespace payout
{
constexpr int kWallet = 0, kChecking = 2; // ViceHook's VH_MONEY_WALLET and VH_MONEY_CHECKING
constexpr int kWalletMax = 20000;         // the game drops what doesn't fit, and still says yes
constexpr double kAskFor = 3;             // seconds: it can refuse for some frames
constexpr double kSeeFor = 6;             // seconds: the balance changes a moment after the yes

struct Door
{
  std::function<long long(int which)> balance; // -1: it can't be read
  std::function<bool(int which, long long amount)> add;
};

struct Paid
{
  int amount; // 0: nothing could be paid now
  int which;
};

// One payment at a time: start it, then tick it every frame until it answers.
class Payer
{
public:
  void start(int owed, bool bankFirst, double now)
  {
    m_owed = owed;
    if (owed > 0)
      ask(bankFirst ? kChecking : kWallet, now);
  }

  bool busy() const
  {
    return m_step != Step::Idle;
  }

  // Stops half way. What the game took but the balance doesn't show yet counts as paid: never twice.
  Paid stop()
  {
    return finish(m_step == Step::Seeing ? m_amount : 0);
  }

  std::optional<Paid> tick(double now, const Door& door)
  {
    if (m_step == Step::Asking)
    {
      const long long before = door.balance(m_which);
      if (m_which == kWallet)
      {
        if (before >= 0)
          m_amount = int(std::clamp<long long>(kWalletMax - before, 0, m_owed));
        if (before >= kWalletMax)
          return finish(0);
      }
      else
        m_amount = m_owed;
      const bool readable = before >= 0 || m_which == kChecking;
      if (readable && door.add(m_which, m_amount))
      {
        if (before < 0)
          return finish(m_amount); // the bank took it, and there is no balance to check it against
        m_step = Step::Seeing, m_last = before, m_target = before + m_amount, m_until = now + kSeeFor;
        return std::nullopt;
      }
    }
    else if (m_step == Step::Seeing)
    {
      const long long balance = door.balance(m_which);
      if (balance >= 0)
      {
        if (balance < m_last)
          m_target -= m_last - balance; // the player bought something meanwhile
        m_last = balance;
        if (balance >= m_target)
          return finish(m_amount);
      }
    }
    if (!busy() || now < m_until)
      return std::nullopt;
    if (m_step == Step::Seeing)
      if (const long long came = m_amount - (m_target - m_last); came > 0)
        return finish(int(came)); // a nearly full account takes what fits: the rest stays owed
    if (m_which == kWallet)
      return finish(0);
    ask(kWallet, now);
    return std::nullopt;
  }

private:
  enum class Step
  {
    Idle,
    Asking,
    Seeing
  };

  void ask(int which, double now)
  {
    m_step = Step::Asking, m_which = which, m_until = now + kAskFor;
  }

  Paid finish(int amount)
  {
    m_step = Step::Idle;
    return {amount, m_which};
  }

  Step m_step = Step::Idle;
  int m_owed = 0, m_which = kWallet, m_amount = 0;
  long long m_last = 0, m_target = 0;
  double m_until = 0;
};
}
