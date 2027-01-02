// ROMs from .zip files, each matched by its CRC and then by its names, as FB Alpha does.
#include <algorithm>
#include <dirent.h>
#include <string>
#include <vector>

#include "burnint.h"
#include "roms.h"
#include "lang.h"
#include "unzip.h"

extern "C" {
#include "xsdk/log.h"
#include "xsdk/thread.h"
}

static const char ROMS_FOLDER[] = "game:\\roms\\";

enum {
	MAX_ZIPS = 20,
	MAX_ROMS = 1024,
	// A worn disk can fail to read something, then manage it a moment later.
	READ_TRIES = 6,
	MAX_FAULTS = 16,
	RETRY_MS = 250,
};

struct Zip {
	unzFile file;	// NULL if it couldn't be opened again
	char path[MAX_PATH];
};

struct FoundRom {
	Zip *zip;	// NULL if it wasn't found
	unz_file_pos position;
};

static Zip zips[MAX_ZIPS];
static UINT32 zip_count;
static UINT32 unread_count;
static FoundRom found[MAX_ROMS];
static UINT32 rom_count;
static std::vector<std::string> folders;	// the ROMs' own, then those in it
static std::vector<std::string> names;	// of the .zip files, in lower case and in order
static char problem[128];
static void (*on_progress)(UINT32, UINT32);
static bool read_already[MAX_ROMS];
static UINT32 read_count;
static UINT32 wanted_count;
static UINT32 total_size;
static RomFault faults[MAX_FAULTS];
static UINT32 fault_count;

static std::string lower(std::string text)
{
	for (size_t i = 0; i < text.size(); i++)
		text[i] = (char)tolower((UINT8)text[i]);
	return text;
}

static bool is_zip(const std::string &name)
{
	return name.size() > 4 && name.compare(name.size() - 4, 4, ".zip") == 0;
}

// Adds a folder's .zip files to the list, and the names of its other entries to others.
static bool scan_folder(const std::string &path, std::vector<std::string> *others)
{
	DIR *folder = opendir(path.c_str());
	if (!folder)
		return false;
	while (const struct dirent *entry = readdir(folder)) {
		const std::string name = lower(entry->d_name);
		if (is_zip(name))
			names.push_back(name.substr(0, name.size() - 4));
		else if (others && name[0] != '.')
			others->push_back(entry->d_name);
	}
	closedir(folder);
	return true;
}

UINT32 roms_scan()
{
	std::vector<std::string> others;
	names.clear();
	folders.clear();
	if (scan_folder(ROMS_FOLDER, &others))
		folders.push_back(ROMS_FOLDER);
	for (size_t i = 0; i < others.size(); i++) {
		const std::string path = ROMS_FOLDER + others[i] + "\\";
		if (scan_folder(path, NULL))
			folders.push_back(path);
	}
	std::sort(names.begin(), names.end());
	names.erase(std::unique(names.begin(), names.end()), names.end());
	return (UINT32)names.size();
}

bool roms_has(const char *name)
{
	return name && std::binary_search(names.begin(), names.end(), lower(name));
}

const char *roms_problem()
{
	return problem;
}

static void open_zips()
{
	char *name = NULL;
	for (UINT32 i = 0; zip_count < MAX_ZIPS && BurnDrvGetZipName(&name, i) == 0; i++) {
		if (!name)
			continue;
		bool opened = false;
		// Every folder's: two systems can have a game of the same name, and match_entries tells them apart.
		for (UINT32 f = 0; zip_count < MAX_ZIPS && f < folders.size(); f++) {
			Zip *zip = &zips[zip_count];
			snprintf(zip->path, sizeof zip->path, "%s%s.zip", folders[f].c_str(), name);
			zip->file = unzOpen(zip->path);
			if (!zip->file)
				continue;
			zip_count++;
			opened = true;
			xsdk_log_write("roms: %s", zip->path);
		}
		if (!opened)
			xsdk_log_write("roms: %s.zip isn't there", name);
	}
}

static bool has_name(UINT32 rom, const char *entry)
{
	const char *slash = strrchr(entry, '/');
	const char *file = slash ? slash + 1 : entry;
	char *name = NULL;
	for (INT32 aka = 0; BurnDrvGetRomName(&name, rom, aka) == 0; aka++)
		if (name && strcasecmp(name, file) == 0)
			return true;
	return false;
}

// Goes through a .zip once: a matching CRC wins over a matching name.
static void match_entries(Zip *from, bool *by_crc)
{
	unzFile zip = from->file;
	for (int status = unzGoToFirstFile(zip); status == UNZ_OK; status = unzGoToNextFile(zip)) {
		unz_file_info info;
		char entry[MAX_PATH];
		if (unzGetCurrentFileInfo(zip, &info, entry, sizeof entry, NULL, 0, NULL, 0) != UNZ_OK)
			continue;
		for (UINT32 i = 0; i < rom_count; i++) {
			if (by_crc[i])
				continue;
			BurnRomInfo rom;
			memset(&rom, 0, sizeof rom);
			BurnDrvGetRomInfo(&rom, i);
			const bool same_crc = rom.nCrc && rom.nCrc == info.crc;
			if (!same_crc && (found[i].zip || !has_name(i, entry)))
				continue;
			if (unzGetFilePos(zip, &found[i].position) != UNZ_OK)
				continue;
			found[i].zip = from;
			by_crc[i] = same_crc;
		}
	}
}

// Reads a ROM whole, or returns -1. Its CRC is checked once all of it is read.
static int read_rom(const FoundRom *from, UINT8 *dest, UINT32 size)
{
	unzFile zip = from->zip->file;
	unz_file_pos position = from->position;
	if (!zip || unzGoToFilePos(zip, &position) != UNZ_OK || unzOpenCurrentFile(zip) != UNZ_OK)
		return -1;
	const int bytes = unzReadCurrentFile(zip, dest, size);
	const int closed = unzCloseCurrentFile(zip);
	return closed == UNZ_OK ? bytes : -1;
}

static INT32 __cdecl load_rom(UINT8 *dest, INT32 *written, INT32 i)
{
	if (written)
		*written = 0;
	if (i < 0 || i >= (INT32)rom_count || !found[i].zip)
		return 1;
	BurnRomInfo rom;
	memset(&rom, 0, sizeof rom);
	BurnDrvGetRomInfo(&rom, i);
	char *name = NULL;
	BurnDrvGetRomName(&name, i, 0);
	Zip *zip = found[i].zip;
	// A game missing one isn't run (main.cpp), so once one is given up, the rest aren't worth the wait.
	const UINT32 tries = unread_count ? 1 : READ_TRIES;
	for (UINT32 attempt = 1; attempt <= tries; attempt++) {
		const int bytes = read_rom(&found[i], dest, rom.nLen);
		if (bytes >= 0) {
			if (attempt > 1)
				xsdk_log_write("roms: %s read at attempt %u", name ? name : "?", (unsigned)attempt);
			if (written)
				*written = bytes;
			if (!read_already[i]) {
				read_already[i] = true;
				read_count++;
				if (on_progress)
					on_progress(read_count < wanted_count ? read_count : wanted_count, wanted_count);
			}
			return 0;
		}
		xsdk_log_write("roms: reading %s failed, attempt %u of %u", name ? name : "?", (unsigned)attempt,
			(unsigned)tries);
		if (attempt == tries)
			break;
		// The open file remembers its error, so it's opened afresh.
		if (zip->file)
			unzClose(zip->file);
		xsdk_thread_sleep(RETRY_MS);
		zip->file = unzOpen(zip->path);
	}
	unread_count++;
	snprintf(problem, sizeof problem, tr("%s can't be read from the disk"), name ? name : tr("A ROM"));
	return 1;
}

UINT32 roms_unread()
{
	return unread_count;
}

void roms_on_progress(void (*progress)(UINT32, UINT32))
{
	on_progress = progress;
}

UINT32 roms_size()
{
	return total_size;
}

UINT32 roms_faults(const RomFault **list)
{
	*list = faults;
	return fault_count;
}

static void add_fault(const char *name, bool missing)
{
	if (fault_count == MAX_FAULTS) {
		if (!missing)
			return;
		fault_count--;
	}
	// Missing ones go ahead of wrong ones.
	UINT32 at = fault_count;
	while (missing && at && !faults[at - 1].missing) {
		faults[at] = faults[at - 1];
		at--;
	}
	snprintf(faults[at].name, sizeof faults[at].name, "%s", name);
	faults[at].missing = missing;
	fault_count++;
}

bool roms_open()
{
	roms_close();
	problem[0] = '\0';
	fault_count = 0;
	total_size = 0;
	wanted_count = 0;
	read_count = 0;
	memset(read_already, 0, sizeof read_already);
	while (rom_count < MAX_ROMS && BurnDrvGetRomInfo(NULL, rom_count) == 0)
		rom_count++;
	open_zips();

	static bool by_crc[MAX_ROMS];
	memset(by_crc, 0, sizeof by_crc);
	for (UINT32 z = 0; z < zip_count; z++)
		match_entries(&zips[z], by_crc);

	UINT32 missing = 0;
	for (UINT32 i = 0; i < rom_count; i++) {
		BurnRomInfo rom;
		memset(&rom, 0, sizeof rom);
		BurnDrvGetRomInfo(&rom, i);
		if (rom.nType && found[i].zip) {
			wanted_count++;
			total_size += rom.nLen;
		}
		if (!rom.nType || by_crc[i])
			continue;
		char *name = NULL;
		BurnDrvGetRomName(&name, i, 0);
		const bool needed = !(rom.nType & (BRF_OPT | BRF_NODUMP));
		if (found[i].zip)
			xsdk_log_write("roms: %s isn't the expected dump", name ? name : "?");
		else if (needed)
			xsdk_log_write("roms: %s is missing", name ? name : "?");
		if (found[i].zip || needed)
			add_fault(name ? name : "?", !found[i].zip);
		if (needed && !found[i].zip && missing++ == 0)
			snprintf(problem, sizeof problem, tr("%s is missing"), name ? name : tr("A ROM"));
	}
	if (missing > 1) {
		const size_t length = strlen(problem);
		snprintf(problem + length, sizeof problem - length, tr(", and %u more"), (unsigned)(missing - 1));
	}
	BurnExtLoadRom = load_rom;
	return missing == 0;
}

void roms_close()
{
	for (UINT32 z = 0; z < zip_count; z++)
		if (zips[z].file)
			unzClose(zips[z].file);
	zip_count = 0;
	rom_count = 0;
	unread_count = 0;
	memset(found, 0, sizeof found);
	BurnExtLoadRom = NULL;
}
