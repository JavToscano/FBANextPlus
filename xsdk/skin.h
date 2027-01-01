#ifndef FBA_SKIN_H
#define FBA_SKIN_H

// Draws with FBANext's images and fonts into a screen of R5G6B5 pixels. Positions are the skin's own, in pixels.

enum {
	SKIN_WIDTH = 1280,
	SKIN_HEIGHT = 720,
	// The size of what's drawn for each, in points, as the skin gives them.
	FONT_LIST = 0,	// 18
	FONT_INFO,	// 14, narrowed
	FONT_LABEL,	// 12
	FONT_SMALL,	// 10
	FONT_TITLE,	// 18, in the logo's font
	FONTS,
	IMAGE_HOVER = 0,
	IMAGE_A,
	IMAGE_BACK,
	IMAGE_LEFT_BUMPER,
	IMAGE_RIGHT_BUMPER,
	IMAGE_NO_TITLE,
	IMAGES,
};

enum SkinAlign {
	ALIGN_LEFT,
	ALIGN_CENTRE,
	ALIGN_RIGHT,
};

void skin_open();
// Starts a screen afresh, with the background.
void skin_clear(UINT16 *screen);
void skin_image(UINT16 *screen, INT32 image, INT32 x, INT32 y);
// One line, over its shadow, from x to x + width; what doesn't fit ends in an ellipsis. Colours are 0xRRGGBB.
void skin_text(UINT16 *screen, INT32 font, INT32 x, INT32 y, INT32 width, SkinAlign align, UINT32 color, const char *text);
// A rectangle, at an opacity of 0 to 255.
void skin_fill(UINT16 *screen, INT32 x, INT32 y, INT32 width, INT32 height, UINT32 color, UINT32 opacity);

#endif
