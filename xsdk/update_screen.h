#ifndef FBA_UPDATE_SCREEN_H
#define FBA_UPDATE_SCREEN_H

#include <stdint.h>

// The update screen, over what `behind` shows. Asked for, it says how the check went; otherwise it only stays if there's
// a newer release. True once one is installed, which update_restart() then starts.
bool update_screen(const uint16_t *behind, bool asked);
// Starts the program again, as the one just installed. Returns only if it can't.
void update_restart();

#endif
