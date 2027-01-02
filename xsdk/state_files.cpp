// The slots' files: savestates\<driver> slot NN.fs, next to the program, as FBANext names them.
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "burnint.h"
#include "states.h"
#include "xsdk/log.h"

static const char FOLDER[] = "game:\\savestates";

enum {
	// Where states.cpp marks its own files.
	OFFSET_WRITER = 64,
	// No game's state is near it.
	MOST_FILE_BYTES = 32 * 1024 * 1024,
};

static std::string slot_path(int slot)
{
	char path[128];
	if (slot == STATE_AUTO)
		snprintf(path, sizeof path, "%s\\%s auto.fs", FOLDER, BurnDrvGetTextA(DRV_NAME));
	else
		snprintf(path, sizeof path, "%s\\%s slot %02d.fs", FOLDER, BurnDrvGetTextA(DRV_NAME), slot + 1);
	return path;
}

static bool read_file(const char *path, std::string &content)
{
	FILE *file = fopen(path, "rb");
	if (!file)
		return false;
	content.clear();
	char block[16384];
	size_t bytes;
	while ((bytes = fread(block, 1, sizeof block, file)) > 0 && content.size() < MOST_FILE_BYTES)
		content.append(block, bytes);
	const bool whole = !ferror(file) && feof(file);
	fclose(file);
	return whole;
}

StateSlot state_slot(int slot, time_t *saved)
{
	const std::string path = slot_path(slot);
	*saved = 0;
	FILE *file = fopen(path.c_str(), "rb");
	if (!file)
		return SLOT_EMPTY;
	char writer[4] = "";
	const bool ours = fseek(file, OFFSET_WRITER, SEEK_SET) == 0 && fread(writer, 1, 4, file) == 4
		&& memcmp(writer, "FBNP", 4) == 0;
	fclose(file);
	struct stat about;
	if (stat(path.c_str(), &about) == 0)
		*saved = about.st_mtime;
	if (ours)
		return SLOT_USED;
	// FBANext's may load. One that doesn't is left as it is.
	std::string content;
	return read_file(path.c_str(), content) && state_fits(content) ? SLOT_USED : SLOT_FOREIGN;
}

bool state_save(int slot)
{
	std::string content;
	if (!state_write(content))
		return false;
	mkdir(FOLDER, 0777);
	// Under another name first, so that a save cut short leaves the slot as it was.
	const std::string path = slot_path(slot);
	const std::string unfinished = path + ".new";
	FILE *file = fopen(unfinished.c_str(), "wb");
	bool written = file != NULL;
	if (file) {
		written = fwrite(content.data(), 1, content.size(), file) == content.size();
		written = fclose(file) == 0 && written;
	}
	if (written && rename(unfinished.c_str(), path.c_str()) == 0)
		return true;
	xsdk_log_write("states: %s couldn't be written", path.c_str());
	remove(unfinished.c_str());
	return false;
}

bool state_load(int slot)
{
	const std::string path = slot_path(slot);
	std::string content;
	if (read_file(path.c_str(), content) && state_read(content))
		return true;
	xsdk_log_write("states: %s couldn't be loaded", path.c_str());
	return false;
}
