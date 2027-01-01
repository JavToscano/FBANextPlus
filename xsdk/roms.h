#ifndef FBA_ROMS_H
#define FBA_ROMS_H

// Finds the active driver's ROMs in its .zip files and has the core load them from there. False, with the reason in the
// log, if one the game needs is missing.
bool roms_open();
void roms_close();

#endif
