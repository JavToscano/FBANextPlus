# 0044: Save scores before the game ends

## Problem

High scores and the settings of games with an EEPROM are only written on leaving a game. Switching the console off loses
them.

## Cause

`HiscoreExit()` and `EEPROMExit()` write them, and both only run from `BurnDrvExit()`.

## What to do

- Write them each time the game is paused too. Split writing from ending in `src/burn/hiscore.cpp` and
  `src/burn/devices/eeprom.cpp`.
- Keep the check that the scores had been set up, so that pausing early doesn't write over those saved before.
- Write to another name first and rename it.
- Do the same with the memory of [0038](0038-game-memory.md).

## Done when

- [ ] On a console, a high score is there after pausing and switching the console off.
- [ ] So is a setting of a game with an EEPROM.
- [ ] Pausing as a game starts doesn't lose the scores saved before.
