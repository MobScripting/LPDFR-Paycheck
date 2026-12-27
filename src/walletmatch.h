// One wallet for two characters. In uniform the player is another ped, with a wallet of their own that is gone with them.
// This gives the officer what your wallet holds, notes what is earned and spent, and moves that difference (only ever the
// difference) to your own wallet once you've changed back. The difference comes from what the wallets are read to hold,
// so a reading counts only when it can be told whose it is. Pure: tested without the game.
#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>

namespace walletmatch
{
constexpr long long kWalletMax = 20000;
constexpr double kSteady = 1;     // seconds a balance must hold: the game may switch wallet and character in different frames
constexpr double kEmptySteady = 5; // and nothing at all, longer: it's also what an unreadable wallet can say
constexpr double kAskFor = 3;     // seconds: the game can refuse for some frames
constexpr double kLandFor = 6;    // seconds: the balance changes a moment after the yes
constexpr double kDoubtFor = 15;  // seconds to doubt whose wallet it is, or to wait for one that can't be read

struct Now
{
  double time = 0;
  uint64_t a = 0, b = 0;  // the ped you play
  uint64_t who = 0;       // your own character's model; 0 for the officer
  bool alive = true;      // the dead have a wallet that says nothing
  bool share = true;      // the officer may have your money
};

// The wallet of whoever you play.
struct Wallet
{
  std::function<long long()> balance; // -1 when it can't be read
  std::function<bool(long long)> add; // or take out (negative); TRUE when the game took it on
};

// To keep in a file: what a crash, a quit or a reload in uniform must not lose.
struct Kept
{
  int carried = 0;         // what your own wallet still has to gain or lose
  uint64_t who = 0;        // whose wallet that is
  long long yours = -1;    // and what it held
  uint64_t a = 0, b = 0;   // the officer whose wallet stands for it
  long long officers = -1; // and what that held
  bool operator==(const Kept& o) const
  {
    return carried == o.carried && who == o.who && yours == o.yours && a == o.a && b == o.b && officers == o.officers;
  }
};

class Match
{
public:
  explicit Match(const Kept& k = {}) : m_carried(k.carried), m_owner(k.who), m_yours(k.yours), m_before(k) {}

  void tick(const Now& n, const Wallet& w)
  {
    if (n.a != m_a || n.b != m_b || n.who != m_who)
      begin(n);
    const long long balance = n.alive ? w.balance() : -1;
    if (!n.alive)
      m_beganAt = n.time;
    if (balance < 0)
      m_seenAt = n.time, m_times = 0;
    else if (balance != m_seen)
    {
      if (m_waiting && balance - m_seen == m_expected - m_asked)
        m_landed = true;
      m_seen = balance, m_seenAt = n.time, m_times = 1;
    }
    else
      ++m_times;
    if (m_who && m_step == Step::Reading && n.time - m_beganAt > kDoubtFor && balance < 0)
      m_step = Step::Off;
    const bool emptied = !m_who && m_step == Step::Ready && m_seen == 0 && m_expected > 0;
    if (balance < 0 || n.time - m_seenAt < (emptied ? kEmptySteady : kSteady) || (m_waiting && !arrived(n.time)))
      return;
    if (m_who)
      ownWallet(n.time, w);
    else
      officersWallet(n, w);
  }

  // What your own wallet still has to gain or lose.
  int carried() const
  {
    return int(m_carried);
  }

  Kept kept() const
  {
    Kept k;
    k.carried = carried(), k.who = m_owner, k.yours = m_yours;
    if (matched() && !m_waiting)
      k.a = m_a, k.b = m_b, k.officers = m_expected;
    return k;
  }

  // In uniform, and the officer's wallet stands for yours: pay may go in.
  bool matched() const
  {
    return !m_who && m_step == Step::Ready;
  }

  // In your own clothes, and done with what was carried over.
  bool settled() const
  {
    return m_who && m_step != Step::Reading;
  }

  // What you have, in uniform.
  long long total() const
  {
    return std::max(0ll, m_yours) + m_carried;
  }

  // In uniform: yours from now on. The officer's wallet follows.
  void pay(int amount)
  {
    m_carried += amount;
  }

private:
  enum class Step
  {
    Reading, // whose money this is isn't sure yet
    Ready,
    Off // it didn't work: left alone until you change again
  };

  void begin(const Now& n)
  {
    // Spent or earned in the last second, before it was sure: it counts if it was read twice and isn't your own wallet,
    // which the game may show a moment before it shows you.
    if (matched() && !m_waiting && m_times >= 2 && m_seen > 0 && m_seen != m_yours)
      m_carried += m_seen - m_expected;
    m_last = n.a == m_a && n.b == m_b ? -1 : m_seen;
    m_a = n.a, m_b = n.b, m_who = n.who;
    if (m_who)
      m_played = m_who;
    m_step = Step::Reading, m_waiting = m_quiet = false, m_askUntil = 0;
    m_seen = -1, m_times = 0, m_seenAt = m_beganAt = n.time;
  }

  // Money that was asked for: is it there? (Spending meanwhile makes the balance another than expected.)
  bool arrived(double time)
  {
    const auto away = [this](long long from) { return std::max(m_seen, from) - std::min(m_seen, from); };
    if (m_landed || away(m_expected) < away(m_asked))
    {
      m_waiting = false, m_filled = true;
      return true;
    }
    if (time >= m_landUntil)
      m_waiting = false, m_expected = m_asked, failed();
    return false;
  }

  // An officer who never got your money isn't followed. One who has it is, though nothing more is asked for.
  void failed()
  {
    if (!m_who && m_filled)
      m_quiet = true;
    else
      m_step = Step::Off;
  }

  bool ask(double time, long long amount, const Wallet& w)
  {
    if (w.add(amount))
    {
      m_waiting = true, m_landUntil = time + kLandFor, m_askUntil = 0;
      m_asked = m_seen, m_expected = m_seen + amount;
      m_landed = w.balance() == m_expected; // often at once: seen now, a purchase right after can't hide it
      if (m_landed)
        m_seen = m_expected, m_seenAt = time, m_times = 1;
      return true;
    }
    if (m_askUntil == 0)
      m_askUntil = time + kAskFor;
    else if (time >= m_askUntil)
      failed();
    return false;
  }

  void ownWallet(double time, const Wallet& w)
  {
    if (m_step != Step::Reading)
    {
      if (m_owner == m_who)
        m_yours = m_seen;
      return;
    }
    if (m_owner != m_who)
    {
      if (m_carried != 0) // someone else's, who gets it when you play them again
      {
        m_step = Step::Ready;
        return;
      }
      m_owner = m_who, m_yours = -1;
    }
    // Still the officer's wallet, or one that isn't loaded? Yours should hold what it did.
    const bool doubt = m_yours >= 0 ? m_seen != m_yours : m_seen == m_last && m_seen != 0;
    if (doubt && time - m_beganAt <= kDoubtFor)
      return;
    if (m_carried < 0 && m_seen == 0 && m_yours > 0) // nothing to take it from: kept
    {
      m_step = Step::Ready;
      return;
    }
    const long long move = std::clamp(m_carried, -m_seen, std::max(0ll, kWalletMax - m_seen));
    m_yours = m_seen;
    if (move != 0)
    {
      if (!ask(time, move, w))
        return;
      m_carried -= move;
      m_yours = m_asked + move;
    }
    m_carried = std::max(0ll, m_carried); // spent more than you have now: let go
    m_step = Step::Ready;
  }

  void officersWallet(const Now& n, const Wallet& w)
  {
    if (m_step == Step::Off)
      return;
    if (m_step == Step::Reading)
    {
      if (m_before.officers >= 0 && m_before.a == m_a && m_before.b == m_b) // the mod was reloaded in uniform
        m_expected = m_before.officers, m_filled = true;
      else
      {
        // Not switched over yet? But the officer's wallet can be kept from the last shift, and hold just what yours does.
        const bool someoneElses = m_seen != 0 && (m_seen == m_yours || m_seen == m_last) && n.time - m_beganAt <= kDoubtFor;
        if (!n.share || m_yours < 0 || (m_played && m_played != m_owner) || someoneElses)
          return;
        m_expected = m_seen, m_filled = m_seen == wanted();
      }
      m_before = Kept{};
      m_step = Step::Ready;
    }
    m_carried += m_seen - m_expected; // earned or spent since
    m_expected = m_seen;
    if (const long long more = wanted() - m_seen; more != 0 && !m_quiet)
      ask(n.time, more, w);
  }

  long long wanted() const
  {
    return std::clamp(total(), 0ll, kWalletMax);
  }

  uint64_t m_a = 0, m_b = 0, m_who = 0; // who you play
  Step m_step = Step::Reading;
  long long m_carried;
  uint64_t m_owner;            // whose m_yours and m_carried are
  uint64_t m_played = 0;       // the last character of your own
  long long m_yours;           // your own wallet, as last read while you were yourself
  Kept m_before;               // from before a reload
  long long m_seen = -1;       // the balance now, since when, and on how many turns
  double m_seenAt = 0, m_beganAt = 0;
  int m_times = 0;
  long long m_last = -1;       // the last balance of the ped before this one
  long long m_expected = 0;    // what it should be: any other balance was earned or spent
  bool m_filled = false;       // the officer has your money
  bool m_quiet = false;        // nothing more is asked for
  bool m_waiting = false, m_landed = false; // for money that was asked for
  long long m_asked = 0;       // the balance when it was
  double m_landUntil = 0, m_askUntil = 0;
};
}
