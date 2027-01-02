# 0038: Keep each game's own memory

## Problem

Settings and records that a board keeps in battery-backed memory are lost on leaving the game: Neo Geo MVS, CPS3, IGS
PGM and others. Only loading a save state brings them back.

## Cause

The program only keeps the common EEPROM, which `src/burn/devices/eeprom.cpp` writes itself, and the scores in
`hiscore.dat`. The rest is offered by `BurnAreaScan()` with `ACB_NVRAM`, in 19 files, and nothing asks for it.

## What to do

- After a game starts, load its memory with `ACB_NVRAM | ACB_WRITE`. As it ends, save it with `ACB_NVRAM | ACB_READ`. Do
  neither for a game that gives nothing.
- Keep it in `config\games\`, under a name that isn't the EEPROM's `.nv`, which some of these games have too. Write to
  another name first and rename it.
- Check the size before loading, so that a damaged file leaves the game as it started.
- Load a save state after this memory, as the state has its own copy.
- Check that CPS3's settings are in the right byte order first ([0014](0014-save-folders.md)).
- PGM gives all of its 68000's memory as this. Check that its games start well with it.

## Done when

- [ ] On a console, a setting changed in `mslug`'s service menu is there after closing the program. So is one in
      `sfiii3`.
- [ ] `kov` and `ket` start well with their memory kept.
- [ ] A file cut short is ignored, and the game starts.
