#ifndef FBA_SKIN_H
#define FBA_SKIN_H

// Draws the menu's shapes, pictures and text into a screen of R5G6B5 pixels. Colours are 0xRRGGBB, and opacities 0 to 255.

enum {
	SKIN_WIDTH = 1280,
	SKIN_HEIGHT = 720,
	// Inter, by its size in pixels (make_skin.py).
	FONT_LOGO = 0,	// 34, bold
	FONT_TITLE,	// 28, bold
	FONT_HEAD,	// 24, bold
	FONT_ROW,	// 19
	FONT_TEXT,	// 17
	FONT_SMALL,	// 16
	FONTS,
	IMAGE_EMBLEM = 0,
	IMAGE_WORDMARK,
	IMAGES,
};

enum SkinAlign {
	ALIGN_LEFT,
	ALIGN_CENTRE,
	ALIGN_RIGHT,
};

void skin_open();
void skin_fill(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, UINT32 color, UINT32 opacity = 255);
// A rectangle with rounded corners, and a border inside it. A border of 0 leaves none.
void skin_box(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 radius, UINT32 fill, UINT32 edge,
	INT32 border);
// The outline of such a rectangle alone, at an opacity, for the glow around what's chosen.
void skin_ring(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 radius, UINT32 color, INT32 border,
	UINT32 opacity);
void skin_picture(UINT16 *screen, INT32 x, INT32 y, const UINT16 *pixels, INT32 width, INT32 height);
// A rectangle with its corners cut, and a border inside it.
void skin_chamfer(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, INT32 cut, UINT32 fill, UINT32 edge,
	INT32 border);
void skin_image(UINT16 *screen, INT32 image, INT32 x, INT32 y);
INT32 skin_image_width(INT32 image);
INT32 skin_measure(INT32 font, const char *text);
// One line, centred on middle, from x to x + width; what doesn't fit ends in an ellipsis. Returns the width drawn.
INT32 skin_text(UINT16 *screen, INT32 font, INT32 x, INT32 middle, INT32 width, SkinAlign align, UINT32 color,
	const char *text);

#endif
