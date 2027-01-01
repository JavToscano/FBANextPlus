# 0004: Games without emulated sound

## Problem

The core has no sound for 26 games, such as Fire Shark, Vimana, Tekipaki, Ghox and some bootlegs of The Punisher. Their
drivers never write to the sound buffer, so after another game its last frame would repeat as a buzz.

This comes from reading the code. It hasn't been heard.

## Cause

`run()` keeps its buffer from one game to the next and never clears it (`xsdk/main.cpp:81`).

## What to do

Clear the buffer before each `BurnDrvFrame()`. It's 3 KB a frame, which costs nothing that can be measured.

## Done when

- [ ] `fireshrk` after `sf2` is silent.
- [ ] `sf2`, `mslug`, `mvsc`, `sfiii3` and `1941` give the same sound hashes as before.
