#ifndef FBA_MENU_STATE_H
#define FBA_MENU_STATE_H

// What menu.cpp keeps and screens.cpp draws.
#include "states.h"
#include <string>
#include <vector>

enum {
	LIST_ROWS = 9,
	RESULT_ROWS = 8,
	KEY_COLUMNS = 10,
	LETTER_ROWS = 4,
	// The last row of the keyboard: space, clear and done.
	WIDE_KEYS = 3,
	// After the letters, as wide as two of them.
	DELETE_KEY = 38,
	QUERY_LENGTH = 24,
	PICTURE_WIDTH = 256,
	PICTURE_HEIGHT = 192,
	// Of a game whose screen stands on its side.
	TALL_PICTURE_WIDTH = 144,
};

enum View {
	VIEW_LIST,
	VIEW_SEARCH,
	VIEW_FILTERS,
	VIEW_SETTINGS,
};

enum SettingRow {
	SETTING_SOUNDS,
	SETTING_LANGUAGE,
	SETTING_CHECK_AT_START,
	SETTING_CHECK_NOW,
	SETTING_ROWS,
};

enum FilterRow {
	ROW_SYSTEM,
	ROW_GENRE,
	ROW_PLAYERS,
	ROW_CLONES,
	ROW_SORT,
	FILTER_ROWS,
};

struct System {
	const char *name;
	INT32 hardware;	// the driver's hardware code's top byte, or ALL
};

struct Genre {
	INT32 flag;	// 0 for all
	const char *name;
};

struct Entry {
	UINT32 driver;
	std::string name;
	std::string search;	// its name, its .zip file's and its maker's, in lower case
	INT32 year;
	bool favorite;
};

// What the filters are set to: an index of each row's choices.
struct Choices {
	INT32 value[FILTER_ROWS];
};

struct Menu {
	View view;
	std::vector<Entry> games;	// those there are .zip files for
	std::vector<UINT32> shown;	// those the filters let through, in the order chosen
	INT32 selected;
	INT32 first_row;
	Choices choices;

	std::string query;
	std::vector<UINT32> results;
	INT32 result;
	INT32 first_result;
	bool in_results;
	INT32 key;	// the keyboard's: letters first, then the wide keys

	Choices before;	// as they were when the filters were opened
	View filters_from;	// the list or the search
	// The filters alone leave no results for what's typed.
	bool filtered_out;
	// The letter or year jumped to, shown over the list until jump_until, in milliseconds. "" for none.
	std::string jump;
	UINT32 jump_until;
	INT32 filter_row;
	INT32 option;	// of filter_row's
	bool in_options;

	bool sounds;
	// How games' images are shown.
	INT32 filter;	// a VideoFilter
	INT32 scanlines;	// a percentage, in steps of 25
	INT32 picture_size;	// a VideoSize	// the menu's
	// Whether to look for a newer release as the program starts.
	bool check_updates;
	INT32 setting;	// the row chosen

	UINT16 title[PICTURE_WIDTH * PICTURE_HEIGHT];
	UINT16 snap[PICTURE_WIDTH * PICTURE_HEIGHT];
	INT32 picture_width;
	bool has_title;
	bool has_snap;
};

extern Menu menu;
void menu_save_settings();

extern const System systems[];
extern const INT32 SYSTEMS;
// The system after "All" that isn't one: the games marked as favorites.
enum {
	SYSTEM_FAVORITES = 1,
	SYSTEM_RECENT = 2,
};
extern const char KEYS[];

// A filter row's choices.
const char *row_name(INT32 row);
const char *system_name(INT32 system);
INT32 option_count(INT32 row);
const char *option_name(INT32 row, INT32 option);
// How many games there are of each system.
INT32 system_games(INT32 system);

std::string text_of(UINT32 which);
std::string genre_names(INT32 flags);
std::string family_names(INT32 flags);
const char *system_of(UINT32 hardware);

void draw_menu(UINT16 *screen);
enum {
	// As many as the pause screens show at once.
	PAUSE_ROWS = 9,
};

// A line of a pause screen: a label, and what it's set to, which left and right change if `changes`.
struct Row {
	std::string label;
	std::string value;
	bool changes;
};

// A pause screen, over what's on screen. `does` is what A does on it.
void draw_rows(UINT16 *screen, const char *title, const std::vector<Row> &rows, INT32 chosen, INT32 first,
	const std::string &message, const char *does);
// A question with two answers, over what's on screen.
void draw_question(UINT16 *screen, const char *question, const char *const answers[2], INT32 choice);

struct Loading {
	std::string name;
	std::string details;
	std::string system;
};
void draw_loading(UINT16 *screen, const Loading &game, UINT32 read, UINT32 total);
void draw_problem(UINT16 *screen, const Loading &game, const char *problem);

#endif
