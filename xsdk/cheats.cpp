// A cheat file is lines of:
//   cheat "Infinite Credits"
//   default 0
//   0 "Disabled"
//   1 "Enabled", 0, 0xFF0D59, 0x09        (then more CPU, address, value)
//   include "another file, without its extension"
// Cheats without two options to pick from, such as the titles between them, are left out, and so are those for a CPU
// the driver doesn't have.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "burnint.h"
#include "cheats.h"

enum {
	MOST_CHEATS = 500,
	// Each option takes about 8 KB.
	MOST_OPTIONS_IN_ALL = 2000,
	MOST_INCLUDES = 4,
};

static const char FOLDER[] = "game:\\cheats\\";

static CheatInfo *first_cheat;
static CheatInfo *last_cheat;
// The cheat being read, not in the list until it's whole.
static CheatInfo *reading;
static INT32 reading_options;
static bool reading_fits;
static INT32 cheat_count;
static INT32 option_total;

static void free_cheat(CheatInfo *cheat)
{
	for (INT32 i = 0; i < CHEAT_MAX_OPTIONS; i++)
		free(cheat->pOption[i]);
	free(cheat);
}

static void finish_cheat()
{
	if (!reading)
		return;
	if (reading_fits && reading_options >= 2 && cheat_count < MOST_CHEATS) {
		reading->pPrevious = last_cheat;
		if (last_cheat)
			last_cheat->pNext = reading;
		else
			first_cheat = reading;
		last_cheat = reading;
		cheat_count++;
	} else {
		free_cheat(reading);
	}
	reading = NULL;
}

// The text between the line's first quotes, and where the line goes on. NULL without them.
static const char *quoted(const char *line, char *text, size_t size)
{
	const char *start = strchr(line, '"');
	const char *end = start ? strchr(start + 1, '"') : NULL;
	if (!end)
		return NULL;
	size_t length = end - start - 1;
	if (length >= size)
		length = size - 1;
	memcpy(text, start + 1, length);
	text[length] = '\0';
	return end + 1;
}

// The next number after a comma. False at the line's end, or at anything else.
static bool next_number(const char **line, UINT32 *number)
{
	const char *at = *line + strspn(*line, " \t");
	if (*at != ',')
		return false;
	at++;
	char *end;
	*number = (UINT32)strtoul(at, &end, 0);
	if (end == at)
		return false;
	*line = end;
	return true;
}

static void read_option(const char *line, int cpus)
{
	CheatOption *const option = (CheatOption *)calloc(1, sizeof(CheatOption));
	if (!option)
		return;
	const char *rest = quoted(line, option->szOptionName, sizeof option->szOptionName);
	if (!rest || reading_options >= CHEAT_MAX_OPTIONS || option_total >= MOST_OPTIONS_IN_ALL) {
		free(option);
		return;
	}
	UINT32 cpu, address, value;
	for (INT32 n = 0; n < CHEAT_MAX_ADDRESS && next_number(&rest, &cpu) && next_number(&rest, &address)
			&& next_number(&rest, &value); n++) {
		if ((INT32)cpu < 0 || (INT32)cpu >= cpus)
			reading_fits = false;
		option->AddressInfo[n].nCPU = (INT32)cpu;
		option->AddressInfo[n].nAddress = (INT32)address;
		option->AddressInfo[n].nValue = value;
	}
	reading->pOption[reading_options++] = option;
	option_total++;
}

static bool read_into(const char *path, int cpus, int depth)
{
	FILE *file = fopen(path, "r");
	if (!file)
		return false;
	static char line[8192];
	while (fgets(line, sizeof line, file)) {
		const char *at = line + strspn(line, " \t");
		char text[CHEAT_MAX_NAME];
		if (strncmp(at, "cheat", 5) == 0) {
			finish_cheat();
			if (!quoted(at, text, sizeof text))
				continue;
			reading = (CheatInfo *)calloc(1, sizeof(CheatInfo));
			if (!reading)
				break;
			strcpy(reading->szCheatName, text);
			reading_options = 0;
			reading_fits = true;
		} else if (strncmp(at, "include", 7) == 0) {
			finish_cheat();
			if (depth < MOST_INCLUDES && quoted(at, text, sizeof text)) {
				// A name, not a path.
				if (!strchr(text, '\\') && !strchr(text, '/'))
					read_into((std::string(FOLDER) + text + ".ini").c_str(), cpus, depth + 1);
			}
		} else if (reading && *at >= '0' && *at <= '9') {
			read_option(at, cpus);
		}
	}
	finish_cheat();
	fclose(file);
	return true;
}

bool cheats_read(const char *path, int cpus)
{
	first_cheat = last_cheat = reading = NULL;
	cheat_count = option_total = 0;
	const bool found = read_into(path, cpus, 0);
	pCheatInfo = first_cheat;
	return found;
}

void cheats_load()
{
	bCheatsAllowed = true;
	const char *const names[] = { BurnDrvGetTextA(DRV_NAME), BurnDrvGetTextA(DRV_PARENT) };
	for (size_t i = 0; i < 2; i++)
		if (names[i] && cheats_read((std::string(FOLDER) + names[i] + ".ini").c_str(), CheatCpuCount()))
			return;
}

std::vector<CheatLine> cheats_list()
{
	std::vector<CheatLine> lines;
	for (const CheatInfo *cheat = pCheatInfo; cheat; cheat = cheat->pNext) {
		const CheatLine line = { cheat->szCheatName, cheat->pOption[cheat->nCurrent]->szOptionName };
		lines.push_back(line);
	}
	return lines;
}

void cheats_step(int cheat, int by)
{
	const CheatInfo *found = pCheatInfo;
	for (int i = 0; i < cheat && found; i++)
		found = found->pNext;
	if (!found)
		return;
	INT32 count = 0;
	while (count < CHEAT_MAX_OPTIONS && found->pOption[count])
		count++;
	CheatEnable(cheat, (found->nCurrent + count + by) % count);
}
