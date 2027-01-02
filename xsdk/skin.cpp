// The menu's drawing, in software, with the fonts make_skin.py bakes.
#include <math.h>

#include "burnint.h"
#include "skin.h"

extern "C" const UINT8 skin_data[];

enum {
	FIRST_CHARACTER = 32,
	LAST_CHARACTER = 126,
	// Then Latin-1's, from a no-break space on.
	FIRST_LATIN = 160,
	LAST_LATIN = 255,
	ASCII_CHARACTERS = LAST_CHARACTER - FIRST_CHARACTER + 1,
	CHARACTERS = ASCII_CHARACTERS + LAST_LATIN - FIRST_LATIN + 1,
	ADVANCE_PARTS = 16,
};

struct Glyph {
	INT16 left;
	INT16 top;	// from the baseline, down
	INT16 width;
	INT16 height;
	INT16 advance;	// in 16ths of a pixel
	INT16 unused;
};

struct Font {
	INT32 capital;	// how tall capitals are, to centre text by
	const Glyph *glyphs[CHARACTERS];	// each one's coverage follows it
};

struct Image {
	INT32 width;
	INT32 height;
	const UINT8 *pixels;	// alpha, red, green, blue
};

static Image images[IMAGES];
static Font fonts[FONTS];

void skin_open()
{
	const UINT8 *at = skin_data;
	for (INT32 i = 0; i < IMAGES; i++) {
		const UINT16 *size = (const UINT16 *)at;
		images[i].width = size[0];
		images[i].height = size[1];
		images[i].pixels = at + 4;
		at += 4 + size[0] * size[1] * 4;
	}
	for (INT32 f = 0; f < FONTS; f++) {
		at += 4;
		for (INT32 c = 0; c < CHARACTERS; c++) {
			const Glyph *glyph = (const Glyph *)at;
			fonts[f].glyphs[c] = glyph;
			at += sizeof *glyph + ((glyph->width * glyph->height + 1) & ~1);
		}
		fonts[f].capital = -fonts[f].glyphs['H' - FIRST_CHARACTER]->top;
	}
}

static inline UINT16 pack(UINT32 color)
{
	return (UINT16)(((color >> 8) & 0xF800) | ((color >> 5) & 0x07E0) | ((color >> 3) & 0x001F));
}

static inline void blend(UINT16 *pixel, UINT32 color, UINT32 opacity)
{
	if (opacity >= 255) {
		*pixel = pack(color);
		return;
	}
	const UINT32 under = *pixel;
	const UINT32 rest = 255 - opacity;
	const UINT32 r = (((color >> 19) & 31) * opacity + (under >> 11) * rest + 127) / 255;
	const UINT32 g = (((color >> 10) & 63) * opacity + ((under >> 5) & 63) * rest + 127) / 255;
	const UINT32 b = (((color >> 3) & 31) * opacity + (under & 31) * rest + 127) / 255;
	*pixel = (UINT16)(r << 11 | g << 5 | b);
}

static bool on_screen(INT32 x, INT32 y)
{
	return x >= 0 && x < SKIN_WIDTH && y >= 0 && y < SKIN_HEIGHT;
}

void skin_fill(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, UINT32 color, UINT32 opacity)
{
	const INT32 left = x < 0 ? 0 : x;
	const INT32 top = y < 0 ? 0 : y;
	const INT32 right = x + width > SKIN_WIDTH ? SKIN_WIDTH : x + width;
	const INT32 bottom = y + height > SKIN_HEIGHT ? SKIN_HEIGHT : y + height;
	const UINT16 solid = pack(color);
	for (INT32 down = top; down < bottom; down++) {
		UINT16 *pixel = screen + down * SKIN_WIDTH + left;
		if (opacity >= 255)
			for (INT32 across = left; across < right; across++)
				*pixel++ = solid;
		else
			for (INT32 across = left; across < right; across++)
				blend(pixel++, color, opacity);
	}
}

// How much of a pixel, from 0 to 1, a rounded rectangle covers. Only its corners are partly covered.
static float cover(INT32 x, INT32 y, INT32 width, INT32 height, INT32 radius)
{
	if (x < 0 || y < 0 || x >= width || y >= height)
		return 0.0f;
	const float dx = x < radius ? radius - x - 0.5f : x >= width - radius ? x + 0.5f - (width - radius) : 0.0f;
	const float dy = y < radius ? radius - y - 0.5f : y >= height - radius ? y + 0.5f - (height - radius) : 0.0f;
	if (dx <= 0.0f || dy <= 0.0f)
		return 1.0f;
	const float inside = radius - sqrtf(dx * dx + dy * dy) + 0.5f;
	return inside < 0.0f ? 0.0f : inside > 1.0f ? 1.0f : inside;
}

// Draws a rounded rectangle's border, and its inside if fill isn't NULL.
static void rounded(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 radius, const UINT32 *fill,
	UINT32 edge, INT32 border, UINT32 opacity)
{
	const INT32 inner = radius > border ? radius - border : 0;
	const INT32 corner = radius > border ? radius : border;
	for (INT32 down = 0; down < height; down++) {
		// Away from the corners, a row is its two sides and what's between them.
		const bool straight = down >= corner && down < height - corner;
		for (INT32 across = 0; across < width; across++) {
			if (straight && across == border && width > 2 * border) {
				if (fill)
					skin_fill(screen, x + border, y + down, width - 2 * border, 1, *fill, opacity);
				across = width - border - 1;
				continue;
			}
			if (!on_screen(x + across, y + down))
				continue;
			const float all = cover(across, down, width, height, radius);
			if (all <= 0.0f)
				continue;
			const float within = cover(across - border, down - border, width - 2 * border, height - 2 * border, inner);
			UINT16 *pixel = screen + (y + down) * SKIN_WIDTH + x + across;
			if (fill && within > 0.0f)
				blend(pixel, *fill, (UINT32)(within * opacity));
			if (all > within)
				blend(pixel, edge, (UINT32)((all - within) * opacity));
		}
	}
}

void skin_box(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 radius, UINT32 fill, UINT32 edge,
	INT32 border)
{
	rounded(screen, x, y, width, height, radius, &fill, edge, border, 255);
}

void skin_ring(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 radius, UINT32 color, INT32 border,
	UINT32 opacity)
{
	rounded(screen, x, y, width, height, radius, NULL, color, border, opacity);
}

void skin_picture(UINT16 *screen, INT32 x, INT32 y, const UINT16 *pixels, INT32 width, INT32 height)
{
	if (x < 0 || y < 0 || x + width > SKIN_WIDTH || y + height > SKIN_HEIGHT)
		return;
	for (INT32 down = 0; down < height; down++)
		memcpy(&screen[(y + down) * SKIN_WIDTH + x], &pixels[down * width], width * sizeof *pixels);
}

// One row of a shape with cut corners: how far in from its sides it starts.
static INT32 inset(INT32 row, INT32 height, INT32 cut)
{
	const INT32 from_end = row < height - 1 - row ? row : height - 1 - row;
	return from_end < cut ? cut - from_end : 0;
}

void skin_chamfer(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 cut, UINT32 fill, UINT32 edge,
	INT32 border)
{
	for (INT32 row = 0; row < height; row++) {
		const INT32 in = inset(row, height, cut);
		skin_fill(screen, x + in, y + row, width - 2 * in, 1, edge);
		// Softens the slopes' steps.
		if (in) {
			skin_fill(screen, x + in - 1, y + row, 1, 1, edge, 110);
			skin_fill(screen, x + width - in, y + row, 1, 1, edge, 110);
		}
		if (row < border || row >= height - border)
			continue;
		const INT32 inner = inset(row - border, height - 2 * border, cut - border / 2) + border;
		const INT32 left = inner > in ? inner : in;
		skin_fill(screen, x + left, y + row, width - 2 * left, 1, fill);
	}
}

INT32 skin_image_width(INT32 image)
{
	return images[image].width;
}

void skin_image(UINT16 *screen, INT32 image, INT32 x, INT32 y)
{
	const Image *from = &images[image];
	const UINT8 *pixel = from->pixels;
	for (INT32 down = y; down < y + from->height; down++)
		for (INT32 across = x; across < x + from->width; across++, pixel += 4)
			if (pixel[0] && on_screen(across, down))
				blend(&screen[down * SKIN_WIDTH + across],
					(UINT32)pixel[1] << 16 | (UINT32)pixel[2] << 8 | pixel[3], pixel[0]);
}

// The next character of UTF-8 text. One outside Latin-1, or a byte out of place, is a question mark.
static const Glyph *next_glyph(INT32 font, const char **text)
{
	const UINT8 *at = (const UINT8 *)*text;
	UINT32 code = *at++;
	if (code >= 0x80) {
		code = (code == 0xC2 || code == 0xC3) && (*at & 0xC0) == 0x80 ? (code & 3) << 6 | (*at & 0x3F) : '?';
		while ((*at & 0xC0) == 0x80)
			at++;
	}
	*text = (const char *)at;
	INT32 index = '?' - FIRST_CHARACTER;
	if (code >= FIRST_CHARACTER && code <= LAST_CHARACTER)
		index = code - FIRST_CHARACTER;
	else if (code >= FIRST_LATIN && code <= LAST_LATIN)
		index = ASCII_CHARACTERS + code - FIRST_LATIN;
	return fonts[font].glyphs[index];
}

static INT32 parts_of(INT32 font, const char *text)
{
	INT32 parts = 0;
	while (*text)
		parts += next_glyph(font, &text)->advance;
	return parts;
}

INT32 skin_measure(INT32 font, const char *text)
{
	return parts_of(font, text) / ADVANCE_PARTS;
}

INT32 skin_text(UINT16 *screen, INT32 font, INT32 x, INT32 middle, INT32 width, SkinAlign align, UINT32 color,
	const char *text)
{
	char line[256];
	snprintf(line, sizeof line, "%s", text);
	size_t length = strlen(line);
	INT32 parts = parts_of(font, line);
	if (parts > width * ADVANCE_PARTS) {
		const INT32 dots = parts_of(font, "...");
		if (length > sizeof line - 4)
			length = sizeof line - 4;
		do {
			// Not between a character's bytes.
			while (length && (line[length] & 0xC0) == 0x80)
				length--;
			line[length] = '\0';
			parts = parts_of(font, line) + dots;
		} while (parts > width * ADVANCE_PARTS && length-- > 0);
		strcat(line, "...");
	}
	INT32 start = x * ADVANCE_PARTS;
	if (align != ALIGN_LEFT)
		start += (width * ADVANCE_PARTS - parts) / (align == ALIGN_CENTRE ? 2 : 1);
	const INT32 baseline = middle + (fonts[font].capital + 1) / 2;
	for (const char *c = line; *c;) {
		const Glyph *glyph = next_glyph(font, &c);
		const UINT8 *coverage = (const UINT8 *)(glyph + 1);
		const INT32 left = start / ADVANCE_PARTS + glyph->left;
		const INT32 top = baseline + glyph->top;
		for (INT32 down = top; down < top + glyph->height; down++)
			for (INT32 across = left; across < left + glyph->width; across++, coverage++)
				if (*coverage && on_screen(across, down))
					blend(&screen[down * SKIN_WIDTH + across], color, *coverage);
		start += glyph->advance;
	}
	return parts / ADVANCE_PARTS;
}
