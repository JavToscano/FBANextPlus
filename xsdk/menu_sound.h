#ifndef FBA_MENU_SOUND_H
#define FBA_MENU_SOUND_H

#include <stdbool.h>

// The menu's sounds. They and the game's sound share one output: close this before sound_open.
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	MENU_SOUND_MOVE,
	MENU_SOUND_SELECT,
	MENU_SOUND_BACK,
	MENU_SOUND_SYSTEM,
} MenuSound;

// Without sound, the menu still works.
void menu_sound_open(void);
// On unless turned off. While off, nothing plays.
void menu_sound_enable(bool on);
// Plays a sound in place of the one playing. Never waits.
void menu_sound_play(MenuSound sound);
// Lets the sound playing end, then frees the output.
void menu_sound_close(void);

#ifdef __cplusplus
}
#endif

#endif
