# 0022: Save states for the other drivers

## Problem

About 900 games have no save states ([0018](0018-save-states.md)): after loading one, their image or sound isn't the
same, or they stop the program. Among them are Pac-Man, Gunforce and The Simpsons.

## Cause

Seen in `xsdk/tests/run.sh -l`:

- Many drivers map a Z80 bank while loading with no CPU open, which stops the program (`d_aerofgt.cpp`, `d_asuka.cpp`,
  `d_taitob.cpp`, `d_battleg.cpp` and others).
- `deco16Scan` stops the program while saving (`d_darkseal.cpp`).
- The rest leave something out of what they save. Not looked at.

## What to do

- Fix the crashes first, then the driver files with the most games.
- Take a driver file's games out of `xsdk/states_unsupported.h` once they pass.

## Found in review

In the changes on `fix/save-states`, not committed as of 2 January 2027:

- `d_galpanic.cpp:756` and `:800` set `RecalcBgPalette` at each change of sound bank, which works out 32,768 colors
  again. Only loading a state needs it (line 1955).
- `d_seta2.cpp:2185` lets address `0xFFFFFFFF` through, as `address + 1` wraps to 0. Compare `address` with
  `nRom68KSize - 1`.
- `d_ashnojoe.cpp` doesn't set `DrvZ80Bank` to 0 in `DrvDoReset()`, so it can keep the last game's.

## Done when

- [ ] No game stops the program in `xsdk/tests/run.sh -l`.
- [ ] Each game left in `xsdk/states_unsupported.h` was looked at.
- [ ] The three points found in review are fixed.
