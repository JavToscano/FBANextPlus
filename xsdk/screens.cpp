// The menu's screens, on a grid of 1280 x 720 that keeps to a television's safe area.
#include "burnint.h"
#include "lang.h"
#include "menu_state.h"
#include "roms.h"
#include "skin.h"

// From the logo: its night blue backdrop, the ring's blue and green, the flame and the silver letters.
enum {
	BACKGROUND = 0x0F1A20,
	BAND = 0x1A2A33,
	PANEL = 0x16252D,
	PANEL_HEAD = 0x243842,
	ROW = 0x20333D,
	SCREEN_BLACK = 0x060B0E,
	EDGE = 0x4E6B77,
	LINE = 0x2E4651,
	WHITE = 0xF2F6F7,
	GREY = 0xA6BBC3,
	CYAN = 0x35D6EE,
	GREEN = 0x7EE04A,
	ORANGE = 0xFF8A1E,
	ORANGE_DARK = 0x4D2C12,
	YELLOW = 0xFFC233,
	GREEN_DARK = 0x1D4526,
	RED = 0xFF4766,
	RED_DARK = 0x3A141C,
	BLUE = 0x4C8DFF,
	LEFT = 64,
	RIGHT = 1216,
	FOOTER = 682,
	SYSTEM_TABS = 7,
};

// A or B, X or Y in a ring of its colour; the other buttons' names in a pill.
struct Hint {
	const char *button;
	const char *does;
};

static std::string number(INT32 value)
{
	char text[16];
	snprintf(text, sizeof text, "%d", (int)value);
	if (value >= 1000)
		return std::string(text, strlen(text) - 3) + "," + (text + strlen(text) - 3);
	return text;
}

static std::string upper(std::string text)
{
	for (size_t i = 0; i < text.size(); i++)
		// Latin-1's small letters are two bytes in UTF-8, the second 32 above its capital's. Not the division sign.
		if ((UINT8)text[i] == 0xC3 && i + 1 < text.size()) {
			const UINT8 second = (UINT8)text[++i];
			if (second >= 0xA0 && second <= 0xBE && second != 0xB7)
				text[i] = (char)(second - 0x20);
		} else {
			text[i] = (char)toupper((UINT8)text[i]);
		}
	return text;
}

static void background(UINT16 *screen)
{
	skin_fill(screen, 0, 0, SKIN_WIDTH, SKIN_HEIGHT, BACKGROUND);
	skin_fill(screen, 0, 0, SKIN_WIDTH, 104, BAND);
	skin_fill(screen, 0, 104, SKIN_WIDTH, 2, LINE);
	for (INT32 y = 0; y < 112; y++) {
		const INT32 end = 428 - y * 2 / 5;
		skin_fill(screen, 0, y, end, 1, PANEL_HEAD);
		skin_fill(screen, end, y, 4, 1, EDGE);
	}
	skin_fill(screen, 0, 112, 383, 3, CYAN, 190);
	skin_image(screen, IMAGE_EMBLEM, LEFT - 12, 14);
	const INT32 wordmark = LEFT - 12 + skin_image_width(IMAGE_EMBLEM) + 10;
	skin_image(screen, IMAGE_WORDMARK, wordmark, 26);
	// In the gap after the wordmark's second, shorter line.
	skin_text(screen, FONT_SMALL, wordmark + 180, 72, 80, ALIGN_LEFT, GREY, "v" FBANEXTPLUS_VERSION);
}

static INT32 button_width(const char *button)
{
	return button[1] ? skin_measure(FONT_SMALL, button) + 20 : 28;
}

static void draw_button(UINT16 *screen, INT32 x, INT32 middle, const char *button)
{
	const INT32 width = button_width(button);
	UINT32 color = GREY;
	if (!button[1] && button[0] >= 'A' && button[0] <= 'Z')
		color = button[0] == 'A' ? GREEN : button[0] == 'B' ? RED : button[0] == 'X' ? BLUE : YELLOW;
	skin_box(screen, x, middle - 14, width, 28, 14, BACKGROUND, color, 2);
	skin_text(screen, FONT_SMALL, x, middle, width, ALIGN_CENTRE, color, button);
}

// Two buttons that do the same thing come as "LB RB".
static void footer(UINT16 *screen, const Hint *hints, INT32 count)
{
	skin_fill(screen, 0, 648, SKIN_WIDTH, SKIN_HEIGHT - 648, BAND);
	skin_fill(screen, 0, 648, SKIN_WIDTH, 2, LINE);
	INT32 total = 0;
	for (INT32 i = 0; i < count; i++) {
		char buttons[32];
		snprintf(buttons, sizeof buttons, "%s", hints[i].button);
		for (char *button = strtok(buttons, " "); button; button = strtok(NULL, " "))
			total += button_width(button) + 6;
		total += 4 + skin_measure(FONT_TEXT, tr(hints[i].does));
	}
	// Closer together when they're many, or long in some language.
	INT32 gap = 28;
	while (gap > 10 && total + gap * (count - 1) > RIGHT - LEFT)
		gap -= 2;
	total += gap * (count - 1);
	INT32 x = (SKIN_WIDTH - total) / 2;
	for (INT32 i = 0; i < count; i++) {
		char buttons[32];
		snprintf(buttons, sizeof buttons, "%s", hints[i].button);
		for (char *button = strtok(buttons, " "); button; button = strtok(NULL, " ")) {
			draw_button(screen, x, FOOTER, button);
			x += button_width(button) + 6;
		}
		x += 4;
		x += skin_text(screen, FONT_TEXT, x, FOOTER, 260, ALIGN_LEFT, WHITE, tr(hints[i].does)) + gap;
	}
}

static void panel(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 head)
{
	skin_chamfer(screen, x, y, width, height, 16, BAND, EDGE, 3);
	skin_chamfer(screen, x + 7, y + 7, width - 14, height - 14, 11, PANEL, LINE, 2);
	if (head) {
		skin_fill(screen, x + 10, y + 12, width - 20, head - 12, PANEL_HEAD);
		skin_fill(screen, x + 20, y + 9, width - 40, 3, PANEL_HEAD);
		skin_fill(screen, x + 9, y + head, width - 18, 2, EDGE);
	}
}

// The corners around what's chosen.
static void brackets(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, UINT32 color)
{
	const INT32 arm = 16, thick = 3;
	for (INT32 side = 0; side < 2; side++) {
		const INT32 across = side ? x + width - thick : x;
		skin_fill(screen, across, y, thick, arm, color);
		skin_fill(screen, across, y + height - arm, thick, arm, color);
		skin_fill(screen, side ? x + width - arm : x, y, arm, thick, color);
		skin_fill(screen, side ? x + width - arm : x, y + height - thick, arm, thick, color);
	}
}

// A row of a list, lit when it's the one chosen.
static void row_box(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, bool chosen, bool focused)
{
	if (chosen && focused) {
		skin_ring(screen, x - 3, y - 3, width + 6, height + 6, 9, ORANGE, 3, 80);
		skin_box(screen, x, y, width, height, 6, ORANGE_DARK, ORANGE, 3);
		brackets(screen, x - 6, y - 4, width + 12, height + 8, YELLOW);
	} else {
		skin_box(screen, x, y, width, height, 6, ROW, chosen ? ORANGE : EDGE, 2);
	}
}

// A small label in a box, ending at right. Returns its left side.
static INT32 badge(UINT16 *screen, INT32 right, INT32 middle, const char *text, UINT32 color, UINT32 fill)
{
	const INT32 width = skin_measure(FONT_SMALL, text) + 18;
	skin_box(screen, right - width, middle - 12, width, 24, 5, fill, color, 1);
	skin_text(screen, FONT_SMALL, right - width, middle, width, ALIGN_CENTRE, color, text);
	return right - width;
}

static void scroll_bar(UINT16 *screen, INT32 x, INT32 y, INT32 height, INT32 first, INT32 visible, INT32 count)
{
	if (count <= visible)
		return;
	INT32 size = height * visible / count;
	if (size < 24)
		size = 24;
	skin_fill(screen, x, y, 4, height, LINE);
	skin_fill(screen, x, y + (height - size) * first / (count - visible), 4, size, GREY);
}

// The systems that have games, a few around the one chosen.
static void system_tabs(UINT16 *screen)
{
	INT32 with_games[64];
	INT32 count = 0;
	INT32 current = 0;
	for (INT32 i = 0; i < SYSTEMS && count < 64; i++) {
		if (i && !system_games(i) && i != menu.choices.value[ROW_SYSTEM])
			continue;
		if (i == menu.choices.value[ROW_SYSTEM])
			current = count;
		with_games[count++] = i;
	}
	INT32 first = current - SYSTEM_TABS / 2;
	if (first > count - SYSTEM_TABS)
		first = count - SYSTEM_TABS;
	if (first < 0)
		first = 0;
	const INT32 tabs = count - first < SYSTEM_TABS ? count - first : SYSTEM_TABS;

	INT32 x = RIGHT - button_width("RB");
	draw_button(screen, x, 50, "RB");
	for (INT32 i = first + tabs - 1; i >= first; i--) {
		const std::string name = upper(system_name(with_games[i]));
		const INT32 width = skin_measure(FONT_TEXT, name.c_str()) + 28;
		const bool chosen = i == current;
		x -= width + 10;
		if (chosen)
			skin_ring(screen, x - 3, 28, width + 6, 44, 10, CYAN, 2, 100);
		skin_box(screen, x, 31, width, 38, 7, ROW, chosen ? CYAN : EDGE, 2);
		skin_text(screen, FONT_TEXT, x, 50, width, ALIGN_CENTRE, chosen ? CYAN : WHITE, name.c_str());
	}
	draw_button(screen, x - 10 - button_width("LB"), 50, "LB");
}

static void picture(UINT16 *screen, INT32 x, const char *label, bool has, const UINT16 *pixels)
{
	const INT32 width = PICTURE_WIDTH + 12;
	for (INT32 y = 0; y < 22; y++)
		skin_fill(screen, x + 52 + y / 2, 432 + y, width - 104 - y, 1, PANEL_HEAD);
	skin_chamfer(screen, x - 3, 217, width + 6, PICTURE_HEIGHT + 18, 14, PANEL_HEAD, EDGE, 3);
	skin_box(screen, x, 220, width, PICTURE_HEIGHT + 12, 14, SCREEN_BLACK, LINE, 3);
	if (has) {
		skin_picture(screen, x + 6 + (PICTURE_WIDTH - menu.picture_width) / 2, 226, pixels, menu.picture_width,
			PICTURE_HEIGHT);
		// The lines of a tube.
		for (INT32 y = 226; y < 226 + PICTURE_HEIGHT; y += 3)
			skin_fill(screen, x + 6, y, PICTURE_WIDTH, 1, 0x000000, 50);
	} else {
		skin_text(screen, FONT_ROW, x, 322, PICTURE_WIDTH + 12, ALIGN_CENTRE, GREY, tr("No picture"));
	}
	skin_text(screen, FONT_SMALL, x, 443, width, ALIGN_CENTRE, GREY, tr(label));
}

static void fact(UINT16 *screen, INT32 x, INT32 y, INT32 width, const char *label, const std::string &text)
{
	const std::string value = upper(text);
	const INT32 used = skin_text(screen, FONT_SMALL, x, y, width, ALIGN_LEFT, GREY, tr(label));
	skin_text(screen, FONT_SMALL, x + used + 6, y, width - used - 6, ALIGN_LEFT, WHITE,
		value.empty() ? "-" : value.c_str());
}

static void draw_game(UINT16 *screen)
{
	const INT32 x = 650;
	panel(screen, x, 140, RIGHT - x, 492, 78);
	if (menu.shown.empty())
		return;
	nBurnDrvActive = menu.games[menu.shown[menu.selected]].driver;

	const std::string name = text_of(DRV_NAME);
	const std::string parent = text_of(DRV_PARENT);
	const bool clone = (BurnDrvGetFlags() & BDF_CLONE) != 0;
	const INT32 system = badge(screen, RIGHT - 16, 164, upper(system_of(BurnDrvGetHardwareCode())).c_str(), CYAN, PANEL);
	const INT32 kind = badge(screen, RIGHT - 16, 195, tr(clone ? "CLONE" : "PARENT ROM"), clone ? ORANGE : GREEN,
		clone ? ORANGE_DARK : GREEN_DARK);
	const std::string full = text_of(DRV_FULLNAME);
	const INT32 room = system - x - 34;
	skin_text(screen, skin_measure(FONT_HEAD, full.c_str()) > room ? FONT_ROW : FONT_HEAD, x + 18, 166, room, ALIGN_LEFT,
		WHITE, full.c_str());
	skin_text(screen, FONT_SMALL, x + 18, 197, kind - x - 30, ALIGN_LEFT, GREY, ("ROM: " + name + ".zip").c_str());

	picture(screen, x + 10, "TITLE", menu.has_title, menu.title);
	picture(screen, RIGHT - 10 - PICTURE_WIDTH - 12, "GAMEPLAY SNAP", menu.has_snap, menu.snap);

	const INT32 first = x + 18, second = x + 310;
	fact(screen, first, 484, 284, "MANUFACTURER:", text_of(DRV_MANUFACTURER));
	fact(screen, first, 512, 284, "GENRE:", genre_names(BurnDrvGetGenreFlags()));
	fact(screen, first, 540, 284, "SERIES:", family_names(BurnDrvGetFamilyFlags()));
	char players[16];
	snprintf(players, sizeof players, "%dP", (int)BurnDrvGetMaxPlayers());
	fact(screen, second, 484, 238, "YEAR:", text_of(DRV_DATE));
	fact(screen, second, 512, 238, "PLAYERS:", players);
	fact(screen, second, 540, 238, "CLONE OF:", clone ? parent : tr("None"));

	INT32 width = 0, height = 0;
	BurnDrvGetFullSize(&width, &height);
	char screen_size[48];
	snprintf(screen_size, sizeof screen_size, "%s %dx%d",
		tr(BurnDrvGetFlags() & BDF_ORIENTATION_VERTICAL ? "Vertical" : "Horizontal"), (int)width, (int)height);
	const std::string note = text_of(DRV_COMMENT);
	skin_box(screen, x + 14, 562, RIGHT - x - 28, 58, 6, BACKGROUND, LINE, 2);
	fact(screen, x + 28, 579, RIGHT - x - 56, "SCREEN:", screen_size);
	fact(screen, x + 28, 603, RIGHT - x - 56, "NOTE:", note);
}

// A letter or a year, four times the size of a title, over the list.
static void draw_jump(UINT16 *screen)
{
	enum { SCALE = 4, HEIGHT = 40 };
	static UINT16 small[SKIN_WIDTH * HEIGHT];
	const INT32 width = skin_measure(FONT_TITLE, menu.jump.c_str()) + 4;
	const INT32 box = width * SCALE + 48 > 200 ? width * SCALE + 48 : 200;
	const INT32 x = LEFT + (566 - box) / 2, y = 300;
	skin_box(screen, x, y, box, HEIGHT * SCALE + 16, 16, BACKGROUND, YELLOW, 4);
	skin_fill(small, 0, 0, width, HEIGHT, BACKGROUND);
	skin_text(small, FONT_TITLE, 0, HEIGHT / 2, width, ALIGN_CENTRE, WHITE, menu.jump.c_str());
	const INT32 left = x + (box - width * SCALE) / 2;
	for (INT32 row = 0; row < HEIGHT * SCALE; row++)
		for (INT32 column = 0; column < width * SCALE; column++)
			screen[(y + 8 + row) * SKIN_WIDTH + left + column] = small[row / SCALE * SKIN_WIDTH + column / SCALE];
}

static void draw_list(UINT16 *screen)
{
	background(screen);
	system_tabs(screen);
	const INT32 set = menu.choices.value[ROW_SYSTEM];
	std::string total = number((INT32)menu.games.size()) + " " + tr("GAMES");
	if (set)
		total += "  |  " + upper(system_name(set)) + ": " + number(system_games(set));
	skin_text(screen, FONT_SMALL, RIGHT - 400, 90, 400, ALIGN_RIGHT, GREY, total.c_str());

	panel(screen, LEFT, 140, 566, 492, 42);
	const INT32 count = (INT32)menu.shown.size();
	char head[96];
	snprintf(head, sizeof head, "%s  |  %s  (%d/%d)", upper(system_name(set)).c_str(),
		option_name(ROW_SORT, menu.choices.value[ROW_SORT]), count ? (int)menu.selected + 1 : 0, (int)count);
	skin_text(screen, FONT_TEXT, LEFT + 20, 162, 530, ALIGN_LEFT, GREY, head);
	if (!count)
		skin_text(screen, FONT_ROW, LEFT, 300, 566, ALIGN_CENTRE, GREY,
			tr(menu.games.empty() ? "No games in the roms folder" : "No games match the filters"));
	for (INT32 row = 0; row < LIST_ROWS && menu.first_row + row < count; row++) {
		const INT32 at = menu.first_row + row;
		const INT32 y = 192 + row * 48;
		const bool chosen = at == menu.selected;
		row_box(screen, LEFT + 16, y, 524, 42, chosen, true);
		nBurnDrvActive = menu.games[menu.shown[at]].driver;
		char players[16];
		snprintf(players, sizeof players, "%dP", (int)BurnDrvGetMaxPlayers());
		INT32 left = badge(screen, LEFT + 528, y + 21, players, chosen ? ORANGE : GREY, chosen ? ORANGE_DARK : ROW);
		if (menu.games[menu.shown[at]].favorite) {
			// A diamond.
			left -= 24;
			for (INT32 line = -7; line <= 7; line++)
				skin_fill(screen, left + 10 - (7 - abs(line)), y + 21 + line, 2 * (7 - abs(line)) + 1, 1, YELLOW);
		}
		skin_text(screen, FONT_TEXT, LEFT + 28, y + 21, left - LEFT - 38, ALIGN_LEFT, chosen ? ORANGE : WHITE,
			upper(menu.games[menu.shown[at]].name).c_str());
	}
	scroll_bar(screen, LEFT + 550, 192, 426, menu.first_row, LIST_ROWS, count);
	draw_game(screen);
	if (!menu.jump.empty())
		draw_jump(screen);

	const Hint hints[] = { { "A", "Play" }, { "B", "Favorite" }, { "X", "Filters" }, { "Y", "Search" },
		{ "LB RB", "System" }, { "LT RT", "Page" }, { "< >", menu.choices.value[ROW_SORT] ? "Year" : "Letter" },
		{ "RS", "Random" }, { "BACK", "Rescan" }, { "START", "Settings" } };
	footer(screen, hints, 10);
}

static void key_box(UINT16 *screen, INT32 x, INT32 y, INT32 width, const char *label, bool chosen, UINT32 color)
{
	row_box(screen, x, y, width, 48, chosen, true);
	skin_text(screen, strlen(label) > 1 ? FONT_ROW : FONT_HEAD, x, y + 24, width, ALIGN_CENTRE,
		chosen ? ORANGE : color, label);
}

static void draw_search(UINT16 *screen)
{
	background(screen);
	skin_text(screen, FONT_TITLE, RIGHT - 500, 56, 500, ALIGN_RIGHT, WHITE, tr("SEARCH"));

	panel(screen, LEFT, 132, 528, 500, 0);
	skin_ring(screen, LEFT + 17, 149, 494, 70, 11, CYAN, 2, 90);
	skin_box(screen, LEFT + 20, 152, 488, 64, 8, BACKGROUND, CYAN, 3);
	const INT32 typed = skin_text(screen, FONT_TITLE, LEFT + 38, 184, 370, ALIGN_LEFT, WHITE, menu.query.c_str());
	skin_fill(screen, LEFT + 40 + typed, 168, 14, 32, ORANGE);
	char length[32];
	snprintf(length, sizeof length, "%d / %d", (int)menu.query.size(), (int)QUERY_LENGTH);
	skin_text(screen, FONT_SMALL, LEFT + 388, 184, 100, ALIGN_RIGHT, GREY, length);

	const bool keys = !menu.in_results;
	for (INT32 i = 0; i <= DELETE_KEY; i++) {
		const char letter[2] = { i == DELETE_KEY ? '\0' : KEYS[i], '\0' };
		key_box(screen, LEFT + 20 + (i % KEY_COLUMNS) * 49, 236 + (i / KEY_COLUMNS) * 58, i == DELETE_KEY ? 92 : 43,
			i == DELETE_KEY ? tr("DEL") : letter, keys && menu.key == i, WHITE);
	}
	static const char *const wide[WIDE_KEYS] = { "SPACE", "CLEAR", "DONE" };
	for (INT32 i = 0; i < WIDE_KEYS; i++)
		key_box(screen, LEFT + 20 + i * 165, 478, 156, tr(wide[i]), keys && menu.key == KEY_COLUMNS * LETTER_ROWS + i,
			i == WIDE_KEYS - 1 ? GREEN : WHITE);
	skin_text(screen, FONT_SMALL, LEFT + 20, 570, 488, ALIGN_CENTRE, GREY, tr("Looks in titles, ROM names and makers."));
	std::string filters;
	for (INT32 row = ROW_SYSTEM; row <= ROW_CLONES; row++)
		if (menu.choices.value[row]) {
			filters += filters.empty() ? "" : ", ";
			// "Hidden" alone doesn't say what is.
			if (row == ROW_CLONES || row == ROW_PLAYERS)
				filters += std::string(row_name(row)) + ": ";
			filters += option_name(row, menu.choices.value[row]);
		}
	if (!filters.empty())
		skin_text(screen, FONT_SMALL, LEFT + 20, 598, 488, ALIGN_CENTRE, CYAN,
			(std::string(tr("Filters")) + ": " + filters).c_str());

	const INT32 x = 612;
	const INT32 count = (INT32)menu.results.size();
	panel(screen, x, 132, RIGHT - x, 500, 52);
	char title[96];
	snprintf(title, sizeof title, tr("Results for '%s'"), menu.query.c_str());
	skin_text(screen, FONT_ROW, x + 20, 158, 380, ALIGN_LEFT, WHITE, menu.query.empty() ? tr("All games") : title);
	skin_text(screen, FONT_TEXT, RIGHT - 200, 158, 180, ALIGN_RIGHT, ORANGE,
		(number(count) + " " + tr(count == 1 ? "match" : "matches")).c_str());
	if (!count)
		skin_text(screen, FONT_ROW, x, 300, RIGHT - x, ALIGN_CENTRE, GREY,
			tr(menu.filtered_out ? "The filters hide every result." : "No games match. Delete a letter."));
	for (INT32 row = 0; row < RESULT_ROWS && menu.first_result + row < count; row++) {
		const INT32 at = menu.first_result + row;
		const INT32 y = 196 + row * 53;
		const bool chosen = menu.in_results && at == menu.result;
		row_box(screen, x + 16, y, RIGHT - x - 44, 46, chosen, true);
		nBurnDrvActive = menu.games[menu.results[at]].driver;
		const INT32 left = badge(screen, RIGHT - 40, y + 23, upper(system_of(BurnDrvGetHardwareCode())).c_str(), chosen ? ORANGE : GREY,
			chosen ? ORANGE_DARK : ROW);
		skin_text(screen, FONT_TEXT, x + 30, y + 23, left - x - 42, ALIGN_LEFT, chosen ? ORANGE : WHITE,
			upper(menu.games[menu.results[at]].name).c_str());
	}
	scroll_bar(screen, RIGHT - 20, 196, 418, menu.first_result, RESULT_ROWS, count);

	if (menu.in_results) {
		static const Hint hints[] = { { "A", "Play" }, { "B", "Keyboard" }, { "X", "Delete" }, { "Y", "Space" },
			{ "LB RB", "System" }, { "LT RT", "Page" }, { "BACK", "Filters" } };
		footer(screen, hints, 7);
	} else {
		static const Hint hints[] = { { "A", "Type" }, { "B", "Close" }, { "X", "Delete" }, { "Y", "Space" },
			{ "LB RB", "System" }, { "BACK", "Filters" }, { "START", "Go to results" } };
		footer(screen, hints, 7);
	}
}

static void draw_filters(UINT16 *screen)
{
	background(screen);
	skin_text(screen, FONT_TITLE, 470, 56, 420, ALIGN_CENTRE, WHITE, tr("FILTER & SORT"));
	const std::string matched = number((INT32)menu.shown.size()) + " " + tr("GAMES MATCH");
	badge(screen, RIGHT, 56, matched.c_str(), WHITE, ROW);

	panel(screen, LEFT, 140, 440, 492, 0);
	for (INT32 row = 0; row < FILTER_ROWS; row++) {
		const INT32 y = 158 + row * 78;
		const bool chosen = row == menu.filter_row;
		row_box(screen, LEFT + 18, y, 404, 64, chosen, !menu.in_options);
		skin_text(screen, FONT_ROW, LEFT + 36, y + 32, 160, ALIGN_LEFT, chosen ? ORANGE : WHITE, row_name(row));
		skin_text(screen, FONT_ROW, LEFT + 196, y + 32, 208, ALIGN_RIGHT,
			menu.choices.value[row] ? CYAN : GREY, option_name(row, menu.choices.value[row]));
	}

	const INT32 x = 524;
	const INT32 row = menu.filter_row;
	panel(screen, x, 140, RIGHT - x, 492, 48);
	skin_text(screen, FONT_TEXT, x + 20, 165, 600, ALIGN_LEFT, GREY, upper(row_name(row)).c_str());
	const bool grid = row == ROW_SYSTEM || row == ROW_GENRE;
	const INT32 columns = grid ? 3 : 1;
	const INT32 width = grid ? 212 : 660;
	const INT32 count = option_count(row);
	// Eight rows of the grid fit; it scrolls to the one the cursor is on.
	INT32 top = menu.option / columns - 7;
	if (top < 0)
		top = 0;
	for (INT32 i = top * columns; i < count && i < (top + 8) * columns; i++) {
		const INT32 left = x + 16 + (i % columns) * (width + 8);
		const INT32 y = 202 + (i / columns - top) * 52;
		const bool cursor = menu.in_options && i == menu.option;
		const bool set = i == menu.choices.value[row];
		row_box(screen, left, y, width, 44, cursor, true);
		if (set && !cursor)
			skin_box(screen, left, y, width, 44, 7, ROW, CYAN, 3);
		skin_text(screen, FONT_TEXT, left + 14, y + 22, row == ROW_SYSTEM ? width - 80 : width - 28, ALIGN_LEFT,
			cursor ? ORANGE : set ? CYAN : row == ROW_SYSTEM && !system_games(i) ? GREY : WHITE, option_name(row, i));
		if (row == ROW_SYSTEM)
			skin_text(screen, FONT_SMALL, left + width - 74, y + 22, 60, ALIGN_RIGHT, GREY,
				number(system_games(i)).c_str());
	}
	scroll_bar(screen, RIGHT - 12, 202, 408, top, 8, (count + columns - 1) / columns);

	static const Hint hints[] = { { "A", "Choose" }, { "B", "Cancel" }, { "X", "Reset all" }, { "LB RB", "Category" },
		{ "START", "Done" } };
	footer(screen, hints, 5);
}

static void draw_settings(UINT16 *screen)
{
	background(screen);
	skin_text(screen, FONT_TITLE, 470, 56, 420, ALIGN_CENTRE, WHITE, tr("SETTINGS"));

	const INT32 x = 320, width = SKIN_WIDTH - 2 * x;
	panel(screen, x, 200, width, 260, 0);
	static const char *const names[SETTING_ROWS] = { "Menu sounds", "Language" };
	for (INT32 row = 0; row < SETTING_ROWS; row++) {
		const INT32 y = 224 + row * 82;
		const bool chosen = row == menu.setting;
		row_box(screen, x + 24, y, width - 48, 64, chosen, true);
		skin_text(screen, FONT_ROW, x + 44, y + 32, 300, ALIGN_LEFT, chosen ? ORANGE : WHITE, tr(names[row]));
		if (row == SETTING_SOUNDS)
			badge(screen, x + width - 44, y + 32, tr(menu.sounds ? "ON" : "OFF"), menu.sounds ? GREEN : GREY,
				menu.sounds ? GREEN_DARK : ROW);
		else
			badge(screen, x + width - 44, y + 32, lang_name(lang_get()), CYAN, ROW);
	}
	skin_text(screen, FONT_SMALL, x, 414, width, ALIGN_CENTRE, GREY, tr("The games' own sound isn't changed."));

	static const Hint hints[] = { { "A", "Change" }, { "B", "Back" } };
	footer(screen, hints, 2);
}

void draw_question(UINT16 *screen, const char *question, const char *const answers[2], INT32 choice)
{
	const INT32 width = 600, height = 250, x = (SKIN_WIDTH - width) / 2, y = 200;
	panel(screen, x, y, width, height, 64);
	skin_text(screen, FONT_ROW, x + 20, y + 38, width - 40, ALIGN_CENTRE, WHITE, tr(question));
	for (INT32 i = 0; i < 2; i++) {
		row_box(screen, x + 30, y + 88 + i * 70, width - 60, 56, i == choice, true);
		skin_text(screen, FONT_ROW, x + 30, y + 116 + i * 70, width - 60, ALIGN_CENTRE, i == choice ? ORANGE : WHITE,
			tr(answers[i]));
	}
	static const Hint hints[] = { { "A", "Choose" } };
	footer(screen, hints, 1);
}

void draw_pause(UINT16 *screen, const Pause &pause)
{
	const bool choosing = pause.view == PAUSE_CHOICES;
	const INT32 count = choosing ? (INT32)pause.choices.size() : (INT32)STATE_SLOTS;
	const INT32 width = 600, height = 110 + count * 66 + 50, x = (SKIN_WIDTH - width) / 2, y = (648 - height) / 2;
	panel(screen, x, y, width, height, 64);
	const char *const title = choosing ? "PAUSED" : pause.view == PAUSE_LOAD ? "LOAD" : "SAVE";
	skin_text(screen, FONT_TITLE, x, y + 38, width, ALIGN_CENTRE, WHITE, tr(title));
	static const char *const choices[] = { "Resume", "Save", "Load", "Quit to the list" };
	for (INT32 i = 0; i < count; i++) {
		const bool chosen = i == (choosing ? pause.choice : pause.slot);
		const INT32 top = y + 88 + i * 66;
		row_box(screen, x + 30, top, width - 60, 52, chosen, true);
		const UINT32 color = chosen ? ORANGE : WHITE;
		if (choosing) {
			skin_text(screen, FONT_ROW, x + 30, top + 26, width - 60, ALIGN_CENTRE, color, tr(choices[pause.choices[i]]));
			continue;
		}
		char slot[32];
		snprintf(slot, sizeof slot, "%s %d", tr("Slot"), (int)i + 1);
		skin_text(screen, FONT_ROW, x + 52, top + 26, 160, ALIGN_LEFT, color, slot);
		char when[32] = "";
		const struct tm *const date = pause.slots[i] == SLOT_USED ? localtime(&pause.saved[i]) : NULL;
		if (date)
			strftime(when, sizeof when, "%Y-%m-%d %H:%M", date);
		const char *const holds = pause.slots[i] == SLOT_EMPTY ? tr("Empty")
			: pause.slots[i] == SLOT_FOREIGN ? tr("From another program") : when;
		skin_text(screen, FONT_TEXT, x + 220, top + 26, width - 270, ALIGN_RIGHT, chosen ? ORANGE : GREY, holds);
	}
	const char *const message = pause.view == PAUSE_REPLACE ? "Write over this slot?" : pause.message;
	if (*message)
		skin_text(screen, FONT_TEXT, x + 20, y + height - 30, width - 40, ALIGN_CENTRE, YELLOW, tr(message));
	if (choosing) {
		static const Hint hints[] = { { "A", "Choose" }, { "B", "Resume" } };
		footer(screen, hints, 2);
	} else {
		static const Hint hints[] = { { "A", "Choose" }, { "B", "Back" } };
		footer(screen, hints, 2);
	}
}

void draw_menu(UINT16 *screen)
{
	const UINT32 driver = nBurnDrvActive;
	switch (menu.view) {
		case VIEW_LIST: draw_list(screen); break;
		case VIEW_SEARCH: draw_search(screen); break;
		case VIEW_FILTERS: draw_filters(screen); break;
		case VIEW_SETTINGS: draw_settings(screen); break;
	}
	nBurnDrvActive = driver;
}

// A name on two lines, broken at a space, if one isn't enough.
static void big_name(UINT16 *screen, INT32 x, INT32 width, const std::string &name)
{
	size_t at = std::string::npos;
	if (skin_measure(FONT_TITLE, name.c_str()) > width)
		for (size_t i = name.find(' '); i != std::string::npos; i = name.find(' ', i + 1)) {
			if (skin_measure(FONT_TITLE, name.substr(0, i).c_str()) > width)
				break;
			at = i;
		}
	if (at == std::string::npos) {
		skin_text(screen, FONT_TITLE, x, 244, width, ALIGN_LEFT, WHITE, name.c_str());
		return;
	}
	skin_text(screen, FONT_TITLE, x, 208, width, ALIGN_LEFT, WHITE, name.substr(0, at).c_str());
	skin_text(screen, FONT_TITLE, x, 246, width, ALIGN_LEFT, WHITE, name.substr(at + 1).c_str());
}

void draw_loading(UINT16 *screen, const Loading &game, UINT32 read, UINT32 total)
{
	enum { SEGMENTS = 26 };
	background(screen);
	// A floor grid behind it all.
	for (INT32 y = 150; y < 648; y += 62)
		skin_fill(screen, 0, y, SKIN_WIDTH, 1, LINE, 150);
	for (INT32 x = 40; x < SKIN_WIDTH; x += 100)
		skin_fill(screen, x, 106, 1, 542, LINE, 150);
	skin_text(screen, FONT_TITLE, 470, 56, 420, ALIGN_CENTRE, WHITE, tr("LAUNCHING GAME"));
	badge(screen, RIGHT, 56, game.system.c_str(), CYAN, ROW);

	// The title screen if there is one, or else the game in play.
	skin_chamfer(screen, LEFT + 12, 192, 428, 332, 22, PANEL_HEAD, EDGE, 4);
	skin_box(screen, LEFT + 20, 200, 412, 316, 20, SCREEN_BLACK, LINE, 3);
	const UINT16 *pixels = menu.has_title ? menu.title : menu.has_snap ? menu.snap : NULL;
	if (pixels) {
		static UINT16 large[384 * 288];
		const INT32 width = menu.picture_width * 3 / 2;
		for (INT32 y = 0; y < 288; y++)
			for (INT32 x = 0; x < width; x++)
				large[y * width + x] = pixels[y * 2 / 3 * menu.picture_width + x * 2 / 3];
		skin_picture(screen, LEFT + 34 + (384 - width) / 2, 214, large, width, 288);
		for (INT32 y = 214; y < 502; y += 3)
			skin_fill(screen, LEFT + 34, y, 384, 1, 0x000000, 50);
	} else {
		skin_text(screen, FONT_HEAD, LEFT + 20, 358, 412, ALIGN_CENTRE, GREY, game.system.c_str());
	}

	const INT32 x = 540, width = RIGHT - x;
	big_name(screen, x, width, upper(game.name));
	skin_text(screen, FONT_TEXT, x, 288, width, ALIGN_LEFT, GREY, game.details.c_str());

	skin_ring(screen, x - 4, 312, 598, 60, 11, ORANGE, 3, 70);
	skin_box(screen, x, 316, 590, 52, 8, BACKGROUND, EDGE, 3);
	const INT32 lit = total ? (INT32)(read * SEGMENTS / total) : 0;
	for (INT32 i = 0; i < SEGMENTS; i++)
		skin_fill(screen, x + 10 + i * 22, 326, 17, 32, i < lit ? ORANGE : LINE);
	char percent[16];
	snprintf(percent, sizeof percent, "%u%%", total ? (unsigned)(read * 100 / total) : 0);
	skin_text(screen, FONT_HEAD, RIGHT - 80, 342, 80, ALIGN_RIGHT, ORANGE, percent);

	const bool started = total && read == total;
	char roms[64];
	snprintf(roms, sizeof roms, tr(total ? "Reading the ROMs: %u of %u" : "Reading the ROMs"), (unsigned)read,
		(unsigned)total);
	skin_text(screen, FONT_ROW, x, 420, 120, ALIGN_LEFT, started ? GREEN : ORANGE, tr(started ? "[ OK ]" : "[ NOW ]"));
	skin_text(screen, FONT_ROW, x + 125, 420, width - 125, ALIGN_LEFT, WHITE, roms);
	skin_text(screen, FONT_ROW, x, 456, 120, ALIGN_LEFT, started ? ORANGE : GREY, tr(started ? "[ NOW ]" : "[ WAIT ]"));
	skin_text(screen, FONT_ROW, x + 125, 456, width - 125, ALIGN_LEFT, started ? WHITE : GREY, tr("Starting the game"));

	skin_fill(screen, 0, 648, SKIN_WIDTH, SKIN_HEIGHT - 648, BAND);
	skin_fill(screen, 0, 648, SKIN_WIDTH, 2, LINE);
	skin_text(screen, FONT_TEXT, 0, FOOTER, SKIN_WIDTH, ALIGN_CENTRE, GREY,
		tr("In a game, press both sticks in to pause"));
}

void draw_problem(UINT16 *screen, const Loading &game, const char *problem)
{
	background(screen);
	skin_text(screen, FONT_TITLE, RIGHT - 500, 56, 500, ALIGN_RIGHT, RED, tr("LAUNCH ERROR"));

	skin_ring(screen, LEFT - 4, 132, RIGHT - LEFT + 8, 128, 14, RED, 3, 90);
	skin_box(screen, LEFT, 136, RIGHT - LEFT, 120, 10, RED_DARK, RED, 3);
	for (INT32 y = 0; y < 66; y++) {
		skin_fill(screen, LEFT + 70 - y * 40 / 66, 162 + y, y * 80 / 66 + 2, 1, RED);
		if (y > 14 && y < 60)
			skin_fill(screen, LEFT + 70 - (y - 14) * 40 / 66, 162 + y, (y - 14) * 80 / 66 + 2, 1, RED_DARK);
	}
	skin_fill(screen, LEFT + 68, 186, 6, 22, RED);
	skin_fill(screen, LEFT + 68, 212, 6, 6, RED);
	skin_text(screen, FONT_TITLE, LEFT + 134, 178, RIGHT - LEFT - 166, ALIGN_LEFT, WHITE,
		(std::string(tr("UNABLE TO START:")) + " " + upper(game.name)).c_str());
	skin_text(screen, FONT_ROW, LEFT + 134, 220, RIGHT - LEFT - 166, ALIGN_LEFT, GREY, problem);

	panel(screen, LEFT, 284, 564, 340, 52);
	skin_text(screen, FONT_ROW, LEFT + 22, 310, 520, ALIGN_LEFT, WHITE, tr("ROM files with problems"));
	const RomFault *faults;
	const UINT32 count = roms_faults(&faults);
	if (!count)
		skin_text(screen, FONT_TEXT, LEFT + 22, 366, 520, ALIGN_LEFT, GREY, tr("None was found missing or different."));
	for (UINT32 i = 0; i < count && i < 7; i++) {
		const INT32 y = 366 + (INT32)i * 34;
		skin_text(screen, FONT_TEXT, LEFT + 22, y, 140, ALIGN_LEFT, faults[i].missing ? RED : ORANGE,
			tr(faults[i].missing ? "MISSING" : "DIFFERENT"));
		skin_text(screen, FONT_TEXT, LEFT + 160, y, 390, ALIGN_LEFT, WHITE, faults[i].name);
	}

	panel(screen, 652, 284, RIGHT - 652, 340, 52);
	skin_text(screen, FONT_ROW, 674, 310, 520, ALIGN_LEFT, WHITE, tr("How to fix it"));
	static const char *const steps[] = {
		"1.  Use a ROM set that matches this version.",
		"2.  A clone also needs its parent's .zip file",
		"     in the roms folder.",
		"3.  Put BIOS files, such as neogeo.zip, there too.",
		"4.  Press Back on the list to rescan.",
		"",
		"Details are in FBANextPlus.log.",
	};
	for (UINT32 i = 0; i < sizeof steps / sizeof steps[0]; i++)
		skin_text(screen, FONT_TEXT, 674, 366 + (INT32)i * 34, RIGHT - 690, ALIGN_LEFT,
			i == 6 ? GREY : WHITE, tr(steps[i]));

	static const Hint hints[] = { { "A", "Try again" }, { "B", "Back to the list" } };
	footer(screen, hints, 2);
}
