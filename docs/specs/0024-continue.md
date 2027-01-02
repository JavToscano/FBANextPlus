# 0024: Continue where you left off

## Problem

Leaving a game loses its progress unless it was saved by hand.

## What to do

- On "Quit to the list", save a state in `savestates\<driver> auto.fs`, for games with save states (0018).
- Starting a game that has one asks: continue, or start over.
- Add the texts to `xsdk/lang/en.txt` and `es.txt`, and the buttons to the README.

## Done when

- [ ] A game left and opened again continues where it was.
- [ ] "Start over" starts it from the beginning.
