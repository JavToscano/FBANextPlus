// Runs one game: the one named in game.txt beside the .xex, or else Street Fighter II. Pressing both sticks in ends it.
#include <time.h>

#include "burnint.h"
#include "input.h"
#include "roms.h"
#include "sound.h"
#include "video.h"

extern "C" {
#include "xsdk/log.h"
}

enum {
	// How often the speed on screen, and in the log, is worked out.
	SCREEN_FRAMES = 30,
	// Images a second, in hundredths, as the core counts them.
	DISPLAY_RATE = 6000,
	SLOWEST_RATE = 2000,
	// Games this close to the display's rate show an image on every refresh, for smoothness.
	RATE_MARGIN = 50,
	LOG_FRAMES = 600,
};

// Time spent, in microseconds, since it was last reported.
struct Timing {
	UINT32 frames;
	UINT64 began;
	UINT64 core;
	UINT64 slowest;
};

static UINT64 now_us()
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (UINT64)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

static void add_frame(Timing *timing, UINT64 core)
{
	timing->frames++;
	timing->core += core;
	if (core > timing->slowest)
		timing->slowest = core;
}

static void describe(const Timing *timing, UINT64 now, char *text, size_t size)
{
	snprintf(text, size, "%.1f fps, core %.2f ms, slowest %.2f ms",
		timing->frames * 1000000.0 / (double)(now - timing->began), timing->core / 1000.0 / timing->frames,
		timing->slowest / 1000.0);
}

static void restart(Timing *timing, UINT64 now)
{
	memset(timing, 0, sizeof *timing);
	timing->began = now;
}

static UINT32 __cdecl color_r5g6b5(INT32 r, INT32 g, INT32 b, INT32)
{
	return ((r << 8) & 0xF800) | ((g << 3) & 0x07E0) | ((b >> 3) & 0x001F);
}

static void read_game_name(char *name, size_t size)
{
	snprintf(name, size, "sf2");
	FILE *file = fopen("game:\\game.txt", "r");
	if (!file)
		return;
	char line[64];
	if (fgets(line, sizeof line, file)) {
		line[strcspn(line, " \t\r\n")] = '\0';
		if (line[0])
			snprintf(name, size, "%s", line);
	}
	fclose(file);
}

static bool select_game(const char *name)
{
	for (nBurnDrvActive = 0; nBurnDrvActive < nBurnDrvCount; nBurnDrvActive++)
		if (strcmp(BurnDrvGetTextA(DRV_NAME), name) == 0)
			return true;
	nBurnDrvActive = 0;
	return false;
}

// The sound a game makes for each image, by its own rate.
static INT32 samples_per_image()
{
	return (SOUND_RATE * 100 + nBurnFPS / 2) / nBurnFPS;
}

static bool is_steady()
{
	return abs(nBurnFPS - DISPLAY_RATE) <= RATE_MARGIN;
}

static void run(UINT16 *pixels)
{
	static INT16 sound[SOUND_RATE * 100 / SLOWEST_RATE * 2];
	// Images due since the last refresh: a slower game's stays for another refresh now and then, to keep its speed.
	const double images_per_refresh = is_steady() ? 1.0 : (double)nBurnFPS / DISPLAY_RATE;
	double due = 0.0;
	char text[128] = "";
	Timing screen;
	Timing log;
	restart(&screen, now_us());
	restart(&log, now_us());
	while (input_read()) {
		for (due += images_per_refresh; due >= 1.0; due -= 1.0) {
			const UINT64 start = now_us();
			pBurnDraw = (UINT8 *)pixels;
			pBurnSoundOut = sound;
			BurnDrvFrame();
			const UINT64 core = now_us() - start;
			sound_play(sound);
			add_frame(&screen, core);
			add_frame(&log, core);
		}
		if (!video_show(pixels, text))
			return;

		const UINT64 now = now_us();
		if (screen.frames >= SCREEN_FRAMES) {
			describe(&screen, now, text, sizeof text);
			restart(&screen, now);
		}
		if (log.frames >= LOG_FRAMES) {
			char line[128];
			describe(&log, now, line, sizeof line);
			xsdk_log_write("speed: %s, %u refreshes missed, %u sound gaps", line,
				(unsigned)video_missed(), (unsigned)sound_gaps());
			restart(&log, now);
		}
	}
}

// A driver gives its rate only as it starts, and some size their sound by it then, so those with another than the
// display's start twice. The caller ends the game, whatever this returns.
static INT32 start_game()
{
	nBurnFPS = DISPLAY_RATE;
	nBurnSoundLen = samples_per_image();
	// Some drivers read their DIP switches as they start.
	input_open();
	INT32 status = BurnDrvInit();
	if (status == 0 && nBurnFPS != DISPLAY_RATE) {
		if (nBurnFPS < SLOWEST_RATE) {
			xsdk_log_write("game: its rate, %d, is too slow", (int)nBurnFPS);
			return 1;
		}
		nBurnSoundLen = samples_per_image();
		BurnDrvExit();
		input_open();
		status = BurnDrvInit();
	}
	if (status == 0 && roms_unread() > 0) {
		xsdk_log_write("game: %u of its ROMs couldn't be read", (unsigned)roms_unread());
		return 1;
	}
	return status;
}

static bool play()
{
	INT32 width, height, aspect_x, aspect_y;
	BurnDrvGetFullSize(&width, &height);
	BurnDrvGetAspect(&aspect_x, &aspect_y);
	xsdk_log_write("game: %dx%d, shape %d:%d, flags 0x%X", (int)width, (int)height, (int)aspect_x, (int)aspect_y,
		(unsigned)BurnDrvGetFlags());

	BurnHighCol = color_r5g6b5;
	nBurnBpp = 2;
	nBurnPitch = width * nBurnBpp;
	nBurnSoundRate = SOUND_RATE;
	nFMInterpolation = 3;	// music chips run at their own rate, then are resampled: at ours, 1941's crackles
	nBurnLayer = 0xFF;
	nSpriteEnable = 0xFF;
	UINT16 *pixels = (UINT16 *)calloc(width * height, sizeof(UINT16));
	if (!pixels) {
		xsdk_log_write("game: no memory for its image");
		return false;
	}

	const UINT64 start = now_us();
	const INT32 status = start_game();
	xsdk_log_write("game: started with status %d in %u ms, at %.2f images a second", (int)status,
		(unsigned)((now_us() - start) / 1000), nBurnFPS / 100.0);
	bool played = false;
	if (status == 0) {
		input_open();
		BurnRecalcPal();
		VideoImage image;
		image.width = width;
		image.height = height;
		image.aspect_x = aspect_x;
		image.aspect_y = aspect_y;
		image.vertical = (BurnDrvGetFlags() & BDF_ORIENTATION_VERTICAL) != 0;
		image.flipped = (BurnDrvGetFlags() & BDF_ORIENTATION_FLIPPED) != 0;
		if (video_open(&image)) {
			// Without sound, the game still runs.
			sound_open(nBurnSoundLen, is_steady() ? (INT32)SOUND_REFRESH_SAMPLES : nBurnSoundLen);
			run(pixels);
			sound_close();
			video_close();
			played = true;
		}
	}
	BurnDrvExit();
	free(pixels);
	return played;
}

int main()
{
	BurnLibInit();
	char name[64];
	read_game_name(name, sizeof name);
	bool played = false;
	if (!select_game(name)) {
		xsdk_log_write("game: the core has none called %s", name);
	} else {
		xsdk_log_write("game: %s, %s", name, BurnDrvGetTextA(DRV_FULLNAME));
		if (roms_open())
			played = play();
		roms_close();
	}
	BurnLibExit();
	return played ? 0 : 1;
}
