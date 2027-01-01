#ifndef FBA_ROMS_H
#define FBA_ROMS_H

// Lists the .zip files in the roms folder beside the .xex, and in the folders in it. Returns how many there are. It has to
// run before roms_open.
UINT32 roms_scan();
// Whether that list has a game's.
bool roms_has(const char *name);

// Finds the active driver's ROMs in its .zip files and has the core load them from there. False, with the reason in the
// log, if one the game needs is missing.
bool roms_open();
// ROMs the core asked for that couldn't be read. Not every driver stops at that, and the game would run with gaps.
UINT32 roms_unread();
// What was wrong, for the player, or "".
const char *roms_problem();
void roms_close();

#endif
