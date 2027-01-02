#ifndef FBA_INPUT_H
#define FBA_INPUT_H

// Takes the active driver's inputs and sets its DIP switches to their defaults.
void input_open();
// Reads the controllers into the game's inputs. False once a player presses both sticks in.
bool input_read();
// For going back to a paused game: what's held then isn't passed to it until it has been let go.
void input_resume();

enum {
	MENU_UP = 1 << 0,
	MENU_DOWN = 1 << 1,
	MENU_LEFT = 1 << 2,
	MENU_RIGHT = 1 << 3,
	MENU_ACCEPT = 1 << 4,
	MENU_SCAN = 1 << 5,
	MENU_PREVIOUS = 1 << 6,
	MENU_NEXT = 1 << 7,
	MENU_PAGE_UP = 1 << 8,
	MENU_PAGE_DOWN = 1 << 9,
	MENU_BACK = 1 << 10,	// B
	MENU_X = 1 << 11,
	MENU_Y = 1 << 12,
	MENU_START = 1 << 13,
	MENU_RANDOM = 1 << 14,	// the right stick, pressed in
	MENU_LEAVE = 1 << 15,	// the last
};
// What any of the controllers holds down, for the menu.
UINT32 input_menu();

#endif
