// FBANext's skin, as make_skin.py packs it.
#include "burnint.h"
#include "skin.h"

extern "C" const UINT8 skin_data[];

enum {
	FIRST_CHARACTER = 32,
	LAST_CHARACTER = 126,
	CHARACTERS = LAST_CHARACTER - FIRST_CHARACTER + 1,
	ADVANCE_PARTS = 16,
};

struct Image {
	INT32 width;
	INT32 height;
	const UINT8 *pixels;	// alpha, red, green, blue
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
	INT32 ascent;
	const Glyph *glyphs[CHARACTERS];	// each one's coverage follows it
};

static Image images[IMAGES];
static Font fonts[FONTS];

void skin_open()
{
	const UINT8 *at = skin_data + SKIN_WIDTH * SKIN_HEIGHT * 2;
	for (INT32 i = 0; i < IMAGES; i++) {
		const UINT16 *size = (const UINT16 *)at;
		images[i].width = size[0];
		images[i].height = size[1];
		images[i].pixels = at + 4;
		at += 4 + size[0] * size[1] * 4;
	}
	for (INT32 f = 0; f < FONTS; f++) {
		fonts[f].ascent = ((const INT16 *)at)[1];
		at += 4;
		for (INT32 c = 0; c < CHARACTERS; c++) {
			const Glyph *glyph = (const Glyph *)at;
			fonts[f].glyphs[c] = glyph;
			at += sizeof *glyph + ((glyph->width * glyph->height + 1) & ~1);
		}
	}
}

void skin_clear(UINT16 *screen)
{
	memcpy(screen, skin_data, SKIN_WIDTH * SKIN_HEIGHT * 2);
}

static inline void blend(UINT16 *pixel, UINT32 r, UINT32 g, UINT32 b, UINT32 opacity)
{
	const UINT32 under = *pixel;
	const UINT32 rest = 255 - opacity;
	r = ((r >> 3) * opacity + (under >> 11) * rest + 127) / 255;
	g = ((g >> 2) * opacity + ((under >> 5) & 63) * rest + 127) / 255;
	b = ((b >> 3) * opacity + (under & 31) * rest + 127) / 255;
	*pixel = (UINT16)(r << 11 | g << 5 | b);
}

static bool on_screen(INT32 x, INT32 y)
{
	return x >= 0 && x < SKIN_WIDTH && y >= 0 && y < SKIN_HEIGHT;
}

void skin_image(UINT16 *screen, INT32 image, INT32 x, INT32 y)
{
	const Image *from = &images[image];
	const UINT8 *pixel = from->pixels;
	for (INT32 down = y; down < y + from->height; down++)
		for (INT32 across = x; across < x + from->width; across++, pixel += 4)
			if (pixel[0] && on_screen(across, down))
				blend(&screen[down * SKIN_WIDTH + across], pixel[1], pixel[2], pixel[3], pixel[0]);
}

void skin_fill(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, UINT32 color, UINT32 opacity)
{
	for (INT32 down = y; down < y + height; down++)
		for (INT32 across = x; across < x + width; across++)
			if (on_screen(across, down))
				blend(&screen[down * SKIN_WIDTH + across], color >> 16, (color >> 8) & 255, color & 255, opacity);
}

static const Glyph *find_glyph(INT32 font, char character)
{
	const UINT8 code = (UINT8)character;
	return fonts[font].glyphs[(code < FIRST_CHARACTER || code > LAST_CHARACTER ? '?' : code) - FIRST_CHARACTER];
}

static INT32 measure(INT32 font, const char *text)
{
	INT32 parts = 0;
	for (; *text; text++)
		parts += find_glyph(font, *text)->advance;
	return parts;
}

static void draw_line(UINT16 *screen, INT32 font, INT32 parts, INT32 baseline, UINT32 color, const char *text)
{
	for (; *text; text++) {
		const Glyph *glyph = find_glyph(font, *text);
		const UINT8 *cover = (const UINT8 *)(glyph + 1);
		const INT32 x = parts / ADVANCE_PARTS + glyph->left;
		const INT32 y = baseline + glyph->top;
		for (INT32 down = y; down < y + glyph->height; down++)
			for (INT32 across = x; across < x + glyph->width; across++, cover++)
				if (*cover && on_screen(across, down))
					blend(&screen[down * SKIN_WIDTH + across], color >> 16, (color >> 8) & 255, color & 255, *cover);
		parts += glyph->advance;
	}
}

void skin_text(UINT16 *screen, INT32 font, INT32 x, INT32 y, INT32 width, SkinAlign align, UINT32 color, const char *text)
{
	char line[256];
	snprintf(line, sizeof line, "%s", text);
	size_t length = strlen(line);
	INT32 parts = measure(font, line);
	if (parts > width * ADVANCE_PARTS) {
		const INT32 dots = measure(font, "...");
		if (length > sizeof line - 4)
			length = sizeof line - 4;
		do {
			line[length] = '\0';
			parts = measure(font, line) + dots;
		} while (parts > width * ADVANCE_PARTS && length-- > 0);
		strcat(line, "...");
	}
	INT32 start = x * ADVANCE_PARTS;
	if (align != ALIGN_LEFT)
		start += (width * ADVANCE_PARTS - parts) / (align == ALIGN_CENTRE ? 2 : 1);
	const INT32 baseline = y + fonts[font].ascent;
	draw_line(screen, font, start + ADVANCE_PARTS, baseline + 1, 0x000000, line);
	draw_line(screen, font, start, baseline, color, line);
}
