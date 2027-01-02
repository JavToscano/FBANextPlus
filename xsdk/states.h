#ifndef FBA_STATES_H
#define FBA_STATES_H

// Save states of the running game, in FBA's .fs format.
#include <string>
#include <time.h>

enum {
	STATE_SLOTS = 4,
	// Saved on leaving the game, to continue from.
	STATE_AUTO = -1,
};

enum StateSlot {
	SLOT_EMPTY,
	SLOT_USED,
	// Another program's file that doesn't load here. It isn't written over.
	SLOT_FOREIGN,
};

// The game's state as a file's content. False if the driver has nothing to keep.
bool state_write(std::string &file);
// Puts the game back where the file's content was written. False if it isn't a whole state of this game, and then the
// game isn't touched.
bool state_read(const std::string &file);
// Whether state_read would take it.
bool state_fits(const std::string &file);

// Whether the active driver saves all it needs to go on from a state.
bool state_offered();
// What is in a slot of the active game, from 0, and when it was saved.
StateSlot state_slot(int slot, time_t *saved);
bool state_save(int slot);
bool state_load(int slot);

#endif
