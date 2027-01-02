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

## Done when

- [ ] No game stops the program in `xsdk/tests/run.sh -l`.
- [ ] Each game left in `xsdk/states_unsupported.h` was looked at.
