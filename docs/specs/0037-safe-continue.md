# 0037: "Continue" mustn't lose the game

## Problem

If the state saved on leaving doesn't load, the game starts over without a word. Leaving it from the pause screen then
writes over that state, and the progress is gone.

## Cause

- `play()` ignores what `state_load(STATE_AUTO)` returns (`xsdk/main.cpp:255`).
- `state_slot()` only looks for this program's mark in the file (`xsdk/state_files.cpp:58`), so one that no longer fits
  is offered. That happens when a new version changes what a driver saves, as [0022](0022-states-of-other-drivers.md)
  does.

## What to do

- Check that the state fits before asking to continue. If it doesn't, say so and start the game from the beginning.
- Keep a state that didn't load under another name instead of writing over it.
- Show the slots that don't fit as such in "Load".
- Let B start over in the question, and show it in the footer.

## Done when

- [ ] With a damaged `auto.fs`, and with one of another size, a message shows and the game starts.
- [ ] After leaving that game, the old file is still there.
- [ ] A state that fits continues as before.
