# 0043: Pause when a controller is lost

## Problem

If a controller's battery runs out or it's disconnected, the game goes on without its player.

## Cause

`read_controller()` takes a missing controller as one with nothing pressed (`xsdk/input.cpp:423`).

## What to do

- Open the pause screen when a controller that was playing disconnects, and say which player's it was.
- Only for controllers used since the game started, as the seats left are for those connected later.
- Any controller can resume, as now. Once it's back, it keeps its player.

## Done when

- [ ] On a console, taking out player 1's battery pauses the game, and resuming after putting it back plays on.
- [ ] A second controller that never played can be switched off without a pause.
- [ ] A game started with one controller doesn't pause for the other three.
