#ifndef FBA_VIDEO_H
#define FBA_VIDEO_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	VIDEO_CABINET,	// as large as fits in the cabinet's shape
	VIDEO_STRETCHED,	// the whole screen
	VIDEO_WHOLE_PIXELS,	// each of the image's a whole number of the screen's
	VIDEO_SIZES,
} VideoSize;

typedef enum {
	VIDEO_SMOOTH,
	VIDEO_SHARP,
	VIDEO_ADVMAME,	// Scale2x: slopes and curves smoother, without blurring
	VIDEO_FILTERS,
} VideoFilter;

typedef struct {
	// The image the core draws, in R5G6B5.
	uint32_t width;
	uint32_t height;
	// The shape of the cabinet's screen, as the player sees it.
	uint32_t aspect_x;
	uint32_t aspect_y;
	// The image lies on its side, its top to the left of the screen; then, upside down.
	bool vertical;
	bool flipped;
	// How it's shown.
	VideoFilter filter;
	// How strong the scanlines are, as a percentage; 0 is none.
	uint32_t scanlines;
	VideoSize size;
} VideoImage;

// Opens the GPU and a 720p display. What goes wrong is logged.
bool video_open(const VideoImage *image);
// For a static image given to video_show. Off a 16-byte boundary, copying a 720p one took the console 300 ms instead
// of 4. Memory from malloc is aligned already.
#define VIDEO_ALIGNED __attribute__((aligned(128)))
// Shows one image. Waits for the display, which sets the game's pace.
bool video_show(const uint16_t *pixels);
// The time the last video_show took, without its wait for the display.
uint32_t video_work_us(void);
// Refreshes that had no new image to show.
uint32_t video_missed(void);
void video_close(void);

#ifdef __cplusplus
}
#endif

#endif
