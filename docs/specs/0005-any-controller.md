# 0005: A controller in any position

## Problem

With a single controller in position 2, 3 or 4, the list works, but a one-player game doesn't answer to it. It can't be
left either, except from the Guide.

## Cause

`input_menu()` reads the four positions, and `input_read()` only as many as the game has players (`xsdk/input.cpp:183`).

## What to do

- Remember which controller chose the game, and make it player 1. The others follow in order.
- Any controller can leave the game, whether or not it plays.

## Done when

- [ ] With one controller, in each of the four positions, a one-player game can be played and left.
- [ ] With two, the one that chose the game is player 1 and the other player 2.
- [ ] Four players still work in a game that has them.

Tested on this machine with simulated controllers, in all positions and with one, two and four. On a console, a single
controller in position 2 played and left a one-player game.
