# LPDFR-Paycheck

**Get paid for your shift.** A plugin for [LPDFR](https://github.com/LPDFRMOD/LPDFR), the police mod for GTA VI on PC. In
career mode you earn a wage that rises with your rank.

Paycheck is made by Mobscripting, separately from LPDFR. Please report problems with it here, not to LPDFR.

## What it does

- **A paycheck every 10 minutes on duty.** When you go off duty you're paid for the time since the last one, and shown the
  shift's total.

  | Rank | Every 10 minutes |
  | --- | --- |
  | Probationary Officer | $150 |
  | Officer | $200 |
  | Senior Officer | $250 |
  | Corporal | $325 |
  | Sergeant | $400 |
  | Lieutenant | $500 |
  | Captain | $600 |

- **Bank or wallet:** you choose where it goes.
- **Your own money in uniform.** The game gives the officer you play a separate wallet. Paycheck matches it to yours, and
  what you earn or spend on duty comes along when you change back.
- **Fines.** A hearing that goes against you costs 1 paycheck for a reprimand, 2 for a suspension and 3 for a demotion. Half
  of each paycheck goes toward it until it's paid. It never comes out of money you already have.
- **No pay for standing around.** The clock stops after 5 minutes without moving or touching anything.

## Installing

You need LPDFR 0.9.8 with career mode on, and a ViceHook that can pay money (0.14 or later, 0.19 or later for the bank).

1. Close the game and back up your save.
2. Put `Paycheck.dll` in `mods\lpdfr\plugins\`. With VODKA that's `%LOCALAPPDATA%\VODKA\mods\lpdfr\plugins\`.
3. Start the game. Paycheck's rows are in the police menu, under **Plugins**.

To remove it, go off duty and change back to your own clothes first. Then close the game and delete `Paycheck.dll` and
`Paycheck.ini`.

## In the police menu

| Row | What it does |
| --- | --- |
| Pay goes to | Bank or Wallet. Select it to change it |
| Pay owed | What you've earned but not been paid yet, and any fine left |
| Shared wallet | On: you carry your own money in uniform. Off: the officer's wallet is left alone, and all pay waits until you change back |

## Good to know

- **Bank pay waits in uniform.** It arrives once you go off duty and change back. Wallet pay arrives at once.
- **The bank account opens in the story,** in chapter 1. Until then your pay goes to your wallet. BuckMe also holds only so
  much until later ($15,000 at first). What doesn't fit goes to your wallet with the next payment.
- **The wallet holds $20,000.** What doesn't fit is kept for you and tried again later.
- **After a crash or a quit,** what you were owed is kept in `Paycheck.ini`, saved at least once a minute on duty.
- **Loading an older save** loses the pay you got since then, because your money is in the game's save.
- **LPDFR updates.** LPDFR doesn't tell plugins your rank, so Paycheck reads it from LPDFR's `career.ini`. If an update
  changes that file, Paycheck says so and stops paying until it's updated too.
- **Tested on** game build 1.0.2.1 with LPDFR 0.9.8, using VODKA and VISE 0.9.10. Other setups haven't been tried.

## Building it yourself

`build.bat` with Visual Studio or its Build Tools, or `build.sh` with MinGW-w64 (not tried yet). The result is
`build\Paycheck.dll`. `build.bat test` makes a copy that pays ten times as fast, for trying things out. `tests\run.bat` runs
the tests, which don't need the game.

## License

Copyright (C) 2026 Mobscripting. Licensed under [GPL-3.0-or-later](LICENSE). See [CREDITS.md](CREDITS.md) for the work it builds on.

Not affiliated with or endorsed by Rockstar Games, Take-Two Interactive or LPDFR's team.
