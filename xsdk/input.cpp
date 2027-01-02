// Controllers to the game's buttons, by the names every driver gives them: "p1 up", "p1 fire 1", "p2 coin".
#include "burnint.h"
#include "input.h"

extern "C" {
#include "xsdk/kernel.h"
#include "xsdk/log.h"
}

enum {
	MAX_INPUTS = 256,
	MAX_CONTROLLERS = 4,
	STICK_THRESHOLD = 16000,
	TRIGGER_THRESHOLD = 64,
	// Above the controller's own 16 button bits.
	LEFT_TRIGGER = 0x10000,
	RIGHT_TRIGGER = 0x20000,
	// Not Back and Start, which softmodded consoles take for screenshots.
	LEAVE = INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB,
};

struct Binding {
	UINT8 *value;
	UINT8 player;
	UINT32 buttons;
};

struct Switch {
	UINT8 *value;
	UINT8 setting;
};

static Binding bindings[MAX_INPUTS];
static UINT32 binding_count;
static Switch switches[MAX_INPUTS];
static UINT32 switch_count;
static UINT32 player_count;
// The controller that last pressed A in the menu, and so chose the game, and each player's.
static UINT32 chooser;
static UINT32 controller_of[MAX_CONTROLLERS];
// Each controller's buttons held since before the game was resumed.
static UINT32 ignored[MAX_CONTROLLERS];

struct NamedButton {
	const char *name;
	UINT32 buttons;
};

static const NamedButton common[] = {
	{ "coin", INPUT_GAMEPAD_BACK },
	{ "start", INPUT_GAMEPAD_START },
	{ "up", INPUT_GAMEPAD_DPAD_UP },
	{ "down", INPUT_GAMEPAD_DPAD_DOWN },
	{ "left", INPUT_GAMEPAD_DPAD_LEFT },
	{ "right", INPUT_GAMEPAD_DPAD_RIGHT },
	{ "select", INPUT_GAMEPAD_LEFT_THUMB },
	{ NULL, 0 },
};

static const NamedButton four_buttons[] = {
	{ "fire 1", INPUT_GAMEPAD_A },
	{ "fire 2", INPUT_GAMEPAD_B },
	{ "fire 3", INPUT_GAMEPAD_X },
	{ "fire 4", INPUT_GAMEPAD_Y },
	{ NULL, 0 },
};

// Punches over kicks, as on the cabinet.
static const NamedButton six_buttons[] = {
	{ "fire 1", INPUT_GAMEPAD_X },
	{ "fire 2", INPUT_GAMEPAD_Y },
	{ "fire 3", INPUT_GAMEPAD_RIGHT_SHOULDER },
	{ "fire 4", INPUT_GAMEPAD_A },
	{ "fire 5", INPUT_GAMEPAD_B },
	{ "fire 6", RIGHT_TRIGGER },
	{ "fire 7", INPUT_GAMEPAD_LEFT_SHOULDER },
	{ "fire 8", LEFT_TRIGGER },
	{ NULL, 0 },
};

static UINT32 find_button(const NamedButton *buttons, const char *name)
{
	for (; buttons->name; buttons++)
		if (strcmp(buttons->name, name) == 0)
			return buttons->buttons;
	return 0;
}

// The volume buttons inside a CPS2 cabinet, which its drivers put after the player's: fire 7 and 8 in some games, but as
// low as fire 2 and 3 in others. The console has a volume of its own.
static bool is_volume(const BurnInputInfo *input)
{
	return input->szName && strncmp(input->szName, "Volume ", 7) == 0;
}

static void open_switches()
{
	BurnDIPInfo dip;
	INT32 offset = 0;
	for (UINT32 i = 0; BurnDrvGetDIPInfo(&dip, i) == 0; i++) {
		if (dip.nFlags == 0xF0) {
			offset = dip.nInput;
			break;
		}
	}
	for (UINT32 i = 0; BurnDrvGetDIPInfo(&dip, i) == 0; i++) {
		if (dip.nFlags != 0xFF)
			continue;
		BurnInputInfo input;
		memset(&input, 0, sizeof input);
		if (BurnDrvGetInputInfo(&input, dip.nInput + offset) || !input.pVal)
			continue;
		UINT32 s = 0;
		while (s < switch_count && switches[s].value != input.pVal)
			s++;
		if (s == MAX_INPUTS)
			continue;
		if (s == switch_count) {
			switches[s].value = input.pVal;
			switches[s].setting = 0;
			switch_count++;
		}
		switches[s].setting = (switches[s].setting & ~dip.nMask) | (dip.nSetting & dip.nMask);
	}
}

static bool is_connected(UINT32 controller)
{
	INPUT_STATE state;
	return XamInputGetState(controller, 0, &state) == ERROR_SUCCESS;
}

// Player 1 is the controller that chose the game. The other connected ones follow in order, then the rest, for those
// connected later.
static void seat_players()
{
	UINT32 player = 0;
	controller_of[player++] = chooser;
	for (INT32 wanted = 1; wanted >= 0; wanted--)
		for (UINT32 controller = 0; controller < MAX_CONTROLLERS; controller++)
			if (controller != chooser && is_connected(controller) == (wanted != 0))
				controller_of[player++] = controller;
}

void input_open()
{
	seat_players();
	memset(ignored, 0, sizeof ignored);
	binding_count = 0;
	switch_count = 0;
	player_count = BurnDrvGetMaxPlayers();
	if (player_count > MAX_CONTROLLERS)
		player_count = MAX_CONTROLLERS;

	BurnInputInfo input;
	const NamedButton *fire = four_buttons;
	for (UINT32 i = 0; BurnDrvGetInputInfo(&input, i) == 0; i++)
		if (input.szInfo && strcmp(input.szInfo, "p1 fire 5") == 0 && !is_volume(&input))
			fire = six_buttons;
	for (UINT32 i = 0; binding_count < MAX_INPUTS && BurnDrvGetInputInfo(&input, i) == 0; i++) {
		const char *info = input.szInfo;
		if (input.nType != BIT_DIGITAL || !input.pVal || !info || is_volume(&input))
			continue;
		if (info[0] != 'p' || info[1] < '1' || info[1] > '4' || info[2] != ' ')
			continue;
		UINT32 buttons = find_button(common, info + 3);
		if (!buttons)
			buttons = find_button(fire, info + 3);
		if (!buttons) {
			xsdk_log_write("input: no button for %s (%s)", input.szName, info);
			continue;
		}
		Binding *binding = &bindings[binding_count++];
		binding->value = input.pVal;
		binding->player = info[1] - '1';
		binding->buttons = buttons;
	}
	open_switches();
	for (UINT32 i = 0; i < switch_count; i++)
		*switches[i].value = switches[i].setting;
}

static UINT32 read_controller(UINT32 player)
{
	INPUT_STATE state;
	memset(&state, 0, sizeof state);
	if (XamInputGetState(player, 0, &state) != ERROR_SUCCESS)
		return 0;
	UINT32 held = state.gamepad.buttons;
	if (state.gamepad.thumb_ly > STICK_THRESHOLD)
		held |= INPUT_GAMEPAD_DPAD_UP;
	if (state.gamepad.thumb_ly < -STICK_THRESHOLD)
		held |= INPUT_GAMEPAD_DPAD_DOWN;
	if (state.gamepad.thumb_lx < -STICK_THRESHOLD)
		held |= INPUT_GAMEPAD_DPAD_LEFT;
	if (state.gamepad.thumb_lx > STICK_THRESHOLD)
		held |= INPUT_GAMEPAD_DPAD_RIGHT;
	if (state.gamepad.left_trigger > TRIGGER_THRESHOLD)
		held |= LEFT_TRIGGER;
	if (state.gamepad.right_trigger > TRIGGER_THRESHOLD)
		held |= RIGHT_TRIGGER;
	return held;
}

bool input_read()
{
	// Any controller can leave the game, whether or not it plays.
	UINT32 held[MAX_CONTROLLERS];
	for (UINT32 controller = 0; controller < MAX_CONTROLLERS; controller++) {
		held[controller] = read_controller(controller);
		ignored[controller] &= held[controller];
		held[controller] &= ~ignored[controller];
		if ((held[controller] & LEAVE) == LEAVE)
			return false;
	}
	for (UINT32 i = 0; i < binding_count; i++)
		*bindings[i].value = (held[controller_of[bindings[i].player]] & bindings[i].buttons) != 0;
	for (UINT32 i = 0; i < switch_count; i++)
		*switches[i].value = switches[i].setting;
	return true;
}

void input_resume()
{
	for (UINT32 controller = 0; controller < MAX_CONTROLLERS; controller++)
		ignored[controller] = read_controller(controller);
}

UINT32 input_menu()
{
	static const UINT32 buttons[][2] = {
		{ INPUT_GAMEPAD_DPAD_UP, MENU_UP },
		{ INPUT_GAMEPAD_DPAD_DOWN, MENU_DOWN },
		{ INPUT_GAMEPAD_DPAD_LEFT, MENU_LEFT },
		{ INPUT_GAMEPAD_DPAD_RIGHT, MENU_RIGHT },
		{ INPUT_GAMEPAD_A, MENU_ACCEPT },
		{ INPUT_GAMEPAD_BACK, MENU_SCAN },
		{ INPUT_GAMEPAD_LEFT_SHOULDER, MENU_PREVIOUS },
		{ INPUT_GAMEPAD_RIGHT_SHOULDER, MENU_NEXT },
		{ LEFT_TRIGGER, MENU_PAGE_UP },
		{ RIGHT_TRIGGER, MENU_PAGE_DOWN },
		{ INPUT_GAMEPAD_B, MENU_BACK },
		{ INPUT_GAMEPAD_X, MENU_X },
		{ INPUT_GAMEPAD_Y, MENU_Y },
		{ INPUT_GAMEPAD_START, MENU_START },
	};
	UINT32 result = 0;
	for (UINT32 player = 0; player < MAX_CONTROLLERS; player++) {
		const UINT32 held = read_controller(player);
		static bool was_accepting[MAX_CONTROLLERS];
		const bool accepting = (held & INPUT_GAMEPAD_A) != 0;
		if (accepting && !was_accepting[player])
			chooser = player;
		was_accepting[player] = accepting;
		for (UINT32 i = 0; i < sizeof buttons / sizeof buttons[0]; i++)
			if (held & buttons[i][0])
				result |= buttons[i][1];
		if ((held & LEAVE) == LEAVE)
			result |= MENU_LEAVE;
	}
	return result;
}
