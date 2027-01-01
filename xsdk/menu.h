#ifndef FBA_MENU_H
#define FBA_MENU_H

// FBANext's list of games, on a display open for an image of SKIN_WIDTH x SKIN_HEIGHT.

// Loads the skin and looks for the games. The list says so if there are none.
void menu_open();
// Lets the player pick a game and makes its driver the active one. False once they press both sticks in, or the display
// fails.
bool menu_choose();
// Leaves the list on screen with a note that the game is loading.
void menu_show_loading();
// Says why the game didn't start, until a button is pressed.
void menu_show_problem(const char *problem);

#endif
