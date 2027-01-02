#ifndef FBA_MENU_H
#define FBA_MENU_H

// The list of games, its search and its filters, on a display open for an image of SKIN_WIDTH x SKIN_HEIGHT.

// Loads the fonts and looks for the games. The list says so if there are none.
void menu_open();
// Ends what menu_open started.
void menu_close();
// Lets the player pick a game and makes its driver the active one. False once they press both sticks in, or the display
// fails.
bool menu_choose();
// Shows the loading screen of the game picked.
void menu_show_loading();
// Moves its bar on, as the ROMs are read.
void menu_loading_progress(UINT32 read, UINT32 total);
// Says why the game didn't start, until A or B is pressed. True to try it again.
bool menu_show_problem(const char *problem);

#endif
