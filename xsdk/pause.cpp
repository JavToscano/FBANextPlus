// The pause screen and what it leads to, over the game's last image darkened.
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "burnint.h"
#include "cheats.h"
#include "game_options.h"
#include "input.h"
#include "lang.h"
#include "menu.h"
#include "menu_sound.h"
#include "menu_state.h"
#include "skin.h"
#include "sound.h"
#include "video.h"

static UINT16 screen[SKIN_WIDTH * SKIN_HEIGHT] VIDEO_ALIGNED;
static UINT16 darkened[SKIN_WIDTH * SKIN_HEIGHT];
// What was held at the last screen shown, so that each press counts once.
static UINT32 before;
// The display failed: every screen is left.
static bool no_display;

// The game's image as video.c shows it in the cabinet's shape, darkened.
static void draw_darkened(const UINT16 *pixels, const VideoImage *image)
{
	INT32 width = SKIN_WIDTH, height = SKIN_HEIGHT;
	if (image->aspect_x * SKIN_HEIGHT < image->aspect_y * SKIN_WIDTH)
		width = SKIN_HEIGHT * image->aspect_x / image->aspect_y;
	else
		height = SKIN_WIDTH * image->aspect_y / image->aspect_x;
	const INT32 left = (SKIN_WIDTH - width) / 2, top = (SKIN_HEIGHT - height) / 2;
	memset(darkened, 0, sizeof darkened);
	for (INT32 y = 0; y < height; y++)
		for (INT32 x = 0; x < width; x++) {
			// A vertical game's image lies on its side.
			INT32 u = image->vertical ? height - 1 - y : x;
			INT32 v = image->vertical ? x : y;
			const INT32 across = image->vertical ? height : width;
			const INT32 down = image->vertical ? width : height;
			if (image->flipped) {
				u = across - 1 - u;
				v = down - 1 - v;
			}
			const UINT16 color = pixels[v * (INT32)image->height / down * (INT32)image->width
				+ u * (INT32)image->width / across];
			// A quarter of each of its three.
			darkened[(top + y) * SKIN_WIDTH + left + x] = (color >> 2) & 0x39E7;
		}
}

// A screen of rows, and where the player is on it.
struct Screen {
	const char *title;
	std::vector<Row> rows;
	INT32 chosen;
	INT32 first;
	std::string message;
	const char *does;	// what A does
};

// Draws the screen and presents it until something is pressed: the buttons, or 0 if the display fails.
static UINT32 wait_press(Screen &shown)
{
	const INT32 count = (INT32)shown.rows.size();
	if (shown.chosen >= count)
		shown.chosen = count - 1;
	if (shown.chosen < 0)
		shown.chosen = 0;
	if (shown.first > shown.chosen)
		shown.first = shown.chosen;
	if (shown.first < shown.chosen - PAUSE_ROWS + 1)
		shown.first = shown.chosen - PAUSE_ROWS + 1;
	memcpy(screen, darkened, sizeof screen);
	draw_rows(screen, shown.title, shown.rows, shown.chosen, shown.first, shown.message, shown.does);
	for (;;) {
		const UINT32 held = input_menu();
		const UINT32 pressed = held & ~before;
		before = held;
		if (pressed)
			return pressed;
		// Even when nothing changes, as in menu_choose.
		if (!video_show(screen)) {
			no_display = true;
			return 0;
		}
	}
}

// Moves up and down the rows. True if it did.
static bool move(Screen &shown, UINT32 pressed)
{
	const INT32 count = (INT32)shown.rows.size();
	if (!count || !(pressed & (MENU_UP | MENU_DOWN)))
		return false;
	shown.chosen = (shown.chosen + (pressed & MENU_UP ? count - 1 : 1)) % count;
	shown.message.clear();
	menu_sound_play(MENU_SOUND_MOVE);
	return true;
}

static void add_row(Screen &shown, const std::string &label, const std::string &value = "", bool changes = false)
{
	const Row row = { label, value, changes };
	shown.rows.push_back(row);
}

// -1, 1 or 0: which way a value is being changed.
static INT32 step_of(UINT32 pressed)
{
	return pressed & MENU_LEFT ? -1 : pressed & (MENU_RIGHT | MENU_ACCEPT) ? 1 : 0;
}

// True once a state is loaded.
static bool slots_screen(bool loading)
{
	Screen shown = Screen();
	shown.title = loading ? "LOAD" : "SAVE";
	shown.does = "Choose";
	INT32 replacing = -1;
	for (;;) {
		StateSlot slots[STATE_SLOTS];
		shown.rows.clear();
		for (INT32 i = 0; i < STATE_SLOTS; i++) {
			time_t saved;
			slots[i] = state_slot(i, &saved);
			char label[32];
			snprintf(label, sizeof label, "%s %d", tr("Slot"), (int)i + 1);
			char when[32] = "";
			const struct tm *const date = slots[i] == SLOT_USED ? localtime(&saved) : NULL;
			if (date)
				strftime(when, sizeof when, "%Y-%m-%d %H:%M", date);
			add_row(shown, label, slots[i] == SLOT_EMPTY ? tr("Empty")
				: slots[i] == SLOT_FOREIGN ? tr("From another program") : when);
		}
		const UINT32 pressed = wait_press(shown);
		if (!pressed)
			return false;
		if (pressed & MENU_BACK) {
			menu_sound_play(MENU_SOUND_BACK);
			if (replacing < 0)
				return false;
			replacing = -1;
			shown.message.clear();
			continue;
		}
		if (move(shown, pressed)) {
			replacing = -1;
			continue;
		}
		if (!(pressed & MENU_ACCEPT))
			continue;
		menu_sound_play(MENU_SOUND_SELECT);
		const INT32 slot = shown.chosen;
		if (loading) {
			if (slots[slot] == SLOT_EMPTY)
				continue;
			if (state_load(slot))
				return true;
			shown.message = tr("The state couldn't be loaded.");
		} else if (slots[slot] == SLOT_FOREIGN) {
			shown.message = tr("Another program saved this one.");
		} else if (slots[slot] == SLOT_USED && replacing != slot) {
			replacing = slot;
			shown.message = tr("Write over this slot?");
		} else {
			replacing = -1;
			shown.message = tr(state_save(slot) ? "Saved." : "The state couldn't be saved.");
		}
	}
}

// True to start the game again.
static bool options_screen()
{
	Screen shown = Screen();
	shown.title = "GAME OPTIONS";
	shown.does = "Change";
	for (;;) {
		const std::vector<Dip> dips = input_dips();
		shown.rows.clear();
		for (size_t i = 0; i < dips.size(); i++)
			add_row(shown, dips[i].name, dips[i].current < 0 ? "?" : dips[i].settings[dips[i].current], true);
		add_row(shown, tr("Restart the game"));
		const UINT32 pressed = wait_press(shown);
		if (!pressed || (pressed & MENU_BACK)) {
			menu_sound_play(MENU_SOUND_BACK);
			return false;
		}
		if (move(shown, pressed))
			continue;
		if (shown.chosen == (INT32)dips.size()) {
			if (pressed & MENU_ACCEPT) {
				menu_sound_play(MENU_SOUND_SELECT);
				return true;
			}
			continue;
		}
		const INT32 by = step_of(pressed);
		if (!by)
			continue;
		menu_sound_play(MENU_SOUND_SELECT);
		const Dip &dip = dips[shown.chosen];
		const INT32 count = (INT32)dip.settings.size();
		input_set_dip(dip, dip.current < 0 ? 0 : (dip.current + count + by) % count);
		shown.message = tr(options_save() ? "Some changes need the game restarted." : "It couldn't be saved.");
	}
}

// The controller's buttons in GameOptions' order, and what the menu calls each.
static const char *const PAD_NAMES[PAD_BUTTONS] = { "A", "B", "X", "Y", "LB", "RB", "LT", "RT" };
static const UINT32 PAD_MENU[PAD_BUTTONS] = { MENU_ACCEPT, MENU_BACK, MENU_X, MENU_Y, MENU_PREVIOUS, MENU_NEXT,
	MENU_PAGE_UP, MENU_PAGE_DOWN };

static void buttons_screen()
{
	Screen shown = Screen();
	shown.title = "BUTTONS";
	shown.does = "Change";
	const std::vector<Action> actions = input_actions();
	INT32 waiting = -1;	// the action whose button is awaited
	for (;;) {
		shown.rows.clear();
		for (size_t i = 0; i < actions.size(); i++) {
			const char *name = "";
			for (INT32 b = 0; b < PAD_BUTTONS; b++)
				if (game_options.buttons[b] == actions[i].button)
					name = PAD_NAMES[b];
			add_row(shown, actions[i].name, (INT32)i == waiting ? "..." : name);
		}
		add_row(shown, tr("Use in all games"));
		add_row(shown, tr("Default buttons"));
		const UINT32 pressed = wait_press(shown);
		if (!pressed)
			return;
		if (waiting >= 0) {
			// Any of the eight is taken, B too: Start gives up.
			for (INT32 b = 0; b < PAD_BUTTONS; b++)
				if (pressed & PAD_MENU[b]) {
					for (INT32 had = 0; had < PAD_BUTTONS; had++)
						if (game_options.buttons[had] == actions[waiting].button) {
							options_swap_buttons(had, b);
							break;
						}
					input_apply_buttons();
					shown.message = options_save() ? "" : tr("It couldn't be saved.");
					waiting = -1;
					menu_sound_play(MENU_SOUND_SELECT);
					break;
				}
			if (waiting >= 0 && (pressed & MENU_START)) {
				waiting = -1;
				shown.message.clear();
				menu_sound_play(MENU_SOUND_BACK);
			}
			continue;
		}
		if (pressed & MENU_BACK) {
			menu_sound_play(MENU_SOUND_BACK);
			return;
		}
		if (move(shown, pressed) || !(pressed & MENU_ACCEPT))
			continue;
		menu_sound_play(MENU_SOUND_SELECT);
		if (shown.chosen < (INT32)actions.size()) {
			waiting = shown.chosen;
			shown.message = tr("Press the button for it. Start to leave it.");
		} else if (shown.chosen == (INT32)actions.size()) {
			shown.message = tr(options_save_buttons_for_all() ? "Saved." : "It couldn't be saved.");
		} else {
			options_reset_buttons();
			input_apply_buttons();
			shown.message = options_save() ? "" : tr("It couldn't be saved.");
		}
	}
}

static void picture_screen()
{
	static const char *const filters[VIDEO_FILTERS] = { "Smooth", "Sharp", "AdvMAME" };
	static const char *const sizes[VIDEO_SIZES] = { "Cabinet shape", "Stretched", "Whole pixels" };
	Screen shown = Screen();
	shown.title = "PICTURE";
	shown.does = "Change";
	for (;;) {
		shown.rows.clear();
		add_row(shown, tr("Image"), tr(filters[menu.filter]), true);
		char lines[8];
		snprintf(lines, sizeof lines, "%d%%", (int)menu.scanlines);
		add_row(shown, tr("Scanlines"), menu.scanlines ? lines : tr("Off"), true);
		add_row(shown, tr("Size"), tr(sizes[menu.picture_size]), true);
		const UINT32 pressed = wait_press(shown);
		if (!pressed || (pressed & MENU_BACK)) {
			menu_sound_play(MENU_SOUND_BACK);
			return;
		}
		const INT32 by = step_of(pressed);
		if (move(shown, pressed) || !by)
			continue;
		menu_sound_play(MENU_SOUND_SELECT);
		if (shown.chosen == 0)
			menu.filter = (menu.filter + VIDEO_FILTERS + by) % VIDEO_FILTERS;
		else if (shown.chosen == 1)
			menu.scanlines = (menu.scanlines + 125 + 25 * by) % 125;
		else
			menu.picture_size = (menu.picture_size + VIDEO_SIZES + by) % VIDEO_SIZES;
		menu_save_settings();
	}
}

static void cheats_screen()
{
	Screen shown = Screen();
	shown.title = "CHEATS";
	shown.does = "Change";
	for (;;) {
		const std::vector<CheatLine> cheats = cheats_list();
		shown.rows.clear();
		for (size_t i = 0; i < cheats.size(); i++)
			add_row(shown, cheats[i].name, cheats[i].option, true);
		const UINT32 pressed = wait_press(shown);
		if (!pressed || (pressed & MENU_BACK)) {
			menu_sound_play(MENU_SOUND_BACK);
			return;
		}
		const INT32 by = step_of(pressed);
		if (move(shown, pressed) || !by)
			continue;
		menu_sound_play(MENU_SOUND_SELECT);
		cheats_step(shown.chosen, by);
	}
}

enum Choice {
	CHOICE_RESUME,
	CHOICE_SAVE,
	CHOICE_LOAD,
	CHOICE_OPTIONS,
	CHOICE_BUTTONS,
	CHOICE_PICTURE,
	CHOICE_VOLUME,
	CHOICE_CHEATS,
	CHOICE_QUIT,
};

PauseResult menu_pause(const UINT16 *pixels, const VideoImage *image)
{
	draw_darkened(pixels, image);
	before = ~0u;
	no_display = false;
	const bool states = state_offered();
	Screen shown = Screen();
	shown.title = "PAUSED";
	shown.does = "Choose";
	for (;;) {
		std::vector<Choice> choices;
		shown.rows.clear();
		choices.push_back(CHOICE_RESUME);
		add_row(shown, tr("Resume"));
		if (states) {
			choices.push_back(CHOICE_SAVE);
			add_row(shown, tr("Save"));
			choices.push_back(CHOICE_LOAD);
			add_row(shown, tr("Load"));
		}
		choices.push_back(CHOICE_OPTIONS);
		add_row(shown, tr("Game options"));
		if (!input_actions().empty()) {
			choices.push_back(CHOICE_BUTTONS);
			add_row(shown, tr("Buttons"));
		}
		choices.push_back(CHOICE_PICTURE);
		add_row(shown, tr("Picture"));
		// Its value next to its name, centred as the other rows are.
		char volume[16];
		snprintf(volume, sizeof volume, shown.chosen == (INT32)choices.size() ? "  < %d%% >" : "  %d%%",
			(int)game_options.volume);
		choices.push_back(CHOICE_VOLUME);
		add_row(shown, std::string(tr("Volume")) + volume);
		if (!cheats_list().empty()) {
			choices.push_back(CHOICE_CHEATS);
			add_row(shown, tr("Cheats"));
		}
		choices.push_back(CHOICE_QUIT);
		add_row(shown, tr("Quit to the list"));

		const UINT32 pressed = wait_press(shown);
		// Without a display, there's no game to go on with.
		if (no_display)
			return PAUSE_QUIT;
		if (pressed & MENU_BACK) {
			menu_sound_play(MENU_SOUND_BACK);
			return PAUSE_RESUME;
		}
		if (move(shown, pressed))
			continue;
		const Choice choice = choices[shown.chosen];
		if (choice == CHOICE_VOLUME) {
			const INT32 by = pressed & MENU_LEFT ? -1 : pressed & MENU_RIGHT ? 1 : 0;
			const INT32 volume_after = game_options.volume + by * VOLUME_STEP;
			if (by && volume_after >= 0 && volume_after <= VOLUME_MOST) {
				game_options.volume = volume_after;
				shown.message = options_save() ? "" : tr("It couldn't be saved.");
				menu_sound_play(MENU_SOUND_MOVE);
			}
			continue;
		}
		if (!(pressed & MENU_ACCEPT))
			continue;
		menu_sound_play(MENU_SOUND_SELECT);
		shown.message.clear();
		switch (choice) {
			case CHOICE_RESUME: return PAUSE_RESUME;
			case CHOICE_QUIT: return PAUSE_QUIT;
			case CHOICE_SAVE: slots_screen(false); break;
			case CHOICE_LOAD:
				if (slots_screen(true))
					return PAUSE_RESUME;
				break;
			case CHOICE_OPTIONS:
				if (options_screen())
					return PAUSE_RESTART;
				break;
			case CHOICE_BUTTONS: buttons_screen(); break;
			case CHOICE_PICTURE: picture_screen(); break;
			case CHOICE_VOLUME: break;
			case CHOICE_CHEATS: cheats_screen(); break;
		}
		if (no_display)
			return PAUSE_QUIT;
	}
}
