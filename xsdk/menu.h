#ifndef FBA_MENU_H
#define FBA_MENU_H

// The list of games, its search and its filters, on a display open for an image of SKIN_WIDTH x SKIN_HEIGHT.
#include "video.h"

// Loads the fonts and looks for the games. The list says so if there are none.
void menu_open();
// Ends what menu_open started.
void menu_close();
// Lets the player pick a game and makes its driver the active one. False once they press both sticks in, or the display
// fails.
bool menu_choose();
// Puts the game picked first among the recent ones, once it has started.
void menu_played();
// Shows the loading screen of the game picked.
void menu_show_loading();
// Moves its bar on, as the ROMs are read.
void menu_loading_progress(UINT32 read, UINT32 total);
// Asks, over the loading screen, whether to go on from where the game was left. True to.
bool menu_ask_continue();
// True if menu_choose ended to start a newer program, just installed.
bool menu_updated();
enum PauseResult {
	PAUSE_RESUME,
	PAUSE_RESTART,	// the game, from its start
	PAUSE_QUIT,
};
// The pause screen, over the game's last image darkened, until the player picks how to go on.
PauseResult menu_pause(const UINT16 *pixels, const VideoImage *image);
// Sets how a game's image is shown, as the player has it.
void menu_apply_picture(VideoImage *image);
// Says why the game didn't start, until A or B is pressed. True to try it again.
bool menu_show_problem(const char *problem);

#endif
