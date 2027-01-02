# 0042: Move faster in the pause screens

## Problem

The pause screens move one row at each press. A game can have up to 500 cheats, nine on screen at once.

## Cause

`wait_press()` only gives buttons just pressed, and `move()` only knows up and down (`xsdk/pause.cpp`). The list of
games repeats a direction held, and has LT and RT for pages.

## What to do

- Repeat up and down while they're held, at the list's pace. Share its code rather than copy it.
- LT and RT move a page in lists that don't fit. Show them in the footer there.
- In the buttons screen, LT and RT are still taken as the button for an action while one is awaited.

## Done when

- [ ] Holding down goes through a long list of cheats, and LT and RT move by pages.
- [ ] LT and RT can still be given to an action.
- [ ] A, B, left and right don't repeat.
