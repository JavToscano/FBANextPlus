// The pictures of each game: small .png files.
#include "burnint.h"
#include "png.h"
#include "zlib.h"

enum {
	MAX_SIDE = 1024,
	MAX_FILE_BYTES = 4 * 1024 * 1024,
	SIGNATURE_BYTES = 8,
	// A chunk's length and name before its data, and its check after.
	CHUNK_START = 8,
	CHUNK_BYTES = 12,
	HEADER_BYTES = 13,
	GREY = 0,
	COLOR = 2,
	PALETTE = 3,
	GREY_ALPHA = 4,
	COLOR_ALPHA = 6,
};

struct Png {
	UINT32 width;
	UINT32 height;
	UINT32 depth;
	UINT32 type;
	UINT32 row_bytes;	// without the filter's
	UINT8 palette[256][3];
	UINT8 *rows;	// each a filter byte, then its pixels
};

static UINT32 read_32(const UINT8 *at)
{
	return (UINT32)at[0] << 24 | at[1] << 16 | at[2] << 8 | at[3];
}

static UINT8 *read_file(const char *path, UINT32 *size)
{
	FILE *file = fopen(path, "rb");
	if (!file)
		return NULL;
	UINT8 *data = NULL;
	fseek(file, 0, SEEK_END);
	const long length = ftell(file);
	rewind(file);
	if (length > 0 && length <= MAX_FILE_BYTES)
		data = (UINT8 *)malloc(length);
	if (data && fread(data, 1, length, file) != (size_t)length) {
		free(data);
		data = NULL;
	}
	fclose(file);
	*size = (UINT32)length;
	return data;
}

static UINT32 channels(const Png *png)
{
	switch (png->type) {
		case COLOR: return 3;
		case COLOR_ALPHA: return 4;
		case GREY_ALPHA: return 2;
	}
	return 1;
}

static bool read_header(Png *png, const UINT8 *header)
{
	png->width = read_32(header);
	png->height = read_32(header + 4);
	png->depth = header[8];
	png->type = header[9];
	const bool small = (png->type == GREY || png->type == PALETTE)
		&& (png->depth == 1 || png->depth == 2 || png->depth == 4);
	const bool known = png->type == GREY || png->type == COLOR || png->type == PALETTE || png->type == GREY_ALPHA
		|| png->type == COLOR_ALPHA;
	png->row_bytes = (png->width * channels(png) * png->depth + 7) / 8;
	return known && (png->depth == 8 || small) && header[12] == 0 && png->width && png->height
		&& png->width <= MAX_SIDE && png->height <= MAX_SIDE;
}

static UINT8 paeth(INT32 left, INT32 up, INT32 corner)
{
	const INT32 a = abs(up - corner);
	const INT32 b = abs(left - corner);
	const INT32 c = abs(left + up - 2 * corner);
	return (UINT8)(a <= b && a <= c ? left : b <= c ? up : corner);
}

static bool undo_filters(Png *png)
{
	const UINT32 step = (channels(png) * png->depth + 7) / 8;
	const UINT32 stride = png->row_bytes + 1;
	for (UINT32 y = 0; y < png->height; y++) {
		UINT8 *row = png->rows + y * stride;
		const UINT8 filter = *row++;
		if (filter > 4)
			return false;
		for (UINT32 i = 0; i < png->row_bytes; i++) {
			const UINT8 left = i >= step ? row[i - step] : 0;
			const UINT8 up = y ? row[(INT32)i - (INT32)stride] : 0;
			const UINT8 corner = y && i >= step ? row[(INT32)i - (INT32)stride - (INT32)step] : 0;
			switch (filter) {
				case 1: row[i] += left; break;
				case 2: row[i] += up; break;
				case 3: row[i] += (left + up) / 2; break;
				case 4: row[i] += paeth(left, up, corner); break;
			}
		}
	}
	return true;
}

// Gathers the chunks, in place, and unpacks them.
static bool unpack(Png *png, UINT8 *data, UINT32 size)
{
	static const UINT8 signature[SIGNATURE_BYTES] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	if (size < SIGNATURE_BYTES || memcmp(data, signature, SIGNATURE_BYTES) != 0)
		return false;
	UINT8 *packed = data;
	UINT32 packed_bytes = 0;
	bool has_header = false;
	for (UINT32 at = SIGNATURE_BYTES; size - at >= CHUNK_BYTES;) {
		const UINT32 length = read_32(data + at);
		if (length > size - at - CHUNK_BYTES)
			return false;
		const UINT8 *name = data + at + 4;
		UINT8 *body = data + at + CHUNK_START;
		if (memcmp(name, "IHDR", 4) == 0) {
			if (length < HEADER_BYTES || !read_header(png, body))
				return false;
			has_header = true;
		} else if (memcmp(name, "PLTE", 4) == 0) {
			memcpy(png->palette, body, length < sizeof png->palette ? length : sizeof png->palette);
		} else if (memcmp(name, "IDAT", 4) == 0) {
			memmove(packed + packed_bytes, body, length);
			packed_bytes += length;
		}
		at += length + CHUNK_BYTES;
	}
	if (!has_header)
		return false;
	uLongf bytes = (png->row_bytes + 1) * png->height;
	const uLongf expected = bytes;
	png->rows = (UINT8 *)malloc(bytes);
	return png->rows && uncompress(png->rows, &bytes, packed, packed_bytes) == Z_OK && bytes == expected
		&& undo_filters(png);
}

static void read_pixel(const Png *png, UINT32 x, UINT32 y, UINT32 *color)
{
	const UINT8 *row = png->rows + y * (png->row_bytes + 1) + 1;
	if (png->type == COLOR || png->type == COLOR_ALPHA) {
		const UINT8 *pixel = row + x * channels(png);
		for (UINT32 c = 0; c < 3; c++)
			color[c] = pixel[c];
		return;
	}
	UINT32 value;
	if (png->depth == 8) {
		value = row[x * channels(png)];
	} else {
		const UINT32 bit = x * png->depth;
		const UINT32 most = (1 << png->depth) - 1;
		value = (row[bit / 8] >> (8 - png->depth - bit % 8)) & most;
		if (png->type == GREY)
			value = value * 255 / most;
	}
	for (UINT32 c = 0; c < 3; c++)
		color[c] = png->type == PALETTE ? png->palette[value][c] : value;
}

// Each pixel is the average of a few samples spread over what it covers.
static void fit(const Png *png, UINT16 *pixels, UINT32 width, UINT32 height)
{
	enum { SAMPLES = 3 };
	for (UINT32 y = 0; y < height; y++) {
		for (UINT32 x = 0; x < width; x++) {
			UINT32 sum[3] = { 0, 0, 0 };
			for (UINT32 s = 0; s < SAMPLES * SAMPLES; s++) {
				UINT32 color[3];
				read_pixel(png, (x * 2 * SAMPLES + 2 * (s % SAMPLES) + 1) * png->width / (width * 2 * SAMPLES),
					(y * 2 * SAMPLES + 2 * (s / SAMPLES) + 1) * png->height / (height * 2 * SAMPLES), color);
				for (UINT32 c = 0; c < 3; c++)
					sum[c] += color[c];
			}
			for (UINT32 c = 0; c < 3; c++)
				sum[c] /= SAMPLES * SAMPLES;
			*pixels++ = (UINT16)((sum[0] >> 3) << 11 | (sum[1] >> 2) << 5 | sum[2] >> 3);
		}
	}
}

bool png_read(const char *path, UINT16 *pixels, UINT32 width, UINT32 height)
{
	UINT32 size = 0;
	UINT8 *data = read_file(path, &size);
	if (!data)
		return false;
	static Png png;
	memset(&png, 0, sizeof png);
	const bool read = unpack(&png, data, size);
	if (read)
		fit(&png, pixels, width, height);
	free(png.rows);
	free(data);
	return read;
}
