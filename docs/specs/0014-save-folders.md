# 0014: Scores and settings

## Problem

- High scores are only kept if there's a `scores` folder with FBA's `hiscore.dat` in it, and settings of games with an
  EEPROM only if there's a `config\games` one. Nothing makes them or says so.
- If a score can't be written, `HiscoreExit()` closes a file that was never opened, which can crash
  (`src/burn/hiscore.cpp:596`).
- Each missing picture leaves lines in the log: 284 of the 291 in the last one from a console.

## What to do

- Make `scores` and `config\games` beside the `.xex` as the program starts, if they're missing. Log it if they can't be.
- Close the score file only if it was opened.
- Look for a picture in a list of the folder's files, read once, before opening it. The list of ROMs already works so.
- Say in the README that high scores need `hiscore.dat`, and where it goes.

Street Fighter III's widescreen patch writes its settings with the bytes in the wrong order on the console
(`Cps3Reset`, words 0x11 and 0x29). Fix it before keeping CPS3's settings, which aren't saved today.

Save states aren't part of this.

## Done when

- [ ] On a console with only the `.xex` and `roms`, settings changed in a game with an EEPROM are still there after
      closing the program.
- [ ] The same for a high score, with `hiscore.dat` in place.
- [ ] With `scores` read-only or the disk full, games end well.
- [ ] Browsing 50 games without pictures adds no lines to the log.
