# 0041: Look for games without stopping the screen

## Problem

Looking for games stops the screen until it ends, with "Back" and as the program starts. A console left without new
images can hang (xSDK's `docs/HARDWARE.md`), and a large collection on a slow disk takes longest.

## Cause

`find_games()` reads the folders on the thread that draws (`xsdk/menu.cpp:252`). As the program starts, it does so
before the display is open.

## What to do

- Measure first: the log already says how many milliseconds it took. Write here what a large collection takes on a
  console. If it's short, close this without changes.
- Otherwise read the folders on another thread, and keep showing images meanwhile with a message.
- Use the core's list of drivers only on the main thread: `nBurnDrvActive` is shared.
- Long starts have the same problem: the loading screen only changes when a ROM ends. Measure the longest one too.

[0032](0032-incomplete-games.md) reads every `.zip` file's index, so do this one first.

## Done when

- [ ] The times on a console are written here.
- [ ] Rescanning 2,900 `.zip` files keeps showing images, and ends with the same list.
