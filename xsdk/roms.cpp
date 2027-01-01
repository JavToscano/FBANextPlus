// ROMs from .zip files, each matched by its CRC and then by its names, as FB Alpha does.
#include "burnint.h"
#include "roms.h"
#include "unzip.h"

extern "C" {
#include "xsdk/log.h"
}

static const char *const folders[] = {
	"game:\\roms\\",
	"hdd:\\Emulators\\FBANext360\\roms\\Arcade\\",
	"hdd:\\Emulators\\FBANext360\\roms\\",
};

enum {
	MAX_ZIPS = 20,
	MAX_ROMS = 1024,
};

struct FoundRom {
	unzFile zip;	// NULL if it wasn't found
	unz_file_pos position;
};

static unzFile zips[MAX_ZIPS];
static UINT32 zip_count;
static FoundRom found[MAX_ROMS];
static UINT32 rom_count;

static void open_zips()
{
	char *name = NULL;
	for (UINT32 i = 0; zip_count < MAX_ZIPS && BurnDrvGetZipName(&name, i) == 0; i++) {
		if (!name)
			continue;
		bool opened = false;
		for (UINT32 f = 0; !opened && f < sizeof folders / sizeof folders[0]; f++) {
			char path[MAX_PATH];
			snprintf(path, sizeof path, "%s%s.zip", folders[f], name);
			unzFile zip = unzOpen(path);
			if (!zip)
				continue;
			zips[zip_count++] = zip;
			opened = true;
			xsdk_log_write("roms: %s", path);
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
static void match_entries(unzFile zip, bool *by_crc)
{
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
			found[i].zip = zip;
			by_crc[i] = same_crc;
		}
	}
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
	unzFile zip = found[i].zip;
	if (unzGoToFilePos(zip, &found[i].position) != UNZ_OK || unzOpenCurrentFile(zip) != UNZ_OK)
		return 1;
	const int bytes = unzReadCurrentFile(zip, dest, rom.nLen);
	const int closed = unzCloseCurrentFile(zip);
	if (bytes < 0 || closed != UNZ_OK) {
		char *name = NULL;
		BurnDrvGetRomName(&name, i, 0);
		xsdk_log_write("roms: reading %s failed: %d, %d", name ? name : "?", bytes, closed);
		return 1;
	}
	if (written)
		*written = bytes;
	return 0;
}

bool roms_open()
{
	roms_close();
	while (rom_count < MAX_ROMS && BurnDrvGetRomInfo(NULL, rom_count) == 0)
		rom_count++;
	open_zips();

	static bool by_crc[MAX_ROMS];
	memset(by_crc, 0, sizeof by_crc);
	for (UINT32 z = 0; z < zip_count; z++)
		match_entries(zips[z], by_crc);

	bool complete = true;
	for (UINT32 i = 0; i < rom_count; i++) {
		BurnRomInfo rom;
		memset(&rom, 0, sizeof rom);
		BurnDrvGetRomInfo(&rom, i);
		if (!rom.nType || by_crc[i])
			continue;
		char *name = NULL;
		BurnDrvGetRomName(&name, i, 0);
		const bool needed = !(rom.nType & (BRF_OPT | BRF_NODUMP));
		if (found[i].zip)
			xsdk_log_write("roms: %s isn't the expected dump", name ? name : "?");
		else if (needed)
			xsdk_log_write("roms: %s is missing", name ? name : "?");
		if (needed && !found[i].zip)
			complete = false;
	}
	BurnExtLoadRom = load_rom;
	return complete;
}

void roms_close()
{
	for (UINT32 z = 0; z < zip_count; z++)
		unzClose(zips[z]);
	zip_count = 0;
	rom_count = 0;
	memset(found, 0, sizeof found);
	BurnExtLoadRom = NULL;
}
