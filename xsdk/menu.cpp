// FBANext's list of games, laid out as its skin has it (src/intf/Skin/RomList.xui) and drawn without XUI.
#include <algorithm>
#include <string>
#include <time.h>
#include <vector>

#include "burnint.h"
#include "input.h"
#include "menu.h"
#include "png.h"
#include "roms.h"
#include "skin.h"
#include "video.h"

extern "C" {
#include "xsdk/log.h"
#include "xsdk/thread.h"
}

enum {
	ROWS = 14,
	ROW_HEIGHT = 38,
	LIST_X = 69,
	LIST_Y = 102,
	LIST_WIDTH = 590,
	INFO_X = 819,
	INFO_WIDTH = 430,
	PICTURE_WIDTH = 216,
	PICTURE_HEIGHT = 159,
	PICTURE_Y = 533,
	TITLE_X = 738,
	PREVIEW_X = 1011,
	WHITE = 0xFFFFFF,
	GREY = 0xEBEBEB,
	GREEN = 0xC9FF00,
	RED = 0xFF8080,
	POLL_MS = 8,
	// A direction held moves again after the first, then every one of the others.
	FIRST_REPEAT_MS = 350,
	REPEAT_MS = 50,
	// Pictures are read once the list has been still this long, as the disk would hold it up.
	PICTURE_DELAY_MS = 200,
};

enum Focus {
	FOCUS_LIST,
	FOCUS_CLONES,
	FOCUS_PLAYERS,
};

struct Filter {
	const char *name;
	INT32 hardware;	// the driver's hardware code's top byte, or ALL
};

struct Flag {
	INT32 flag;
	const char *name;
};

struct Entry {
	UINT32 driver;
	std::string name;
};

static const INT32 ALL = -1;

static const Filter filters[] = {
	{ "All Hardware", ALL },
	{ "Capcom CPS1", HARDWARE_PREFIX_CAPCOM >> 24 },
	{ "Capcom CPS2", HARDWARE_PREFIX_CPS2 >> 24 },
	{ "Capcom CPS3", HARDWARE_PREFIX_CPS3 >> 24 },
	{ "NeoGeo", HARDWARE_PREFIX_SNK >> 24 },
	{ "Taito", HARDWARE_PREFIX_TAITO >> 24 },
	{ "Sega", HARDWARE_PREFIX_SEGA >> 24 },
	{ "IGS PGM", HARDWARE_PREFIX_IGS_PGM >> 24 },
	{ "Psikyo", HARDWARE_PREFIX_PSIKYO >> 24 },
	{ "Konami", HARDWARE_PREFIX_KONAMI >> 24 },
	{ "Kaneko", HARDWARE_PREFIX_KANEKO >> 24 },
	{ "Cave", HARDWARE_PREFIX_CAVE >> 24 },
	{ "Toaplan", HARDWARE_PREFIX_TOAPLAN >> 24 },
	{ "Irem", HARDWARE_PREFIX_IREM >> 24 },
	{ "Data East", HARDWARE_PREFIX_DATAEAST >> 24 },
	{ "Galaxian", HARDWARE_PREFIX_GALAXIAN >> 24 },
	{ "Pacman", HARDWARE_PREFIX_PACMAN >> 24 },
	{ "Technos", HARDWARE_PREFIX_TECHNOS >> 24 },
	{ "Pre 90's", HARDWARE_PREFIX_MISC_PRE90S >> 24 },
	{ "Post 90's", HARDWARE_PREFIX_MISC_POST90S >> 24 },
	{ "Sega Megadrive", HARDWARE_PREFIX_SEGA_MEGADRIVE >> 24 },
	{ "PC Engine", HARDWARE_PREFIX_PCENGINE >> 24 },
	{ "SNES", HARDWARE_PREFIX_NINTENDO_SNES >> 24 },
	{ "Seta", HARDWARE_PREFIX_SETA >> 24 },
};
static const INT32 FILTERS = sizeof filters / sizeof filters[0];

static const Flag genres[] = {
	{ GBF_HORSHOOT, "Shooter - Horizontal" }, { GBF_VERSHOOT, "Shooter - Vertical" },
	{ GBF_SCRFIGHT, "Fighter - Scrolling" }, { GBF_VSFIGHT, "Fighter - Versus" }, { GBF_BIOS, "BIOS" },
	{ GBF_BREAKOUT, "Breakout" }, { GBF_CASINO, "Casino" }, { GBF_BALLPADDLE, "Ball & Paddle" }, { GBF_MAZE, "Maze" },
	{ GBF_MINIGAMES, "Mini-Games" }, { GBF_PINBALL, "Pinball" }, { GBF_PLATFORM, "Platform" },
	{ GBF_PUZZLE, "Puzzle" }, { GBF_QUIZ, "Quiz" }, { GBF_SPORTSMISC, "Sports - Misc" },
	{ GBF_SPORTSFOOTBALL, "Sports - Football" }, { GBF_MISC, "Misc" }, { GBF_MAHJONG, "Mahjong" },
	{ GBF_RACING, "Racing" }, { GBF_SHOOT, "Shooter - Other" }, { 0, NULL },
};

static const Flag families[] = {
	{ FBF_MSLUG, "Metal Slug" }, { FBF_SF, "Street Fighter" }, { FBF_KOF, "King of Fighters" },
	{ FBF_DSTLK, "Darkstalkers" }, { FBF_FATFURY, "Fatal Fury" }, { FBF_SAMSHO, "Samurai Shodown" },
	{ FBF_19XX, "19XX" }, { FBF_SONICWI, "Aero Fighters" }, { FBF_PWRINST, "Power Instinct" }, { 0, NULL },
};

static const Flag boards[] = {
	{ BDF_PROTOTYPE, "Prototype" }, { BDF_BOOTLEG, "Bootleg" }, { BDF_HACK, "Hack" }, { BDF_HOMEBREW, "Homebrew" },
	{ BDF_DEMO, "Demo" }, { 0, NULL },
};

static UINT16 screen[SKIN_WIDTH * SKIN_HEIGHT];
static UINT16 title_picture[PICTURE_WIDTH * PICTURE_HEIGHT];
static UINT16 preview_picture[PICTURE_WIDTH * PICTURE_HEIGHT];
static bool has_title;
static bool has_preview;
static std::vector<Entry> games;	// those there are .zip files for
static std::vector<UINT32> shown;	// those the filters let through
static INT32 selected;
static INT32 first_row;
static INT32 filter;
static bool hide_clones;
static bool only_3_or_4_players;
static Focus focus;

static UINT32 now_ms()
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (UINT32)((UINT64)now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

static std::string text_of(UINT32 which)
{
	const char *text = BurnDrvGetTextA(which);
	return text ? text : "";
}

static bool by_name(const Entry &a, const Entry &b)
{
	const int order = strcasecmp(a.name.c_str(), b.name.c_str());
	return order ? order < 0 : a.driver < b.driver;
}

static void find_games()
{
	const UINT32 start = now_ms();
	const UINT32 zips = roms_scan();
	games.clear();
	for (nBurnDrvActive = 0; nBurnDrvActive < nBurnDrvCount; nBurnDrvActive++) {
		if ((BurnDrvGetFlags() & BDF_BOARDROM) || !roms_has(BurnDrvGetTextA(DRV_NAME)))
			continue;
		Entry entry;
		entry.driver = nBurnDrvActive;
		entry.name = text_of(DRV_FULLNAME);
		games.push_back(entry);
	}
	nBurnDrvActive = 0;
	std::sort(games.begin(), games.end(), by_name);
	xsdk_log_write("menu: %u games in %u .zip files, found in %u ms", (unsigned)games.size(), (unsigned)zips,
		(unsigned)(now_ms() - start));
}

static void select(INT32 row)
{
	const INT32 last = (INT32)shown.size() - 1;
	selected = row > last ? last : row;
	if (selected < 0)
		selected = 0;
	if (first_row > selected)
		first_row = selected;
	if (first_row < selected - ROWS + 1)
		first_row = selected - ROWS + 1;
	has_title = false;
	has_preview = false;
}

// Goes through the filters again, staying on the same game if it's still there.
static void apply_filters()
{
	const INT32 before = selected < (INT32)shown.size() ? (INT32)games[shown[selected]].driver : -1;
	INT32 row = 0;
	shown.clear();
	for (UINT32 i = 0; i < games.size(); i++) {
		nBurnDrvActive = games[i].driver;
		const INT32 hardware = (BurnDrvGetHardwareCode() & ~HARDWARE_PREFIX_CARTRIDGE) >> 24;
		if (filters[filter].hardware != ALL && filters[filter].hardware != hardware)
			continue;
		if ((hide_clones && (BurnDrvGetFlags() & BDF_CLONE)) || (only_3_or_4_players && BurnDrvGetMaxPlayers() < 3))
			continue;
		if ((INT32)games[i].driver == before)
			row = (INT32)shown.size();
		shown.push_back(i);
	}
	first_row = 0;
	select(row);
}

static std::string names_of(const Flag *flags, INT32 set)
{
	std::string names;
	for (; flags->name; flags++)
		if (set & flags->flag)
			names += (names.empty() ? "" : ", ") + std::string(flags->name);
	return names;
}

static void draw_info(const char *label, INT32 y, const std::string &text)
{
	skin_text(screen, FONT_INFO, 700, y, 110, ALIGN_RIGHT, GREEN, label);
	skin_text(screen, FONT_INFO, INFO_X, y, INFO_WIDTH, ALIGN_LEFT, WHITE, text.c_str());
}

static void draw_game()
{
	if (shown.empty())
		return;
	nBurnDrvActive = games[shown[selected]].driver;
	draw_info("Game Info", 248, text_of(DRV_FULLNAME));

	const std::string parent = text_of(DRV_PARENT);
	std::string name = text_of(DRV_NAME);
	if (!parent.empty())
		name += (BurnDrvGetFlags() & BDF_CLONE ? " (clone of " : " (uses ROMs from ") + parent + ")";
	draw_info("ROM Name", 268, name);

	char players[32];
	snprintf(players, sizeof players, "%d player%s", (int)BurnDrvGetMaxPlayers(),
		BurnDrvGetMaxPlayers() == 1 ? "" : "s max");
	std::string board = names_of(boards, BurnDrvGetFlags());
	board += (board.empty() ? "" : ", ") + std::string(players);
	draw_info("ROM Info", 288, board);

	std::string genre = names_of(genres, BurnDrvGetGenreFlags());
	const std::string family = names_of(families, BurnDrvGetFamilyFlags());
	if (!family.empty())
		genre += " (" + family + ")";
	draw_info("Genre", 306, genre);

	std::string maker = text_of(DRV_MANUFACTURER);
	maker = (maker.empty() ? "Unknown" : maker) + " (" + text_of(DRV_DATE) + ", " + text_of(DRV_SYSTEM)
		+ (BurnDrvGetHardwareCode() & HARDWARE_PREFIX_CARTRIDGE ? " cartridge)" : " hardware)");
	draw_info("Released by", 325, maker);
	draw_info("Notes", 343, text_of(DRV_COMMENT));
}

static void draw_list()
{
	if (shown.empty()) {
		skin_text(screen, FONT_LIST, LIST_X, LIST_Y + ROW_HEIGHT, LIST_WIDTH, ALIGN_LEFT, GREY,
			games.empty() ? "No games in the roms folder" : "No games here");
		return;
	}
	for (INT32 row = 0; row < ROWS && first_row + row < (INT32)shown.size(); row++) {
		const INT32 y = LIST_Y + row * ROW_HEIGHT;
		const bool chosen = first_row + row == selected;
		if (chosen && focus == FOCUS_LIST)
			skin_image(screen, IMAGE_HOVER, 30, y - 13);
		skin_text(screen, FONT_LIST, LIST_X, y + 4, LIST_WIDTH, ALIGN_LEFT, chosen ? WHITE : 0xB0B0B0,
			games[shown[first_row + row]].name.c_str());
	}
}

static void draw_checkbox(INT32 y, bool checked, bool focused, const char *label)
{
	const UINT32 color = focused ? GREEN : GREY;
	skin_fill(screen, 726, y, 20, 20, color, 255);
	skin_fill(screen, 728, y + 2, 16, 16, 0x0F0F0F, 255);
	if (checked)
		skin_fill(screen, 731, y + 5, 10, 10, GREEN, 255);
	skin_text(screen, FONT_INFO, 758, y - 1, 490, ALIGN_LEFT, color, label);
}

static void draw_picture(INT32 x, const char *label, INT32 label_x, INT32 label_width, const UINT16 *pixels)
{
	skin_text(screen, FONT_LABEL, label_x, 511, label_width, ALIGN_CENTRE, WHITE, label);
	if (!pixels) {
		skin_image(screen, IMAGE_NO_TITLE, x, PICTURE_Y);
		return;
	}
	for (INT32 y = 0; y < PICTURE_HEIGHT; y++)
		memcpy(&screen[(PICTURE_Y + y) * SKIN_WIDTH + x], &pixels[y * PICTURE_WIDTH], PICTURE_WIDTH * sizeof *pixels);
}

static void draw(const char *note)
{
	skin_clear(screen);
	draw_list();
	draw_game();
	draw_checkbox(94, hide_clones, focus == FOCUS_CLONES, "Hide Clones");
	draw_checkbox(135, only_3_or_4_players, focus == FOCUS_PLAYERS, "Show 3 or 4 Player Games Only");
	skin_image(screen, IMAGE_LEFT_BUMPER, 757, 22);
	skin_image(screen, IMAGE_RIGHT_BUMPER, 1104, 22);
	skin_text(screen, FONT_TITLE, 825, 42, 274, ALIGN_CENTRE, WHITE, filters[filter].name);
	if (note)
		skin_text(screen, FONT_LIST, 723, 372, 524, ALIGN_CENTRE, RED, note);
	skin_image(screen, IMAGE_BACK, 724, 406);
	skin_text(screen, FONT_LABEL, 764, 413, 480, ALIGN_LEFT, GREY, "Re-Scan Roms");
	skin_image(screen, IMAGE_A, 516, 658);
	skin_text(screen, FONT_LABEL, 555, 665, 130, ALIGN_LEFT, GREY, "Launch Game");
	draw_picture(TITLE_X, "Title Screen", 714, 264, has_title ? title_picture : NULL);
	draw_picture(PREVIEW_X, "InGame Preview", 985, 264, has_preview ? preview_picture : NULL);

	char count[64];
	snprintf(count, sizeof count, "Showing %u of %u games", (unsigned)shown.size(), (unsigned)games.size());
	skin_text(screen, FONT_SMALL, 24, 702, 400, ALIGN_LEFT, GREY, count);
	skin_text(screen, FONT_SMALL, 440, 702, 400, ALIGN_CENTRE, GREY, "LT / RT: page     Both sticks in: exit");
	skin_text(screen, FONT_SMALL, 1056, 702, 200, ALIGN_RIGHT, GREY, "FBANextPlus");
}

// Its own, or else its parent's.
static bool read_picture(const char *folder, UINT16 *pixels)
{
	const std::string names[] = { text_of(DRV_NAME), text_of(DRV_PARENT) };
	for (UINT32 n = 0; n < 2; n++)
		if (!names[n].empty() && png_read((std::string("game:\\") + folder + "\\" + names[n] + ".png").c_str(), pixels,
				PICTURE_WIDTH, PICTURE_HEIGHT))
			return true;
	return false;
}

static void read_pictures()
{
	if (shown.empty())
		return;
	nBurnDrvActive = games[shown[selected]].driver;
	has_title = read_picture("titles", title_picture);
	has_preview = read_picture("previews", preview_picture);
}

static void step_filter(INT32 by)
{
	// Past those with no games.
	const INT32 before = filter;
	do {
		filter = (filter + by + FILTERS) % FILTERS;
		apply_filters();
	} while (shown.empty() && filter != before);
}

static void press(UINT32 button)
{
	if (button == MENU_PREVIOUS || button == MENU_NEXT) {
		step_filter(button == MENU_NEXT ? 1 : -1);
	} else if (button == MENU_SCAN) {
		find_games();
		shown.clear();
		apply_filters();
	} else if (focus == FOCUS_LIST) {
		const INT32 games_shown = (INT32)shown.size();
		switch (button) {
			case MENU_UP: select(selected ? selected - 1 : games_shown - 1); break;
			case MENU_DOWN: select(selected < games_shown - 1 ? selected + 1 : 0); break;
			case MENU_PAGE_UP: select(selected - ROWS); break;
			case MENU_PAGE_DOWN: select(selected + ROWS); break;
			case MENU_RIGHT: focus = FOCUS_CLONES; break;
		}
	} else {
		switch (button) {
			case MENU_UP: focus = FOCUS_CLONES; break;
			case MENU_DOWN: focus = FOCUS_PLAYERS; break;
			case MENU_LEFT: focus = FOCUS_LIST; break;
			case MENU_ACCEPT: {
				bool *option = focus == FOCUS_CLONES ? &hide_clones : &only_3_or_4_players;
				*option = !*option;
				apply_filters();
				break;
			}
		}
	}
}

void menu_open()
{
	skin_open();
	find_games();
	apply_filters();
}

bool menu_choose()
{
	static const UINT32 repeating = MENU_UP | MENU_DOWN | MENU_PAGE_UP | MENU_PAGE_DOWN;
	// What's held from before, such as the sticks that ended a game, has to be let go first.
	UINT32 before = ~0u;
	UINT32 repeat_at = 0;
	UINT32 moved_at = now_ms();
	bool pictures_due = true;
	bool changed = true;
	UINT32 screens = 0;
	UINT32 drawing_ms = 0;
	UINT32 slowest_ms = 0;
	for (;;) {
		const UINT32 held = input_menu();
		const UINT32 now = now_ms();
		UINT32 pressed = held & ~before;
		if (pressed)
			repeat_at = now + FIRST_REPEAT_MS;
		else if ((held & before & repeating) && repeat_at && (INT32)(now - repeat_at) >= 0) {
			pressed = held & repeating;
			repeat_at = now + REPEAT_MS;
		}
		if (!(held & repeating))
			repeat_at = 0;
		before = held;

		if (pressed & MENU_LEAVE)
			return false;
		if ((pressed & MENU_ACCEPT) && focus == FOCUS_LIST && !shown.empty()) {
			nBurnDrvActive = games[shown[selected]].driver;
			if (screens)
				xsdk_log_write("menu: %u screens, %u ms each, the slowest %u ms", (unsigned)screens,
					(unsigned)(drawing_ms / screens), (unsigned)slowest_ms);
			return true;
		}
		for (UINT32 button = 1; button < MENU_LEAVE; button <<= 1)
			if (pressed & button)
				press(button);
		if (pressed) {
			changed = true;
			pictures_due = true;
			moved_at = now;
		} else if (pictures_due && now - moved_at >= PICTURE_DELAY_MS) {
			read_pictures();
			pictures_due = false;
			changed = true;
		}
		if (!changed) {
			xsdk_thread_sleep(POLL_MS);
			continue;
		}
		const UINT32 start = now_ms();
		draw(NULL);
		const UINT32 took = now_ms() - start;
		screens++;
		drawing_ms += took;
		if (took > slowest_ms)
			slowest_ms = took;
		if (!video_show(screen, NULL))
			return false;
		changed = false;
	}
}

void menu_show_loading()
{
	const UINT32 driver = nBurnDrvActive;
	draw("Loading Game....");
	nBurnDrvActive = driver;
	video_show(screen, NULL);
}

void menu_show_problem(const char *problem)
{
	draw(NULL);
	skin_fill(screen, 0, 0, SKIN_WIDTH, SKIN_HEIGHT, 0x000000, 150);
	skin_fill(screen, 290, 270, 700, 180, GREEN, 255);
	skin_fill(screen, 292, 272, 696, 176, 0x0F0F0F, 255);
	skin_text(screen, FONT_LIST, 320, 290, 640, ALIGN_CENTRE, GREEN, "This game couldn't start");
	skin_text(screen, FONT_INFO, 320, 340, 640, ALIGN_CENTRE, WHITE, problem);
	skin_image(screen, IMAGE_A, 600, 395);
	skin_text(screen, FONT_LABEL, 640, 402, 100, ALIGN_LEFT, GREY, "OK");
	if (!video_show(screen, NULL))
		return;
	UINT32 before = ~0u;
	for (;;) {
		const UINT32 held = input_menu();
		if (held & ~before)
			return;
		before = held;
		xsdk_thread_sleep(POLL_MS);
	}
}
