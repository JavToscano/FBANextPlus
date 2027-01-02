#ifndef FBA_GAME_OPTIONS_H
#define FBA_GAME_OPTIONS_H

// What the player changes of one game, kept in config\games\<driver>.options.
#include <vector>

enum {
	// A, B, X, Y, LB, RB, LT, RT.
	PAD_BUTTONS = 8,
	VOLUME_NORMAL = 100,
	VOLUME_MOST = 200,
	VOLUME_STEP = 10,
};

// A DIP switch's bits, in one of the driver's inputs.
struct DipChange {
	INT32 input;
	UINT8 mask;
	UINT8 setting;
};

struct GameOptions {
	std::vector<DipChange> dips;
	// Each controller button acts as this one of the layout the game starts with.
	INT32 buttons[PAD_BUTTONS];
	INT32 volume;	// percent
};

extern GameOptions game_options;

// The active driver's, with the buttons set for all games unless it has its own.
void options_load();
bool options_save();
// Makes the buttons every game's, but for those with their own.
bool options_save_buttons_for_all();
void options_set_dip(const DipChange &change);
// Swaps what two controller buttons do, and keeps it as this game's own.
void options_swap_buttons(INT32 first, INT32 second);
void options_reset_buttons();

#endif
