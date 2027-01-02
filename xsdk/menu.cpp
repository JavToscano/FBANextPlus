// The games there are, how they're searched and filtered, and what the buttons do. screens.cpp draws it all.
#include <algorithm>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <set>

#include "burnint.h"
#include "input.h"
#include "lang.h"
#include "menu.h"
#include "menu_sound.h"
#include "menu_state.h"
#include "png.h"
#include "roms.h"
#include "skin.h"
#include "video.h"

extern "C" {
#include "xsdk/log.h"
#include "xsdk/system.h"
#include "xsdk/thread.h"
}

enum {
	// A direction held moves again after the first, then every one of the others.
	FIRST_REPEAT_MS = 350,
	REPEAT_MS = 50,
	// Jumps by letter come slower, to be read, and their letter stays this long.
	JUMP_REPEAT_MS = 200,
	JUMP_SHOWN_MS = 700,
	// Each drawing of the loading screen waits for the display, so not every ROM gets one.
	LOADING_DRAW_MS = 100,
	OPTION_COLUMNS = 3,
	PICTURE_HARDWARE_THREAD = 2,
};

static const INT32 ALL = -1;
static const INT32 FAVORITES = -2;
static const INT32 RECENT = -3;
// The games played last, the newest first, by driver name.
static const char RECENT_FILE[] = "game:\\recent.txt";
static const char RECENT_NEW_FILE[] = "game:\\recent.new";
static std::vector<std::string> recent;
static const size_t MOST_RECENT = 20;
// Next to the program.
static const char SETTINGS_FILE[] = "game:\\settings.txt";
// Each favorite's driver name on a line, those whose .zip isn't there too.
static const char FAVORITES_FILE[] = "game:\\favorites.txt";
static const char FAVORITES_NEW_FILE[] = "game:\\favorites.new";
static std::set<std::string> favorites;
static bool language_chosen;

const System systems[] = {
	{ "All", ALL },
	{ "Favorites", FAVORITES },
	{ "Recent", RECENT },
	{ "CPS1", HARDWARE_PREFIX_CAPCOM >> 24 },
	{ "CPS2", HARDWARE_PREFIX_CPS2 >> 24 },
	{ "CPS3", HARDWARE_PREFIX_CPS3 >> 24 },
	{ "NeoGeo", HARDWARE_PREFIX_SNK >> 24 },
	{ "Cave", HARDWARE_PREFIX_CAVE >> 24 },
	{ "Sega", HARDWARE_PREFIX_SEGA >> 24 },
	{ "Taito", HARDWARE_PREFIX_TAITO >> 24 },
	{ "Konami", HARDWARE_PREFIX_KONAMI >> 24 },
	{ "PGM", HARDWARE_PREFIX_IGS_PGM >> 24 },
	{ "Psikyo", HARDWARE_PREFIX_PSIKYO >> 24 },
	{ "Toaplan", HARDWARE_PREFIX_TOAPLAN >> 24 },
	{ "Kaneko", HARDWARE_PREFIX_KANEKO >> 24 },
	{ "Irem", HARDWARE_PREFIX_IREM >> 24 },
	{ "Data East", HARDWARE_PREFIX_DATAEAST >> 24 },
	{ "Technos", HARDWARE_PREFIX_TECHNOS >> 24 },
	{ "Seta", HARDWARE_PREFIX_SETA >> 24 },
	{ "Galaxian", HARDWARE_PREFIX_GALAXIAN >> 24 },
	{ "Pacman", HARDWARE_PREFIX_PACMAN >> 24 },
	{ "Pre 90s", HARDWARE_PREFIX_MISC_PRE90S >> 24 },
	{ "Post 90s", HARDWARE_PREFIX_MISC_POST90S >> 24 },
	{ "Megadrive", HARDWARE_PREFIX_SEGA_MEGADRIVE >> 24 },
	{ "PC Engine", HARDWARE_PREFIX_PCENGINE >> 24 },
	{ "SNES", HARDWARE_PREFIX_NINTENDO_SNES >> 24 },
};
const INT32 SYSTEMS = sizeof systems / sizeof systems[0];

static const Genre genres[] = {
	{ 0, "All" },
	{ GBF_VSFIGHT, "Versus fighting" }, { GBF_SCRFIGHT, "Beat 'em up" }, { GBF_HORSHOOT, "Horizontal shooter" },
	{ GBF_VERSHOOT, "Vertical shooter" }, { GBF_SHOOT, "Other shooter" }, { GBF_PLATFORM, "Platform" },
	{ GBF_PUZZLE, "Puzzle" }, { GBF_SPORTSFOOTBALL, "Football" }, { GBF_SPORTSMISC, "Sports" },
	{ GBF_RACING, "Racing" }, { GBF_MAZE, "Maze" }, { GBF_BREAKOUT, "Breakout" }, { GBF_BALLPADDLE, "Ball & paddle" },
	{ GBF_PINBALL, "Pinball" }, { GBF_QUIZ, "Quiz" }, { GBF_MAHJONG, "Mahjong" }, { GBF_CASINO, "Casino" },
	{ GBF_MINIGAMES, "Mini-games" }, { GBF_MISC, "Misc" },
};
static const INT32 GENRES = sizeof genres / sizeof genres[0];

static const Genre families[] = {
	{ FBF_MSLUG, "Metal Slug" }, { FBF_SF, "Street Fighter" }, { FBF_KOF, "King of Fighters" },
	{ FBF_DSTLK, "Darkstalkers" }, { FBF_FATFURY, "Fatal Fury" }, { FBF_SAMSHO, "Samurai Shodown" },
	{ FBF_19XX, "19XX" }, { FBF_SONICWI, "Aero Fighters" }, { FBF_PWRINST, "Power Instinct" },
};

static const char *const players[] = { "Any", "2 or more", "3 or more" };
static const char *const clones[] = { "Shown", "Hidden" };
static const char *const sorts[] = { "Name (A-Z)", "Year (newest)", "Year (oldest)" };
static const char *const rows[FILTER_ROWS] = { "System", "Genre", "Players", "Clones", "Sort order" };

const char KEYS[] = "1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM.";

Menu menu;
static INT32 per_system[sizeof systems / sizeof systems[0]];
static UINT16 screen[SKIN_WIDTH * SKIN_HEIGHT];
static Loading loading;
static UINT32 loading_read;
static UINT32 loading_drawn_ms;

const char *row_name(INT32 row)
{
	return tr(rows[row]);
}

INT32 option_count(INT32 row)
{
	const INT32 counts[FILTER_ROWS] = { SYSTEMS, GENRES, 3, 2, 3 };
	return counts[row];
}

const char *system_name(INT32 system)
{
	return tr(systems[system].name);
}

const char *option_name(INT32 row, INT32 option)
{
	switch (row) {
		case ROW_SYSTEM: return system_name(option);
		case ROW_GENRE: return tr(genres[option].name);
		case ROW_PLAYERS: return tr(players[option]);
		case ROW_CLONES: return tr(clones[option]);
	}
	return tr(sorts[option]);
}

INT32 system_games(INT32 system)
{
	return per_system[system];
}

std::string text_of(UINT32 which)
{
	const char *text = BurnDrvGetTextA(which);
	return text ? text : "";
}

static std::string names_of(const Genre *list, INT32 count, INT32 set)
{
	std::string names;
	for (INT32 i = 0; i < count; i++)
		if (set & list[i].flag)
			names += (names.empty() ? "" : ", ") + std::string(tr(list[i].name));
	return names;
}

std::string genre_names(INT32 flags)
{
	return names_of(genres, GENRES, flags);
}

std::string family_names(INT32 flags)
{
	return names_of(families, sizeof families / sizeof families[0], flags);
}

static INT32 system_index(UINT32 hardware)
{
	const INT32 prefix = (hardware & ~HARDWARE_PREFIX_CARTRIDGE) >> 24;
	for (INT32 i = 1; i < SYSTEMS; i++)
		if (systems[i].hardware == prefix)
			return i;
	return 0;
}

const char *system_of(UINT32 hardware)
{
	const INT32 i = system_index(hardware);
	return i ? system_name(i) : tr("Arcade");
}

static UINT32 now_ms()
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (UINT32)((UINT64)now.tv_sec * 1000 + now.tv_nsec / 1000000);
}

static std::string lower(std::string text)
{
	for (size_t i = 0; i < text.size(); i++)
		text[i] = (char)tolower((UINT8)text[i]);
	return text;
}

static bool by_name(const Entry &a, const Entry &b)
{
	const int order = strcasecmp(a.name.c_str(), b.name.c_str());
	return order ? order < 0 : a.driver < b.driver;
}

// The games' order is by name, so a stable sort keeps that within each year.
struct ByYear {
	bool newest;
	bool operator()(UINT32 a, UINT32 b) const
	{
		const INT32 x = menu.games[a].year, y = menu.games[b].year;
		return newest ? x > y : x < y;
	}
};

// The pictures there are, by name, as opening one that isn't there leaves lines in the log. Under their lock, as the
// thread that reads them looks here.
static const char *const PICTURE_FOLDERS[] = { "titles", "previews" };
static std::set<std::string> picture_files[2];
static pthread_mutex_t picture_files_lock = PTHREAD_MUTEX_INITIALIZER;

static void list_pictures()
{
	for (UINT32 i = 0; i < 2; i++) {
		std::set<std::string> found;
		DIR *folder = opendir((std::string("game:\\") + PICTURE_FOLDERS[i] + "\\").c_str());
		if (folder) {
			while (const struct dirent *entry = readdir(folder)) {
				const std::string name = lower(entry->d_name);
				if (name.size() > 4 && name.compare(name.size() - 4, 4, ".png") == 0)
					found.insert(name.substr(0, name.size() - 4));
			}
			closedir(folder);
		}
		pthread_mutex_lock(&picture_files_lock);
		picture_files[i].swap(found);
		pthread_mutex_unlock(&picture_files_lock);
	}
}

static bool has_picture(UINT32 folder, const std::string &name)
{
	pthread_mutex_lock(&picture_files_lock);
	const bool found = picture_files[folder].count(lower(name)) != 0;
	pthread_mutex_unlock(&picture_files_lock);
	return found;
}

static void find_games()
{
	list_pictures();
	const UINT32 start = now_ms();
	const UINT32 zips = roms_scan();
	menu.games.clear();
	memset(per_system, 0, sizeof per_system);
	UINT32 skipped = 0;
	for (nBurnDrvActive = 0; nBurnDrvActive < nBurnDrvCount; nBurnDrvActive++) {
		if ((BurnDrvGetFlags() & BDF_BOARDROM) || !roms_has(BurnDrvGetTextA(DRV_NAME)))
			continue;
		// Those the core marks as not working, and neogeo: the MVS's system alone, which starts no game.
		if (!BurnDrvIsWorking() || strcmp(BurnDrvGetTextA(DRV_NAME), "neogeo") == 0) {
			skipped++;
			continue;
		}
		Entry entry;
		entry.driver = nBurnDrvActive;
		entry.name = text_of(DRV_FULLNAME);
		entry.search = lower(entry.name + '\n' + text_of(DRV_NAME) + '\n' + text_of(DRV_MANUFACTURER));
		// The keyboard has no "_", as ROM codes such as md_sonic do: a space finds it.
		std::string code = lower(text_of(DRV_NAME));
		if (code.find('_') != std::string::npos) {
			std::replace(code.begin(), code.end(), '_', ' ');
			entry.search += '\n' + code;
		}
		entry.year = atoi(text_of(DRV_DATE).c_str());
		entry.favorite = favorites.count(text_of(DRV_NAME)) != 0;
		if (entry.favorite)
			per_system[SYSTEM_FAVORITES]++;
		if (std::find(recent.begin(), recent.end(), text_of(DRV_NAME)) != recent.end())
			per_system[SYSTEM_RECENT]++;
		menu.games.push_back(entry);
		per_system[0]++;
		const INT32 system = system_index(BurnDrvGetHardwareCode());
		if (system)
			per_system[system]++;
	}
	nBurnDrvActive = 0;
	std::sort(menu.games.begin(), menu.games.end(), by_name);
	xsdk_log_write("menu: %u games in %u .zip files, %u left out as they don't work, found in %u ms",
		(unsigned)menu.games.size(), (unsigned)zips, (unsigned)skipped, (unsigned)(now_ms() - start));
}

// The request the menu waits for, or 0. Pictures of another game aren't shown.
static UINT32 pictures_awaited;

static void forget_pictures()
{
	menu.has_title = false;
	menu.has_snap = false;
	pictures_awaited = 0;
}

// Keeps a list's selection inside it, and the window of rows on the selection.
static void place(INT32 row, INT32 count, INT32 visible, INT32 *selected, INT32 *first)
{
	*selected = row >= count ? count - 1 : row;
	if (*selected < 0)
		*selected = 0;
	if (*first > *selected)
		*first = *selected;
	if (*first < *selected - visible + 1)
		*first = *selected - visible + 1;
}

static void select(INT32 row)
{
	place(row, (INT32)menu.shown.size(), LIST_ROWS, &menu.selected, &menu.first_row);
	forget_pictures();
}

static void select_result(INT32 row)
{
	place(row, (INT32)menu.results.size(), RESULT_ROWS, &menu.result, &menu.first_result);
}

// Goes through the filters again, staying on the same game if it's still there.
static void apply_filters()
{
	const INT32 before = menu.selected < (INT32)menu.shown.size()
		? (INT32)menu.games[menu.shown[menu.selected]].driver : -1;
	const INT32 *set = menu.choices.value;
	const INT32 hardware = systems[set[ROW_SYSTEM]].hardware;
	const INT32 genre = genres[set[ROW_GENRE]].flag;
	menu.shown.clear();
	for (UINT32 i = 0; i < menu.games.size(); i++) {
		nBurnDrvActive = menu.games[i].driver;
		if (hardware == FAVORITES) {
			if (!menu.games[i].favorite)
				continue;
		} else if (hardware == RECENT) {
			if (std::find(recent.begin(), recent.end(), text_of(DRV_NAME)) == recent.end())
				continue;
		} else if (hardware != ALL
				&& hardware != (INT32)((BurnDrvGetHardwareCode() & ~HARDWARE_PREFIX_CARTRIDGE) >> 24)) {
			continue;
		}
		if (genre && !(BurnDrvGetGenreFlags() & genre))
			continue;
		if (set[ROW_PLAYERS] && BurnDrvGetMaxPlayers() < set[ROW_PLAYERS] + 1)
			continue;
		if (set[ROW_CLONES] && (BurnDrvGetFlags() & BDF_CLONE))
			continue;
		menu.shown.push_back(i);
	}
	if (hardware == RECENT) {
		// By when they were played, whatever the sort order.
		std::vector<UINT32> found;
		found.swap(menu.shown);
		for (size_t n = 0; n < recent.size(); n++)
			for (size_t i = 0; i < found.size(); i++) {
				nBurnDrvActive = menu.games[found[i]].driver;
				if (recent[n] == BurnDrvGetTextA(DRV_NAME))
					menu.shown.push_back(found[i]);
			}
	} else if (set[ROW_SORT]) {
		ByYear order = { set[ROW_SORT] == 1 };
		std::stable_sort(menu.shown.begin(), menu.shown.end(), order);
	}
	INT32 row = 0;
	for (UINT32 i = 0; i < menu.shown.size(); i++)
		if ((INT32)menu.games[menu.shown[i]].driver == before)
			row = (INT32)i;
	menu.first_row = 0;
	select(row);
}

// Whether the filters keep any game out of the list.
static bool is_filtering()
{
	const INT32 *set = menu.choices.value;
	return set[ROW_SYSTEM] || set[ROW_GENRE] || set[ROW_PLAYERS] || set[ROW_CLONES];
}

// The search looks through the games the list shows, in its order.
static void find_results()
{
	const std::string query = lower(menu.query);
	menu.results.clear();
	for (UINT32 i = 0; i < menu.shown.size(); i++)
		if (menu.games[menu.shown[i]].search.find(query) != std::string::npos)
			menu.results.push_back(menu.shown[i]);
	// The game whose ROM code was typed whole comes first.
	for (UINT32 i = 1; i < menu.results.size(); i++) {
		nBurnDrvActive = menu.games[menu.results[i]].driver;
		std::string code = lower(text_of(DRV_NAME));
		std::replace(code.begin(), code.end(), '_', ' ');
		if (code == query) {
			std::rotate(menu.results.begin(), menu.results.begin() + i, menu.results.begin() + i + 1);
			break;
		}
	}
	menu.filtered_out = false;
	for (UINT32 i = 0; menu.results.empty() && is_filtering() && i < menu.games.size(); i++)
		if (menu.games[i].search.find(query) != std::string::npos)
			menu.filtered_out = true;
	menu.first_result = 0;
	select_result(0);
}

// Moves the list to the result picked, which is one of those it shows.
static void go_to_result()
{
	const UINT32 game = menu.results[menu.result];
	for (UINT32 i = 0; i < menu.shown.size(); i++)
		if (menu.shown[i] == game) {
			menu.first_row = 0;
			select((INT32)i);
			return;
		}
}

static void write_favorites()
{
	// Under another name first, so that switching the console off doesn't lose the list.
	FILE *file = fopen(FAVORITES_NEW_FILE, "w");
	bool written = file != NULL;
	if (file) {
		for (std::set<std::string>::const_iterator name = favorites.begin(); name != favorites.end(); ++name)
			written = fprintf(file, "%s\n", name->c_str()) > 0 && written;
		written = fclose(file) == 0 && written;
	}
	if (!written || rename(FAVORITES_NEW_FILE, FAVORITES_FILE) != 0)
		xsdk_log_write("menu: the favorites couldn't be saved");
}

// Lines that can't be a driver's name are left out, so a damaged file does no harm.
static void read_favorites()
{
	favorites.clear();
	FILE *file = fopen(FAVORITES_FILE, "r");
	if (!file)
		return;
	char line[64];
	while (fgets(line, sizeof line, file)) {
		const size_t length = strspn(line, "abcdefghijklmnopqrstuvwxyz0123456789_-");
		if (length && (line[length] == '\0' || line[length] == '\r' || line[length] == '\n'))
			favorites.insert(std::string(line, length));
	}
	fclose(file);
}

// Names one on each line, under another name first. Lines that can't be a driver's are left out when read.
static void write_recent()
{
	FILE *file = fopen(RECENT_NEW_FILE, "w");
	bool written = file != NULL;
	if (file) {
		for (size_t i = 0; i < recent.size(); i++)
			written = fprintf(file, "%s\n", recent[i].c_str()) > 0 && written;
		written = fclose(file) == 0 && written;
	}
	if (!written || rename(RECENT_NEW_FILE, RECENT_FILE) != 0)
		xsdk_log_write("menu: the recent games couldn't be saved");
}

static void read_recent()
{
	recent.clear();
	FILE *file = fopen(RECENT_FILE, "r");
	if (!file)
		return;
	char line[64];
	while (recent.size() < MOST_RECENT && fgets(line, sizeof line, file)) {
		const size_t length = strspn(line, "abcdefghijklmnopqrstuvwxyz0123456789_-");
		if (length && (line[length] == '\0' || line[length] == '\r' || line[length] == '\n'))
			recent.push_back(std::string(line, length));
	}
	fclose(file);
}

void menu_played()
{
	const std::string name = text_of(DRV_NAME);
	const UINT32 driver = nBurnDrvActive;
	const std::vector<std::string>::iterator at = std::find(recent.begin(), recent.end(), name);
	if (at != recent.end())
		recent.erase(at);
	recent.insert(recent.begin(), name);
	if (recent.size() > MOST_RECENT)
		recent.pop_back();
	write_recent();
	per_system[SYSTEM_RECENT] = 0;
	for (size_t i = 0; i < menu.games.size(); i++) {
		nBurnDrvActive = menu.games[i].driver;
		if (std::find(recent.begin(), recent.end(), BurnDrvGetTextA(DRV_NAME)) != recent.end())
			per_system[SYSTEM_RECENT]++;
	}
	if (menu.choices.value[ROW_SYSTEM] == SYSTEM_RECENT)
		apply_filters();
	nBurnDrvActive = driver;
}

// Without favorites or recent games, their tab isn't there to stay on.
static void leave_empty_favorites()
{
	const INT32 system = menu.choices.value[ROW_SYSTEM];
	if ((system == SYSTEM_FAVORITES || system == SYSTEM_RECENT) && !per_system[system]) {
		menu.choices.value[ROW_SYSTEM] = 0;
		apply_filters();
	}
}

static void toggle_favorite()
{
	Entry &game = menu.games[menu.shown[menu.selected]];
	nBurnDrvActive = game.driver;
	const std::string name = text_of(DRV_NAME);
	game.favorite = !game.favorite;
	if (game.favorite) {
		favorites.insert(name);
		per_system[SYSTEM_FAVORITES]++;
	} else {
		favorites.erase(name);
		per_system[SYSTEM_FAVORITES]--;
	}
	write_favorites();
	if (game.favorite || menu.choices.value[ROW_SYSTEM] != SYSTEM_FAVORITES)
		return;
	// It leaves the favorites' list, and the next one takes its place.
	const INT32 row = menu.selected;
	apply_filters();
	select(row);
	leave_empty_favorites();
}

// What the games shown are jumped by: their first letter, or "#" for any other character, and their year when they're
// sorted by it.
static std::string group_of(INT32 row)
{
	const Entry &game = menu.games[menu.shown[row]];
	if (menu.choices.value[ROW_SORT]) {
		char year[12] = "?";
		if (game.year)
			snprintf(year, sizeof year, "%d", (int)game.year);
		return year;
	}
	const char first = game.name.empty() ? '#' : (char)toupper((UINT8)game.name[0]);
	return std::string(1, first >= 'A' && first <= 'Z' ? first : '#');
}

// To the first game of the next group, or of the previous one, wrapping at the ends.
static void jump(INT32 by)
{
	const INT32 count = (INT32)menu.shown.size();
	if (!count)
		return;
	INT32 row = menu.selected;
	const std::string current = group_of(row);
	if (by > 0) {
		for (INT32 i = 0; i < count && group_of(row) == current; i++)
			row = (row + 1) % count;
	} else {
		while (row > 0 && group_of(row - 1) == current)
			row--;
		row = (row ? row : count) - 1;
		const std::string previous = group_of(row);
		while (row > 0 && group_of(row - 1) == previous)
			row--;
	}
	select(row);
	menu.jump = group_of(row);
	menu.jump_until = now_ms() + JUMP_SHOWN_MS;
}

// LB and RB go past the systems with no games.
static void step_system(INT32 by)
{
	INT32 system = menu.choices.value[ROW_SYSTEM];
	do
		system = (system + by + SYSTEMS) % SYSTEMS;
	while (system && !per_system[system]);
	menu.choices.value[ROW_SYSTEM] = system;
	apply_filters();
}

static void open_search()
{
	menu.view = VIEW_SEARCH;
	menu.in_results = false;
	menu.key = 10;	// Q
	find_results();
}

static void type(char letter)
{
	if (menu.query.size() < QUERY_LENGTH && !(letter == ' ' && menu.query.empty())) {
		menu.query += letter;
		find_results();
	}
}

static void erase()
{
	if (!menu.query.empty()) {
		menu.query.erase(menu.query.size() - 1);
		find_results();
	}
}

static void to_results()
{
	if (!menu.results.empty())
		menu.in_results = true;
}

static void open_filters();
static void step_system(INT32 by);

static void move_key(UINT32 button)
{
	const INT32 letters = KEY_COLUMNS * LETTER_ROWS;
	// Wide keys, by the columns each one spans.
	static const INT32 wide_at[KEY_COLUMNS] = { 0, 0, 0, 1, 1, 1, 2, 2, 2, 2 };
	static const INT32 column_of[WIDE_KEYS] = { 1, 4, 7 };
	if (menu.key >= letters) {
		const INT32 wide = menu.key - letters;
		if (button == MENU_LEFT && wide)
			menu.key--;
		else if (button == MENU_RIGHT) {
			if (wide < WIDE_KEYS - 1)
				menu.key++;
			else
				to_results();
		} else if (button == MENU_UP)
			menu.key = letters - KEY_COLUMNS + column_of[wide];
		else if (button == MENU_DOWN)
			menu.key = column_of[wide];
		return;
	}
	// Delete takes the last two columns' place.
	if (menu.key == DELETE_KEY && button == MENU_RIGHT) {
		to_results();
		return;
	}
	const INT32 column = menu.key % KEY_COLUMNS;
	const INT32 row = menu.key / KEY_COLUMNS;
	if (button == MENU_LEFT)
		menu.key = column ? menu.key - 1 : menu.key + KEY_COLUMNS - 1;
	else if (button == MENU_RIGHT) {
		if (column < KEY_COLUMNS - 1)
			menu.key++;
		else
			to_results();
	} else if (button == MENU_UP)
		menu.key = row ? menu.key - KEY_COLUMNS : letters + wide_at[column];
	else if (button == MENU_DOWN)
		menu.key = row < LETTER_ROWS - 1 ? menu.key + KEY_COLUMNS : letters + wide_at[column];
	if (menu.key == DELETE_KEY + 1)
		menu.key = DELETE_KEY;
}

static void press_key()
{
	const INT32 letters = KEY_COLUMNS * LETTER_ROWS;
	if (menu.key == DELETE_KEY)
		erase();
	else if (menu.key < letters)
		type(KEYS[menu.key]);
	else if (menu.key == letters)
		type(' ');
	else if (menu.key == letters + 1) {
		menu.query.clear();
		find_results();
	} else
		to_results();
}

// True once a game is picked to play.
static bool press_search(UINT32 button)
{
	if (button == MENU_PREVIOUS || button == MENU_NEXT) {
		step_system(button == MENU_NEXT ? 1 : -1);
		find_results();
	} else if (button == MENU_SCAN) {
		open_filters();
		return false;
	} else if (button == MENU_X) {
		erase();
	} else if (button == MENU_Y) {
		type(' ');
	} else if (menu.in_results) {
		const INT32 count = (INT32)menu.results.size();
		switch (button) {
			case MENU_UP: select_result(menu.result ? menu.result - 1 : count - 1); break;
			case MENU_DOWN: select_result(menu.result < count - 1 ? menu.result + 1 : 0); break;
			case MENU_PAGE_UP: select_result(menu.result - RESULT_ROWS); break;
			case MENU_PAGE_DOWN: select_result(menu.result + RESULT_ROWS); break;
			case MENU_LEFT: case MENU_BACK: case MENU_START: menu.in_results = false; break;
			case MENU_ACCEPT:
				go_to_result();
				menu.view = VIEW_LIST;
				return true;
		}
	} else {
		switch (button) {
			case MENU_UP: case MENU_DOWN: case MENU_LEFT: case MENU_RIGHT: move_key(button); break;
			case MENU_ACCEPT: press_key(); break;
			case MENU_START: to_results(); break;
			case MENU_BACK: menu.view = VIEW_LIST; break;
		}
	}
	// Deleting or typing can leave no results to be in.
	if (menu.results.empty())
		menu.in_results = false;
	return false;
}

static void show_row(INT32 row)
{
	menu.filter_row = (row + FILTER_ROWS) % FILTER_ROWS;
	menu.option = menu.choices.value[menu.filter_row];
}

static void open_filters()
{
	menu.filters_from = menu.view;
	menu.view = VIEW_FILTERS;
	menu.before = menu.choices;
	menu.in_options = false;
	show_row(ROW_SYSTEM);
}

// Back to the list or the search, whichever opened them.
static void close_filters()
{
	menu.view = menu.filters_from;
	if (menu.view == VIEW_SEARCH) {
		find_results();
		if (menu.results.empty())
			menu.in_results = false;
	}
}

static void press_filters(UINT32 button)
{
	const INT32 count = option_count(menu.filter_row);
	const INT32 columns = menu.filter_row == ROW_SYSTEM || menu.filter_row == ROW_GENRE ? OPTION_COLUMNS : 1;
	if (button == MENU_PREVIOUS || button == MENU_NEXT) {
		show_row(menu.filter_row + (button == MENU_NEXT ? 1 : -1));
	} else if (button == MENU_X) {
		memset(&menu.choices, 0, sizeof menu.choices);
		show_row(menu.filter_row);
		apply_filters();
	} else if (button == MENU_BACK) {
		if (menu.in_options) {
			menu.in_options = false;
		} else {
			menu.choices = menu.before;
			apply_filters();
			close_filters();
		}
	} else if (button == MENU_START) {
		close_filters();
	} else if (!menu.in_options) {
		switch (button) {
			case MENU_UP: show_row(menu.filter_row - 1); break;
			case MENU_DOWN: show_row(menu.filter_row + 1); break;
			case MENU_RIGHT: menu.in_options = true; break;
			case MENU_ACCEPT: close_filters(); break;
		}
	} else {
		switch (button) {
			case MENU_UP: if (menu.option >= columns) menu.option -= columns; break;
			case MENU_DOWN: if (menu.option + columns < count) menu.option += columns; break;
			case MENU_LEFT:
				if (menu.option % columns)
					menu.option--;
				else
					menu.in_options = false;
				break;
			case MENU_RIGHT: if (menu.option % columns < columns - 1 && menu.option < count - 1) menu.option++; break;
			case MENU_ACCEPT:
				menu.choices.value[menu.filter_row] = menu.option;
				apply_filters();
				menu.in_options = false;
				break;
		}
	}
}

// Without the file, or a line of it, a setting stays as it starts: sounds on, and the console's language, or English
// without a translation to it.
static void read_settings()
{
	menu.sounds = true;
	language_chosen = false;
	const INT32 console = lang_for_console(xsdk_system_language());
	lang_set(console < 0 ? 0 : console);
	FILE *file = fopen(SETTINGS_FILE, "r");
	if (!file)
		return;
	char line[32];
	char code[8];
	int value;
	while (fgets(line, sizeof line, file)) {
		if (sscanf(line, "sounds=%d", &value) == 1)
			menu.sounds = value != 0;
		if (sscanf(line, "language=%7s", code) == 1)
			if (lang_find(code) >= 0) {
				lang_set(lang_find(code));
				language_chosen = true;
			}
	}
	fclose(file);
}

static void write_settings()
{
	FILE *file = fopen(SETTINGS_FILE, "w");
	if (!file) {
		xsdk_log_write("menu: the settings couldn't be saved");
		return;
	}
	fprintf(file, "sounds=%d\n", menu.sounds ? 1 : 0);
	// Only once picked, so that until then it follows the console's.
	if (language_chosen)
		fprintf(file, "language=%s\n", lang_code(lang_get()));
	fclose(file);
}

static void press_settings(UINT32 button)
{
	if (button == MENU_UP || button == MENU_DOWN) {
		menu.setting = (menu.setting + (button == MENU_DOWN ? 1 : SETTING_ROWS - 1)) % SETTING_ROWS;
	} else if (button == MENU_ACCEPT || button == MENU_LEFT || button == MENU_RIGHT) {
		if (menu.setting == SETTING_SOUNDS) {
			menu.sounds = !menu.sounds;
			menu_sound_enable(menu.sounds);
		} else {
			const INT32 step = button == MENU_LEFT ? lang_count() - 1 : 1;
			lang_set((lang_get() + step) % lang_count());
			language_chosen = true;
		}
		write_settings();
	} else if (button == MENU_BACK || button == MENU_START) {
		menu.view = VIEW_LIST;
	}
}

// True once a game is picked to play.
static bool press(UINT32 button)
{
	if (menu.view == VIEW_SEARCH)
		return press_search(button);
	if (menu.view == VIEW_FILTERS) {
		press_filters(button);
		return false;
	}
	if (menu.view == VIEW_SETTINGS) {
		press_settings(button);
		return false;
	}
	const INT32 count = (INT32)menu.shown.size();
	switch (button) {
		case MENU_UP: select(menu.selected ? menu.selected - 1 : count - 1); break;
		case MENU_DOWN: select(menu.selected < count - 1 ? menu.selected + 1 : 0); break;
		case MENU_PAGE_UP: select(menu.selected - LIST_ROWS); break;
		case MENU_PAGE_DOWN: select(menu.selected + LIST_ROWS); break;
		case MENU_PREVIOUS: step_system(-1); break;
		case MENU_NEXT: step_system(1); break;
		case MENU_RANDOM:
			if (count > 1) {
				// Any but the one chosen.
				const INT32 by = 1 + (INT32)(now_ms() % (UINT32)(count - 1));
				select((menu.selected + by) % count);
			}
			break;
		case MENU_LEFT: jump(-1); break;
		case MENU_RIGHT: jump(1); break;
		case MENU_SCAN:
			find_games();
			menu.shown.clear();
			apply_filters();
			leave_empty_favorites();
			break;
		case MENU_BACK:
			if (count)
				toggle_favorite();
			break;
		case MENU_X: open_filters(); break;
		case MENU_Y: open_search(); break;
		case MENU_START: menu.view = VIEW_SETTINGS; menu.setting = SETTING_SOUNDS; break;
		case MENU_ACCEPT: return count > 0;
	}
	return false;
}

// Pictures are read and unpacked on a thread of their own, so that the list doesn't stop for them.
struct PictureRequest {
	UINT32 number;	// 0 for none
	std::string names[2];	// the game's, and its parent's
	INT32 width;
};

static pthread_t picture_thread;
static bool has_picture_thread;
static pthread_mutex_t picture_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t picture_changed = PTHREAD_COND_INITIALIZER;
// These, under picture_lock. Only the last game asked for is read.
static PictureRequest picture_wanted;
static UINT32 pictures_read;	// the number of the request whose pictures are below
static UINT16 read_title[PICTURE_WIDTH * PICTURE_HEIGHT];
static UINT16 read_snap[PICTURE_WIDTH * PICTURE_HEIGHT];
static bool read_has_title;
static bool read_has_snap;
static bool pictures_quit;

// Its own, or else its parent's.
static bool read_picture(const PictureRequest &request, UINT32 folder, UINT16 *pixels)
{
	for (UINT32 n = 0; n < 2; n++)
		if (!request.names[n].empty() && has_picture(folder, request.names[n]) && png_read((std::string("game:\\")
				+ PICTURE_FOLDERS[folder] + "\\" + request.names[n] + ".png").c_str(), pixels, request.width, PICTURE_HEIGHT))
			return true;
	return false;
}

static void *load_pictures(void *)
{
	// The main thread's hardware thread is 0; 2 is on another core.
	xsdk_thread_move(PICTURE_HARDWARE_THREAD);
	static UINT16 title[PICTURE_WIDTH * PICTURE_HEIGHT];
	static UINT16 snap[PICTURE_WIDTH * PICTURE_HEIGHT];
	UINT32 done = 0;
	pthread_mutex_lock(&picture_lock);
	while (!pictures_quit) {
		if (picture_wanted.number == done) {
			pthread_cond_wait(&picture_changed, &picture_lock);
			continue;
		}
		const PictureRequest request = picture_wanted;
		pthread_mutex_unlock(&picture_lock);
		const bool has_title = read_picture(request, 0, title);
		const bool has_snap = read_picture(request, 1, snap);
		pthread_mutex_lock(&picture_lock);
		done = request.number;
		// The player may have moved on meanwhile.
		if (done == picture_wanted.number) {
			memcpy(read_title, title, sizeof title);
			memcpy(read_snap, snap, sizeof snap);
			read_has_title = has_title;
			read_has_snap = has_snap;
			pictures_read = done;
			pthread_cond_broadcast(&picture_changed);
		}
	}
	pthread_mutex_unlock(&picture_lock);
	return NULL;
}

// Shows the pictures asked for, if they've been read. With wait, once they have.
static bool take_pictures(bool wait)
{
	if (!pictures_awaited)
		return false;
	pthread_mutex_lock(&picture_lock);
	while (wait && pictures_read != pictures_awaited)
		pthread_cond_wait(&picture_changed, &picture_lock);
	const bool ready = pictures_read == pictures_awaited;
	if (ready) {
		memcpy(menu.title, read_title, sizeof menu.title);
		memcpy(menu.snap, read_snap, sizeof menu.snap);
		menu.has_title = read_has_title;
		menu.has_snap = read_has_snap;
		pictures_awaited = 0;
	}
	pthread_mutex_unlock(&picture_lock);
	return ready;
}

static void request_pictures()
{
	if (menu.shown.empty() || !has_picture_thread)
		return;
	nBurnDrvActive = menu.games[menu.shown[menu.selected]].driver;
	menu.picture_width = BurnDrvGetFlags() & BDF_ORIENTATION_VERTICAL ? TALL_PICTURE_WIDTH : PICTURE_WIDTH;
	pthread_mutex_lock(&picture_lock);
	picture_wanted.number++;
	picture_wanted.names[0] = text_of(DRV_NAME);
	picture_wanted.names[1] = text_of(DRV_PARENT);
	picture_wanted.width = menu.picture_width;
	pictures_awaited = picture_wanted.number;
	pthread_cond_broadcast(&picture_changed);
	pthread_mutex_unlock(&picture_lock);
}

void menu_close()
{
	if (!has_picture_thread)
		return;
	pthread_mutex_lock(&picture_lock);
	pictures_quit = true;
	pthread_cond_broadcast(&picture_changed);
	pthread_mutex_unlock(&picture_lock);
	pthread_join(picture_thread, NULL);
	has_picture_thread = false;
}

void menu_open()
{
	// Without it, the list shows no pictures.
	has_picture_thread = pthread_create(&picture_thread, NULL, load_pictures, NULL) == 0;
	skin_open();
	lang_load();
	read_settings();
	menu_sound_enable(menu.sounds);
	read_favorites();
	read_recent();
	find_games();
	apply_filters();
}

// The sound of a button that didn't pick a game.
static MenuSound sound_of(UINT32 button, View from)
{
	if (button == MENU_PREVIOUS || button == MENU_NEXT)
		return MENU_SOUND_SYSTEM;
	if (menu.view != from)
		return button == MENU_BACK ? MENU_SOUND_BACK : MENU_SOUND_SELECT;
	// Typing.
	if (from == VIEW_SEARCH && button != MENU_BACK)
		return MENU_SOUND_MOVE;
	if (button == MENU_BACK)
		// In the list it marks a favorite.
		return from == VIEW_LIST ? MENU_SOUND_SELECT : MENU_SOUND_BACK;
	return button == MENU_ACCEPT || button == MENU_X ? MENU_SOUND_SELECT : MENU_SOUND_MOVE;
}

bool menu_choose()
{
	static const UINT32 repeating = MENU_UP | MENU_DOWN | MENU_LEFT | MENU_RIGHT | MENU_PAGE_UP | MENU_PAGE_DOWN;
	// What's held from before, such as the sticks that ended a game, has to be let go first.
	UINT32 before = ~0u;
	UINT32 repeat_at = 0;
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
			repeat_at = now + (menu.view == VIEW_LIST && (pressed & (MENU_LEFT | MENU_RIGHT))
				? JUMP_REPEAT_MS : REPEAT_MS);
		}
		if (!(held & repeating))
			repeat_at = 0;
		before = held;

		if (pressed & MENU_LEAVE)
			return false;
		for (UINT32 button = 1; button < MENU_LEAVE; button <<= 1) {
			if (!(pressed & button))
				continue;
			const View from = menu.view;
			if (button != MENU_LEFT && button != MENU_RIGHT)
				menu.jump.clear();
			if (!press(button)) {
				menu_sound_play(sound_of(button, from));
				continue;
			}
			menu_sound_play(MENU_SOUND_SELECT);
			nBurnDrvActive = menu.games[menu.shown[menu.selected]].driver;
			if (screens)
				xsdk_log_write("menu: %u screens, %u ms each, the slowest %u ms", (unsigned)screens,
					(unsigned)(drawing_ms / screens), (unsigned)slowest_ms);
			return true;
		}
		if (pressed) {
			changed = true;
			pictures_due = true;
		}
		// Right away: they're read on another core, and only those of the last game asked for.
		if (pictures_due && menu.view == VIEW_LIST) {
			request_pictures();
			pictures_due = false;
		}
		if (take_pictures(false))
			changed = true;
		if (!menu.jump.empty() && (INT32)(now - menu.jump_until) >= 0) {
			menu.jump.clear();
			changed = true;
		}
		if (changed) {
			const UINT32 start = now_ms();
			draw_menu(screen);
			const UINT32 took = now_ms() - start;
			screens++;
			drawing_ms += took;
			if (took > slowest_ms)
				slowest_ms = took;
			changed = false;
		}
		// Even when nothing changed: a console left holding an image without new swaps can hang (xSDK's
		// docs/HARDWARE.md). It waits for the display, which also paces this loop.
		if (!video_show(screen))
			return false;
	}
}

void menu_show_loading()
{
	const UINT32 driver = nBurnDrvActive;
	// The game may have been picked before its pictures were read.
	request_pictures();
	take_pictures(true);
	nBurnDrvActive = driver;
	// Kept, as the core's texts aren't ours to ask for while it starts the game.
	loading.name = text_of(DRV_FULLNAME);
	loading.system = system_of(BurnDrvGetHardwareCode());
	loading.details = text_of(DRV_NAME) + ".zip  |  " + text_of(DRV_MANUFACTURER) + "  |  " + text_of(DRV_DATE)
		+ "  |  " + tr(BurnDrvGetFlags() & BDF_CLONE ? "Clone" : "Parent");
	loading_read = 0;
	loading_drawn_ms = now_ms();
	draw_loading(screen, loading, 0, 0);
	video_show(screen);
}

void menu_loading_progress(UINT32 read, UINT32 total)
{
	// A game that starts twice reads them twice: the bar only goes forwards.
	if (read <= loading_read)
		return;
	loading_read = read;
	const UINT32 now = now_ms();
	if (read < total && now - loading_drawn_ms < LOADING_DRAW_MS)
		return;
	loading_drawn_ms = now;
	draw_loading(screen, loading, read, total);
	video_show(screen);
}

// The game's image as video.c shows it, as large as fits in the cabinet's shape, and darkened.
static void draw_darkened(const UINT16 *pixels, const VideoImage *image)
{
	INT32 width = SKIN_WIDTH, height = SKIN_HEIGHT;
	if (image->aspect_x * SKIN_HEIGHT < image->aspect_y * SKIN_WIDTH)
		width = SKIN_HEIGHT * image->aspect_x / image->aspect_y;
	else
		height = SKIN_WIDTH * image->aspect_y / image->aspect_x;
	const INT32 left = (SKIN_WIDTH - width) / 2, top = (SKIN_HEIGHT - height) / 2;
	memset(screen, 0, sizeof screen);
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
			screen[(top + y) * SKIN_WIDTH + left + x] = (color >> 2) & 0x39E7;
		}
}

static void read_slots(Pause &pause)
{
	for (INT32 slot = 0; slot < STATE_SLOTS; slot++)
		pause.slots[slot] = state_slot(slot, &pause.saved[slot]);
}

static void save_to_slot(Pause &pause)
{
	pause.message = state_save(pause.slot) ? "Saved." : "The state couldn't be saved.";
	pause.view = PAUSE_SAVE;
	read_slots(pause);
}

// One press on the pause screen. False once it's left: with `resume`, to go on with the game.
static bool press_pause(Pause &pause, UINT32 button, bool &resume)
{
	resume = true;
	const bool accept = (button & MENU_ACCEPT) != 0;
	const INT32 by = button & MENU_UP ? -1 : button & MENU_DOWN ? 1 : 0;
	if (button & MENU_BACK) {
		menu_sound_play(MENU_SOUND_BACK);
		pause.message = "";
		if (pause.view == PAUSE_CHOICES)
			return false;
		pause.view = pause.view == PAUSE_REPLACE ? PAUSE_SAVE : PAUSE_CHOICES;
		return true;
	}
	if (by && pause.view != PAUSE_REPLACE) {
		INT32 &chosen = pause.view == PAUSE_CHOICES ? pause.choice : pause.slot;
		const INT32 count = pause.view == PAUSE_CHOICES ? (INT32)pause.choices.size() : (INT32)STATE_SLOTS;
		chosen = (chosen + count + by) % count;
		pause.message = "";
		menu_sound_play(MENU_SOUND_MOVE);
	}
	if (!accept)
		return true;
	menu_sound_play(MENU_SOUND_SELECT);
	pause.message = "";
	switch (pause.view) {
		case PAUSE_CHOICES: {
			const PauseChoice choice = pause.choices[pause.choice];
			if (choice == CHOICE_RESUME || choice == CHOICE_QUIT) {
				resume = choice == CHOICE_RESUME;
				return false;
			}
			pause.view = choice == CHOICE_SAVE ? PAUSE_SAVE : PAUSE_LOAD;
			read_slots(pause);
			break;
		}
		case PAUSE_SAVE:
			if (pause.slots[pause.slot] == SLOT_FOREIGN)
				pause.message = "Another program saved this one.";
			else if (pause.slots[pause.slot] == SLOT_USED)
				pause.view = PAUSE_REPLACE;
			else
				save_to_slot(pause);
			break;
		case PAUSE_REPLACE:
			save_to_slot(pause);
			break;
		case PAUSE_LOAD:
			if (pause.slots[pause.slot] == SLOT_EMPTY)
				break;
			if (state_load(pause.slot))
				return false;
			pause.message = "The state couldn't be loaded.";
			break;
	}
	return true;
}

bool menu_pause(const UINT16 *pixels, const VideoImage *image)
{
	static UINT16 darkened[SKIN_WIDTH * SKIN_HEIGHT];
	draw_darkened(pixels, image);
	memcpy(darkened, screen, sizeof darkened);
	Pause pause = Pause();
	pause.message = "";
	pause.choices.push_back(CHOICE_RESUME);
	if (state_offered()) {
		pause.choices.push_back(CHOICE_SAVE);
		pause.choices.push_back(CHOICE_LOAD);
	}
	pause.choices.push_back(CHOICE_QUIT);
	UINT32 before = ~0u;
	bool changed = true;
	for (;;) {
		const UINT32 held = input_menu();
		const UINT32 pressed = held & ~before;
		before = held;
		if (pressed & (MENU_UP | MENU_DOWN | MENU_ACCEPT | MENU_BACK)) {
			bool resume;
			if (!press_pause(pause, pressed, resume))
				return resume;
			changed = true;
		}
		if (changed) {
			memcpy(screen, darkened, sizeof screen);
			draw_pause(screen, pause);
			changed = false;
		}
		// As in menu_choose. Without a display, there's no game to go on with.
		if (!video_show(screen))
			return false;
	}
}

bool menu_ask_continue()
{
	static const char *const answers[2] = { "Continue", "Start over" };
	INT32 choice = 0;
	UINT32 before = ~0u;
	bool changed = true;
	for (;;) {
		const UINT32 held = input_menu();
		const UINT32 pressed = held & ~before;
		before = held;
		if (pressed & MENU_ACCEPT) {
			menu_sound_play(MENU_SOUND_SELECT);
			return choice == 0;
		}
		if (pressed & (MENU_UP | MENU_DOWN)) {
			choice = !choice;
			changed = true;
			menu_sound_play(MENU_SOUND_MOVE);
		}
		// Over the loading screen, which is still in `screen`.
		if (changed) {
			draw_question(screen, "Continue where you left off?", answers, choice);
			changed = false;
		}
		// As in menu_choose.
		if (!video_show(screen))
			return false;
	}
}

bool menu_show_problem(const char *problem)
{
	draw_problem(screen, loading, problem);
	UINT32 before = ~0u;
	for (;;) {
		const UINT32 held = input_menu();
		const UINT32 pressed = held & ~before;
		if (pressed & (MENU_ACCEPT | MENU_BACK)) {
			menu_sound_play(pressed & MENU_ACCEPT ? MENU_SOUND_SELECT : MENU_SOUND_BACK);
			return (pressed & MENU_ACCEPT) != 0;
		}
		before = held;
		// As in menu_choose.
		if (!video_show(screen))
			return false;
	}
}
