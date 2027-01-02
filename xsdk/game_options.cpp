#include <stdio.h>
#include <string.h>
#include <string>

#include "burnint.h"
#include "game_options.h"
#include "xsdk/log.h"

// Buttons for all games, next to the games' folder.
static const char BUTTONS_FILE[] = "game:\\config\\buttons.txt";

GameOptions game_options;
// Whether the game has buttons of its own, which its file then keeps.
static bool own_buttons;

static std::string game_file()
{
	char path[128];
	snprintf(path, sizeof path, "game:\\config\\games\\%s.options", BurnDrvGetTextA(DRV_NAME));
	return path;
}

static void default_buttons()
{
	for (INT32 i = 0; i < PAD_BUTTONS; i++)
		game_options.buttons[i] = i;
}

// A line's eight buttons, if each is there once.
static bool read_buttons(const char *line)
{
	INT32 read[PAD_BUTTONS];
	int b[PAD_BUTTONS];
	if (sscanf(line, "buttons %d %d %d %d %d %d %d %d", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7])
			!= PAD_BUTTONS)
		return false;
	UINT32 seen = 0;
	for (INT32 i = 0; i < PAD_BUTTONS; i++) {
		if (b[i] < 0 || b[i] >= PAD_BUTTONS)
			return false;
		seen |= 1 << b[i];
		read[i] = b[i];
	}
	if (seen != (1 << PAD_BUTTONS) - 1)
		return false;
	memcpy(game_options.buttons, read, sizeof read);
	return true;
}

// Lines that make no sense are left out.
void options_load()
{
	game_options.dips.clear();
	game_options.volume = VOLUME_NORMAL;
	default_buttons();
	own_buttons = false;
	char line[128];
	FILE *file = fopen(BUTTONS_FILE, "r");
	if (file) {
		while (fgets(line, sizeof line, file))
			read_buttons(line);
		fclose(file);
	}
	file = fopen(game_file().c_str(), "r");
	if (!file)
		return;
	while (fgets(line, sizeof line, file)) {
		int input, mask, setting, volume;
		if (sscanf(line, "dip %d %d %d", &input, &mask, &setting) == 3 && input >= 0 && mask >= 0 && mask <= 0xFF
				&& setting >= 0 && setting <= 0xFF) {
			const DipChange change = { input, (UINT8)mask, (UINT8)setting };
			options_set_dip(change);
		} else if (sscanf(line, "volume %d", &volume) == 1 && volume >= 0 && volume <= VOLUME_MOST) {
			game_options.volume = volume;
		} else if (read_buttons(line)) {
			own_buttons = true;
		}
	}
	fclose(file);
}

static void write_buttons(FILE *file)
{
	fprintf(file, "buttons");
	for (INT32 i = 0; i < PAD_BUTTONS; i++)
		fprintf(file, " %d", (int)game_options.buttons[i]);
	fprintf(file, "\n");
}

// Under another name first, so that switching the console off doesn't leave half a file.
static bool finish(FILE *file, const std::string &unfinished, const char *path)
{
	bool written = !ferror(file);
	written = fclose(file) == 0 && written;
	if (written && rename(unfinished.c_str(), path) == 0)
		return true;
	xsdk_log_write("options: %s couldn't be saved", path);
	return false;
}

bool options_save()
{
	const std::string path = game_file();
	const std::string unfinished = path + ".new";
	FILE *file = fopen(unfinished.c_str(), "w");
	if (!file)
		return false;
	for (size_t i = 0; i < game_options.dips.size(); i++)
		fprintf(file, "dip %d %d %d\n", (int)game_options.dips[i].input, game_options.dips[i].mask,
			game_options.dips[i].setting);
	if (game_options.volume != VOLUME_NORMAL)
		fprintf(file, "volume %d\n", (int)game_options.volume);
	if (own_buttons)
		write_buttons(file);
	return finish(file, unfinished, path.c_str());
}

bool options_save_buttons_for_all()
{
	const std::string unfinished = std::string(BUTTONS_FILE) + ".new";
	FILE *file = fopen(unfinished.c_str(), "w");
	if (!file)
		return false;
	write_buttons(file);
	if (!finish(file, unfinished, BUTTONS_FILE))
		return false;
	own_buttons = false;
	return options_save();
}

void options_set_dip(const DipChange &change)
{
	for (size_t i = 0; i < game_options.dips.size(); i++)
		if (game_options.dips[i].input == change.input && game_options.dips[i].mask == change.mask) {
			game_options.dips[i].setting = change.setting;
			return;
		}
	game_options.dips.push_back(change);
}

void options_swap_buttons(INT32 first, INT32 second)
{
	const INT32 kept = game_options.buttons[first];
	game_options.buttons[first] = game_options.buttons[second];
	game_options.buttons[second] = kept;
	own_buttons = true;
}

void options_reset_buttons()
{
	default_buttons();
	own_buttons = true;
}
