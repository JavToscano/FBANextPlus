# 0018: Save states

## Problem

A game can't be saved at a point and continued from there later.

## Cause

The core can do it (`src/burner/state.cpp` and `statec.cpp`), but neither is built (`xsdk/core_sources.cmake`), and the
program has no way to ask for it.

## What to do

- Add "Save" and "Load" to the pause screen of [0015](0015-pause.md), with four slots for each game. Show which slots
  are used and when they were saved. Ask before writing over one.
- Keep them in `savestates\<driver> slot NN.fs` beside the `.xex`, and make the folder if it's missing, as
  [0014](0014-save-folders.md) does for the others.
- Write to another name first and rename it. A file that can't be written or read gives a message, not a crash.
- Before loading, check that the file is of this game and of a version the driver accepts.
- FBANext kept states under the same names. Check whether its files load; if they don't, don't write over them.
- Some drivers don't save all they need. Find them with the test bench: save, run, load, run again, and compare images
  and sound. Don't offer states for those, or fix them in a spec of their own.

## Done when

- [ ] On a console, a state of `sf2`, `mslug`, `mvsc`, `sfiii3` and `1941` loads after closing the program.
- [ ] The test bench reports which games continue the same after loading.
- [ ] A damaged state file shows a message and the game goes on.
