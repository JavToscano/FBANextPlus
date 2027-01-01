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

// Called as each of the game's ROMs is read, with how many have been and how many there are. NULL for none.
void roms_on_progress(void (*progress)(UINT32 read, UINT32 total));
// The size of the game's ROMs, in bytes, once roms_open has run.
UINT32 roms_size();

struct RomFault {
	char name[64];
	bool missing;	// or else found, but not the expected dump
};
// The ROMs roms_open didn't find as the game needs them, missing ones first. The list lasts until the next roms_open.
UINT32 roms_faults(const RomFault **faults);

#endif
