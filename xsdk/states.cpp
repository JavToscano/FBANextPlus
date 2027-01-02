// The file is what FBANext writes: "FB1 ", then a chunk with a header of 16 words and the driver's memory, compressed.
// The core's own reader isn't used, as it applies a damaged file in part.
#include <stdio.h>
#include <string.h>
#include <vector>

#include "burnint.h"
#include "states.h"
#include "states_unsupported.h"
#include "zlib.h"

enum {
	OFFSET_CHUNK = 4,
	OFFSET_CHUNK_BYTES = 8,
	OFFSET_VERSION = 12,
	OFFSET_NVRAM_VERSION = 16,
	OFFSET_ALL_VERSION = 20,
	OFFSET_PACKED_BYTES = 24,
	OFFSET_GAME = 28,
	GAME_BYTES = 32,
	OFFSET_FRAME = 60,
	// A word FBANext leaves at 0, which tells this program's files from others.
	OFFSET_WRITER = 64,
	HEADER_BYTES = 76,
	// No game's file is near it.
	MOST_FILE_BYTES = 32 * 1024 * 1024,
};

static const char WRITER[] = "FBNP";

// The memory being copied to or from.
static std::string memory;
static size_t position;

static INT32 __cdecl count_area(struct BurnArea *area)
{
	position += area->nLen;
	return 0;
}

static INT32 __cdecl copy_out(struct BurnArea *area)
{
	memory.append((const char *)area->Data, area->nLen);
	return 0;
}

static INT32 __cdecl copy_in(struct BurnArea *area)
{
	if (area->nLen <= memory.size() - position)
		memcpy(area->Data, memory.data() + position, area->nLen);
	position += area->nLen;
	return 0;
}

// The size of the driver's memory, and the oldest version whose states it takes.
static size_t measure(INT32 *version)
{
	INT32 oldest = 0;
	position = 0;
	BurnAcb = count_area;
	BurnAreaScan(ACB_FULLSCAN | ACB_READ, &oldest);
	*version = oldest;
	return position;
}

static void put_word(std::string &file, size_t offset, INT32 value)
{
	memcpy(&file[offset], &value, 4);
}

static INT32 word_at(const std::string &file, size_t offset)
{
	INT32 value;
	memcpy(&value, file.data() + offset, 4);
	return value;
}

bool state_write(std::string &file)
{
	INT32 version;
	const size_t size = measure(&version);
	if (!size)
		return false;
	memory.clear();
	memory.reserve(size);
	BurnAcb = copy_out;
	BurnAreaScan(ACB_FULLSCAN | ACB_READ, NULL);

	uLongf packed_bytes = compressBound(memory.size());
	std::vector<Bytef> packed(packed_bytes);
	if (compress(&packed[0], &packed_bytes, (const Bytef *)memory.data(), memory.size()) != Z_OK)
		return false;

	file.assign(HEADER_BYTES, '\0');
	memcpy(&file[0], "FB1 ", 4);
	memcpy(&file[OFFSET_CHUNK], "FS1 ", 4);
	put_word(file, OFFSET_CHUNK_BYTES, (INT32)((packed_bytes + 0x43) & ~3));
	put_word(file, OFFSET_VERSION, nBurnVer);
	put_word(file, OFFSET_NVRAM_VERSION, version);
	put_word(file, OFFSET_ALL_VERSION, version);
	put_word(file, OFFSET_PACKED_BYTES, (INT32)packed_bytes);
	strncpy(&file[OFFSET_GAME], BurnDrvGetTextA(DRV_NAME), GAME_BYTES);
	put_word(file, OFFSET_FRAME, (INT32)nCurrentFrame);
	memcpy(&file[OFFSET_WRITER], WRITER, 4);
	file.append((const char *)&packed[0], packed_bytes);
	file.append((4 - packed_bytes % 4) % 4, '\0');
	return true;
}

// Leaves the file's memory in `memory`, if it is all there and of this game.
static bool unpack(const std::string &file)
{
	if (file.size() < HEADER_BYTES || file.compare(0, 4, "FB1 ") != 0 || file.compare(OFFSET_CHUNK, 4, "FS1 ") != 0)
		return false;
	char game[GAME_BYTES + 1] = "";
	memcpy(game, file.data() + OFFSET_GAME, GAME_BYTES);
	if (strcmp(game, BurnDrvGetTextA(DRV_NAME)) != 0)
		return false;
	INT32 version;
	const size_t size = measure(&version);
	const INT32 packed_bytes = word_at(file, OFFSET_PACKED_BYTES);
	if (!size || packed_bytes <= 0 || (size_t)packed_bytes > file.size() - HEADER_BYTES
			|| nBurnVer < word_at(file, OFFSET_ALL_VERSION) || word_at(file, OFFSET_VERSION) < version)
		return false;
	// One byte more, to tell a file with more memory than the driver's.
	memory.assign(size + 1, '\0');
	uLongf unpacked = memory.size();
	if (uncompress((Bytef *)&memory[0], &unpacked, (const Bytef *)file.data() + HEADER_BYTES, packed_bytes) != Z_OK
			|| unpacked != size)
		return false;
	memory.resize(size);
	return true;
}

bool state_fits(const std::string &file)
{
	return unpack(file);
}

bool state_read(const std::string &file)
{
	if (!unpack(file))
		return false;
	position = 0;
	BurnAcb = copy_in;
	BurnAreaScan(ACB_FULLSCAN | ACB_WRITE, NULL);
	nCurrentFrame = (UINT32)word_at(file, OFFSET_FRAME);
	BurnRecalcPal();
	return true;
}

bool state_offered()
{
	INT32 version;
	const char *name = BurnDrvGetTextA(DRV_NAME);
	for (size_t i = 0; UNSUPPORTED[i]; i++)
		if (strcmp(name, UNSUPPORTED[i]) == 0)
			return false;
	return measure(&version) != 0;
}
