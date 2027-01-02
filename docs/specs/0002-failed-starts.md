# 0002: Failed starts

## Problem

When a game can't start, the program may crash instead of saying why. With a damaged ROM, OutRun and The Simpsons do.

## Cause

- `play()` calls `BurnDrvExit()` even if `BurnDrvInit()` failed (`xsdk/main.cpp:212`). Many drivers stop halfway, and
  their exit then uses chips that were never made, such as in `YM2151SetIrqHandler`. FBANext's own interface doesn't
  call it then (`src/burner/xbox/drv.cpp:62` as of commit `5e304ad`).
- `cps3SndExit()` reads `chip->mix` without checking `chip` (`src/burn/drv/cps3/cps3snd.cpp:213`), which is NULL if
  Street Fighter III's BIOS can't be read. That one is ours.

## What to do

- After a failed `BurnDrvInit()`, don't call the driver's exit. Free what it took with `BurnExitMemoryManager()`, and
  undo what `BurnDrvInit()` itself set up, such as cheats and high scores.
- A game that started but is refused, as its ROMs couldn't all be read or its rate is too slow, still ends normally.
  `start_game()` returns 1 for both cases today, so they have to be told apart.
- Return from `cps3SndExit()` if there is no chip.

Chips a driver did set up before failing keep their state. Check that the next game starts well.

## Done when

- [ ] With a damaged copy of each `.zip`, `outrun` and `simpsons` show the message and go back to the list.
- [ ] The same with `sfiii3` and an unreadable BIOS.
- [x] `dsoccr94` and `aceattac`, which never start, don't crash.
- [x] After each of those, `sf2` and `mslug` start and sound the same as on their own.
- [x] Twenty failed starts in a row don't use up the memory.

Tried with the core built for this machine, not on a console.
