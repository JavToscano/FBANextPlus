# 0029: Cheats

## Problem

The core applies cheats, but nothing reads the files or offers them.

## What to do

- Read FBA's `cheats\<driver>.ini`, or the parent's, beside the `.xex`.
- "Cheats" on the pause screen, only for games with a file. All off at each start.
- Add the texts to `xsdk/lang/en.txt` and `es.txt`, and the buttons to the README.

## Done when

- [ ] On a console, infinite credits works in one Capcom and one Neo Geo game, and can be turned off.
- [ ] A file that can't be read leaves the game as it is.
