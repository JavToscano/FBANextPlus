// Controllers to the game's buttons and analog controls, by the names every driver gives them: "p1 up", "p1 fire 1",
// "p2 coin", "p1 x-axis", "mouse y-axis".
#include "burnint.h"
#include "game_options.h"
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
	// How far a stick moves before an analog control does.
	STICK_DEAD_ZONE = 7849,
	// Values drivers expect with a stick all the way: for a wheel or a flight stick, which stay where they're put, and for
	// a sight, a dial or a trackball, which move by it each frame.
	POSITION_RANGE = 0x600,
	MOTION_RANGE = 0x400,
	// Above the controller's own 16 button bits.
	LEFT_TRIGGER = 0x10000,
	RIGHT_TRIGGER = 0x20000,
	// Not Back and Start, which softmodded consoles take for screenshots.
	LEAVE = INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB,
};

struct Binding {
	UINT8 *value;
	UINT8 player;
	UINT32 normal;	// the layout's
	UINT32 buttons;	// as the player changed them
};

enum Source {
	LEFT_X,
	LEFT_Y,		// down is positive
	RIGHT_X,
	LEFT_PEDAL,
	RIGHT_PEDAL,
	BOTH_PEDALS,	// a lever: the right trigger pushes it, the left one pulls it
};

struct Analog {
	UINT16 *value;
	UINT8 player;
	UINT8 source;
	UINT16 range;
};

struct Switch {
	UINT8 *value;
	INT32 input;
	UINT8 setting;
};

static Binding bindings[MAX_INPUTS];
static UINT32 binding_count;
static Analog analogs[MAX_INPUTS];
static UINT32 analog_count;
// The stick's directions that aren't the D-pad's too, for each player, as the stick has another use.
static UINT32 taken_from_dpad[MAX_CONTROLLERS];
static bool has_sight[MAX_CONTROLLERS];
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
			switches[s].input = dip.nInput + offset;
			switches[s].setting = 0;
			switch_count++;
		}
		switches[s].setting = (switches[s].setting & ~dip.nMask) | (dip.nSetting & dip.nMask);
	}
}

static INT32 dip_offset()
{
	BurnDIPInfo dip;
	for (UINT32 i = 0; BurnDrvGetDIPInfo(&dip, i) == 0; i++)
		if (dip.nFlags == 0xF0)
			return dip.nInput;
	return 0;
}

static Switch *find_switch(INT32 input)
{
	for (UINT32 s = 0; s < switch_count; s++)
		if (switches[s].input == input)
			return &switches[s];
	return NULL;
}

static void change_switch(const DipChange &change)
{
	Switch *const found = find_switch(change.input);
	if (!found)
		return;
	found->setting = (found->setting & ~change.mask) | (change.setting & change.mask);
	*found->value = found->setting;
}

// A setting takes as many entries as its flags' low half says: after it, what has to be set for it to be offered.
static bool is_offered(const BurnDIPInfo *entry, UINT32 index, INT32 offset)
{
	for (INT32 n = 1; n < (entry->nFlags & 0x0F); n++) {
		BurnDIPInfo condition;
		if (BurnDrvGetDIPInfo(&condition, index + n))
			return false;
		const Switch *const found = find_switch(condition.nInput + offset);
		const bool holds = found && (found->setting & condition.nMask) == condition.nSetting;
		if (holds == ((entry->nFlags & 0x80) != 0))
			return false;
	}
	return true;
}

std::vector<Dip> input_dips()
{
	std::vector<Dip> dips;
	const INT32 offset = dip_offset();
	BurnDIPInfo header;
	for (UINT32 i = 0; BurnDrvGetDIPInfo(&header, i) == 0; i++) {
		if (header.nFlags != 0xFE && header.nFlags != 0xFD)
			continue;
		Dip dip;
		dip.name = header.szText ? header.szText : "";
		dip.current = -1;
		UINT32 at = i + 1;
		for (INT32 n = 0; n < header.nSetting; n++) {
			BurnDIPInfo entry;
			if (BurnDrvGetDIPInfo(&entry, at) || entry.nFlags >= 0xF0 || !(entry.nFlags & 0x0F))
				break;
			const Switch *const found = find_switch(entry.nInput + offset);
			if (found && entry.szText && is_offered(&entry, at, offset)) {
				if ((found->setting & entry.nMask) == entry.nSetting)
					dip.current = (INT32)dip.settings.size();
				dip.settings.push_back(entry.szText);
				dip.entries.push_back(at);
			}
			at += entry.nFlags & 0x0F;
		}
		if (dip.settings.size() > 1)
			dips.push_back(dip);
	}
	return dips;
}

void input_set_dip(const Dip &dip, INT32 setting)
{
	BurnDIPInfo entry;
	if (BurnDrvGetDIPInfo(&entry, dip.entries[setting]))
		return;
	const DipChange change = { entry.nInput + dip_offset(), entry.nMask, entry.nSetting };
	change_switch(change);
	options_set_dip(change);
}

// The controller's buttons that can be changed, in GameOptions' order.
static const UINT32 PAD[PAD_BUTTONS] = { INPUT_GAMEPAD_A, INPUT_GAMEPAD_B, INPUT_GAMEPAD_X, INPUT_GAMEPAD_Y,
	INPUT_GAMEPAD_LEFT_SHOULDER, INPUT_GAMEPAD_RIGHT_SHOULDER, LEFT_TRIGGER, RIGHT_TRIGGER };

void input_apply_buttons()
{
	for (UINT32 b = 0; b < binding_count; b++) {
		UINT32 buttons = bindings[b].normal;
		for (INT32 i = 0; i < PAD_BUTTONS; i++)
			buttons &= ~PAD[i];
		for (INT32 i = 0; i < PAD_BUTTONS; i++)
			if (bindings[b].normal & PAD[game_options.buttons[i]])
				buttons |= PAD[i];
		bindings[b].buttons = buttons;
	}
}

std::vector<Action> input_actions()
{
	std::vector<Action> actions;
	BurnInputInfo input;
	const NamedButton *fire = four_buttons;
	for (UINT32 i = 0; BurnDrvGetInputInfo(&input, i) == 0; i++)
		if (input.szInfo && strcmp(input.szInfo, "p1 fire 5") == 0 && !is_volume(&input))
			fire = six_buttons;
	for (UINT32 i = 0; BurnDrvGetInputInfo(&input, i) == 0; i++) {
		if (input.nType != BIT_DIGITAL || !input.szInfo || !input.szName || is_volume(&input)
				|| strncmp(input.szInfo, "p1 fire ", 8) != 0)
			continue;
		const UINT32 buttons = find_button(fire, input.szInfo + 3);
		for (INT32 b = 0; b < PAD_BUTTONS; b++)
			if (buttons == PAD[b]) {
				const Action action = { strncmp(input.szName, "P1 ", 3) == 0 ? input.szName + 3 : input.szName, b };
				actions.push_back(action);
			}
	}
	return actions;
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

static bool name_has(const BurnInputInfo *input, const char *text)
{
	return input->szName && strstr(input->szName, text) != NULL;
}

// The player of an input, from 0: by its code, or by its name, as a mouse's code says nothing. -1 if it has none.
static INT32 player_of(const BurnInputInfo *input)
{
	const char *info = input->szInfo;
	if (info[0] == 'p' && info[1] >= '1' && info[1] <= '4' && info[2] == ' ')
		return info[1] - '1';
	if (strncmp(info, "mouse ", 6) != 0)
		return -1;
	const char *name = input->szName;
	return name && name[0] == 'P' && name[1] >= '1' && name[1] <= '4' ? name[1] - '1' : 0;
}

static void open_analog(const BurnInputInfo *input)
{
	const INT32 player = player_of(input);
	if (player < 0 || analog_count == MAX_INPUTS)
		return;
	const char *control = input->szInfo + (input->szInfo[0] == 'p' ? 3 : 6);
	Analog *analog = &analogs[analog_count];
	analog->value = input->pShortVal;
	analog->player = player;
	analog->range = MOTION_RANGE;
	if (strcmp(control, "x-axis") == 0 || strcmp(control, "y-axis") == 0) {
		static const char *const positions[] = { "Steering", "Left/Right", "Up/Down", "Stick ", "Bank ", "Moving " };
		for (size_t i = 0; i < sizeof positions / sizeof positions[0]; i++)
			if (name_has(input, positions[i]) && !name_has(input, "Target"))
				analog->range = POSITION_RANGE;
		if (control[0] == 'x') {
			analog->source = LEFT_X;
			taken_from_dpad[player] |= INPUT_GAMEPAD_DPAD_LEFT | INPUT_GAMEPAD_DPAD_RIGHT;
		} else {
			analog->source = LEFT_Y;
			taken_from_dpad[player] |= INPUT_GAMEPAD_DPAD_UP | INPUT_GAMEPAD_DPAD_DOWN;
		}
		if (input->szInfo[0] == 'm' || name_has(input, "Gun") || name_has(input, "Crosshair") || name_has(input, "Target"))
			has_sight[player] = true;
	} else if (strcmp(control, "z-axis") == 0) {
		analog->source = name_has(input, "Throttle") ? BOTH_PEDALS : RIGHT_X;
	} else if (name_has(input, "Brake") || name_has(input, "Left")) {
		analog->source = LEFT_PEDAL;
	} else {
		analog->source = RIGHT_PEDAL;
	}
	analog_count++;
}

// The buttons of a digital input, or 0 if the controller has none for it.
static UINT32 buttons_of(const BurnInputInfo *input, const NamedButton *fire)
{
	const char *info = input->szInfo;
	const INT32 player = player_of(input);
	if (strncmp(info, "mouse button", 12) == 0) {
		if (strcmp(info + 12, " 2") == 0)
			return INPUT_GAMEPAD_B | LEFT_TRIGGER;
		return INPUT_GAMEPAD_A | RIGHT_TRIGGER;
	}
	UINT32 buttons = find_button(common, info + 3);
	if (!buttons)
		buttons = find_button(fire, info + 3);
	// Pedals that are only on or off, and guns, are on the triggers too.
	if (buttons && name_has(input, "Accelerate"))
		buttons |= RIGHT_TRIGGER;
	if (buttons && name_has(input, "Brake"))
		buttons |= LEFT_TRIGGER;
	if (buttons && has_sight[player] && strcmp(info + 3, "fire 1") == 0)
		buttons |= RIGHT_TRIGGER;
	return buttons;
}

void input_open()
{
	seat_players();
	memset(ignored, 0, sizeof ignored);
	binding_count = 0;
	switch_count = 0;
	analog_count = 0;
	memset(taken_from_dpad, 0, sizeof taken_from_dpad);
	memset(has_sight, 0, sizeof has_sight);
	player_count = BurnDrvGetMaxPlayers();
	if (player_count > MAX_CONTROLLERS)
		player_count = MAX_CONTROLLERS;

	BurnInputInfo input;
	const NamedButton *fire = four_buttons;
	for (UINT32 i = 0; BurnDrvGetInputInfo(&input, i) == 0; i++)
		if (input.szInfo && strcmp(input.szInfo, "p1 fire 5") == 0 && !is_volume(&input))
			fire = six_buttons;
	// Analog controls first: they change what some buttons do.
	for (UINT32 i = 0; BurnDrvGetInputInfo(&input, i) == 0; i++)
		if ((input.nType == BIT_ANALOG_REL || input.nType == BIT_ANALOG_ABS) && input.pShortVal && input.szInfo) {
			open_analog(&input);
			*input.pShortVal = 0;
		}
	for (UINT32 i = 0; binding_count < MAX_INPUTS && BurnDrvGetInputInfo(&input, i) == 0; i++) {
		if (input.nType != BIT_DIGITAL || !input.pVal || !input.szInfo || is_volume(&input))
			continue;
		const INT32 player = player_of(&input);
		if (player < 0)
			continue;
		const UINT32 buttons = buttons_of(&input, fire);
		if (!buttons) {
			xsdk_log_write("input: no button for %s (%s)", input.szName, input.szInfo);
			continue;
		}
		Binding *binding = &bindings[binding_count++];
		binding->value = input.pVal;
		binding->player = player;
		binding->normal = buttons;
	}
	options_load();
	input_apply_buttons();
	open_switches();
	for (UINT32 i = 0; i < switch_count; i++)
		*switches[i].value = switches[i].setting;
	for (size_t i = 0; i < game_options.dips.size(); i++)
		change_switch(game_options.dips[i]);
}

// What a controller holds down, the left stick's directions among the D-pad's, but for those in without_stick. Its state
// goes in state, all zeros if there is none.
static UINT32 read_controller(UINT32 controller, INPUT_STATE *out = NULL, UINT32 without_stick = 0)
{
	INPUT_STATE state;
	memset(&state, 0, sizeof state);
	const bool connected = XamInputGetState(controller, 0, &state) == ERROR_SUCCESS;
	if (!connected)
		memset(&state, 0, sizeof state);
	if (out)
		*out = state;
	if (!connected)
		return 0;
	UINT32 stick = 0;
	if (state.gamepad.thumb_ly > STICK_THRESHOLD)
		stick |= INPUT_GAMEPAD_DPAD_UP;
	if (state.gamepad.thumb_ly < -STICK_THRESHOLD)
		stick |= INPUT_GAMEPAD_DPAD_DOWN;
	if (state.gamepad.thumb_lx < -STICK_THRESHOLD)
		stick |= INPUT_GAMEPAD_DPAD_LEFT;
	if (state.gamepad.thumb_lx > STICK_THRESHOLD)
		stick |= INPUT_GAMEPAD_DPAD_RIGHT;
	UINT32 held = state.gamepad.buttons | (stick & ~without_stick);
	if (state.gamepad.left_trigger > TRIGGER_THRESHOLD)
		held |= LEFT_TRIGGER;
	if (state.gamepad.right_trigger > TRIGGER_THRESHOLD)
		held |= RIGHT_TRIGGER;
	return held;
}

// A stick's position, out of range all the way, and 0 around the middle.
static INT32 scaled(INT32 position, INT32 range)
{
	const INT32 distance = abs(position) - STICK_DEAD_ZONE;
	if (distance <= 0)
		return 0;
	const INT32 value = distance * range / (32767 - STICK_DEAD_ZONE);
	return position < 0 ? -(value > range ? range : value) : (value > range ? range : value);
}

static INT32 pedal(UINT8 trigger)
{
	return trigger > TRIGGER_THRESHOLD / 2 ? trigger * 0x101 : 0;
}

static UINT16 analog_value(const Analog *analog, const INPUT_STATE *state)
{
	switch (analog->source) {
	case LEFT_X: return scaled(state->gamepad.thumb_lx, analog->range);
	case LEFT_Y: return scaled(-state->gamepad.thumb_ly, analog->range);
	case RIGHT_X: return scaled(state->gamepad.thumb_rx, analog->range);
	case LEFT_PEDAL: return pedal(state->gamepad.left_trigger);
	case RIGHT_PEDAL: return pedal(state->gamepad.right_trigger);
	default: return (state->gamepad.right_trigger - state->gamepad.left_trigger) * analog->range / 255;
	}
}

bool input_read()
{
	// Any controller can leave the game, whether or not it plays.
	UINT32 held[MAX_CONTROLLERS];
	INPUT_STATE states[MAX_CONTROLLERS];
	for (UINT32 player = 0; player < MAX_CONTROLLERS; player++) {
		const UINT32 controller = controller_of[player];
		held[controller] = read_controller(controller, &states[controller], taken_from_dpad[player]);
		ignored[controller] &= held[controller];
		held[controller] &= ~ignored[controller];
		if ((held[controller] & LEAVE) == LEAVE)
			return false;
	}
	for (UINT32 i = 0; i < binding_count; i++)
		*bindings[i].value = (held[controller_of[bindings[i].player]] & bindings[i].buttons) != 0;
	for (UINT32 i = 0; i < analog_count; i++)
		*analogs[i].value = analog_value(&analogs[i], &states[controller_of[analogs[i].player]]);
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
		{ INPUT_GAMEPAD_RIGHT_THUMB, MENU_RANDOM },
	};
	UINT32 result = 0;
	for (UINT32 player = 0; player < MAX_CONTROLLERS; player++) {
		UINT32 held = read_controller(player);
		// A stick pushed askew while scrolling mustn't jump by letter.
		if (held & (INPUT_GAMEPAD_DPAD_UP | INPUT_GAMEPAD_DPAD_DOWN))
			held &= ~(INPUT_GAMEPAD_DPAD_LEFT | INPUT_GAMEPAD_DPAD_RIGHT);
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
