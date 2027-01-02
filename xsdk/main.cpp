// Shows the list of games and runs those picked from it. Pressing both sticks in ends a game, and then the program.
#include <time.h>

#include "burnint.h"
#include "input.h"
#include "lang.h"
#include "menu.h"
#include "menu_sound.h"
#include "roms.h"
#include "skin.h"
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
			// Games without emulated sound never write it, and what's left from another would buzz.
			memset(sound, 0, nBurnSoundLen * 2 * sizeof *sound);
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

enum Start {
	STARTED,
	FAILED,		// the driver gave up: BurnDrvInitFailed ends it
	REFUSED,	// it started, but isn't run: BurnDrvExit ends it
};

// A driver gives its rate only as it starts, and some size their sound by it then, so those with another than the
// display's start twice.
static Start start_game()
{
	nBurnFPS = DISPLAY_RATE;
	nBurnSoundLen = samples_per_image();
	// Some drivers read their DIP switches as they start.
	input_open();
	INT32 status = BurnDrvInit();
	if (status == 0 && nBurnFPS != DISPLAY_RATE) {
		if (nBurnFPS < SLOWEST_RATE) {
			xsdk_log_write("game: its rate, %d, is too slow", (int)nBurnFPS);
			return REFUSED;
		}
		nBurnSoundLen = samples_per_image();
		BurnDrvExit();
		input_open();
		status = BurnDrvInit();
	}
	if (status == 0 && roms_unread() > 0) {
		xsdk_log_write("game: %u of its ROMs couldn't be read", (unsigned)roms_unread());
		return status == 0 ? REFUSED : FAILED;
	}
	return status == 0 ? STARTED : FAILED;
}

static bool open_menu_display()
{
	VideoImage image;
	memset(&image, 0, sizeof image);
	image.width = SKIN_WIDTH;
	image.height = SKIN_HEIGHT;
	image.aspect_x = 16;
	image.aspect_y = 9;
	return video_open(&image);
}

// Runs the active driver. The menu stays on the display until the game has started, and is back on it afterwards, unless
// the display fails. What kept the game from starting goes in problem.
static bool play(char *problem, size_t size)
{
	INT32 width, height, aspect_x, aspect_y;
	BurnDrvGetFullSize(&width, &height);
	BurnDrvGetAspect(&aspect_x, &aspect_y);
	xsdk_log_write("game: %s, %s, %dx%d, shape %d:%d, flags 0x%X", BurnDrvGetTextA(DRV_NAME),
		BurnDrvGetTextA(DRV_FULLNAME), (int)width, (int)height, (int)aspect_x, (int)aspect_y,
		(unsigned)BurnDrvGetFlags());
	if (!roms_open()) {
		snprintf(problem, size, "%s", roms_problem());
		return true;
	}

	BurnHighCol = color_r5g6b5;
	nBurnBpp = 2;
	nBurnPitch = width * nBurnBpp;
	nBurnSoundRate = SOUND_RATE;
	nFMInterpolation = 3;	// music chips run at their own rate, then are resampled: at ours, 1941's crackles
	nBurnLayer = 0xFF;
	nSpriteEnable = 0xFF;
	UINT16 *pixels = (UINT16 *)calloc(width * height, sizeof(UINT16));
	if (!pixels) {
		snprintf(problem, size, "%s", tr("There isn't enough memory"));
		return true;
	}

	const UINT64 start = now_us();
	const Start status = start_game();
	xsdk_log_write("game: started with status %d in %u ms, at %.2f images a second", (int)status,
		(unsigned)((now_us() - start) / 1000), nBurnFPS / 100.0);
	bool has_display = true;
	if (status == STARTED) {
		input_open();
		BurnRecalcPal();
		VideoImage image;
		image.width = width;
		image.height = height;
		image.aspect_x = aspect_x;
		image.aspect_y = aspect_y;
		image.vertical = (BurnDrvGetFlags() & BDF_ORIENTATION_VERTICAL) != 0;
		image.flipped = (BurnDrvGetFlags() & BDF_ORIENTATION_FLIPPED) != 0;
		video_close();
		has_display = video_open(&image);
		if (has_display) {
			menu_sound_close();
			// Without sound, the game still runs.
			sound_open(nBurnSoundLen, is_steady() ? (INT32)SOUND_REFRESH_SAMPLES : nBurnSoundLen);
			run(pixels);
			sound_close();
			menu_sound_open();
			video_close();
			has_display = open_menu_display();
		}
	} else {
		snprintf(problem, size, "%s", roms_problem()[0] ? roms_problem() : tr("The emulator couldn't start it"));
	}
	if (status == FAILED)
		BurnDrvInitFailed();
	else
		BurnDrvExit();
	free(pixels);
	return has_display;
}

int main()
{
	xsdk_log_write("FBANextPlus " FBANEXTPLUS_VERSION);
	BurnLibInit();
	menu_open();
	bool has_display = open_menu_display();
	menu_sound_open();
	while (has_display && menu_choose()) {
		bool again = true;
		while (has_display && again) {
			char problem[128] = "";
			menu_show_loading();
			roms_on_progress(menu_loading_progress);
			has_display = play(problem, sizeof problem);
			roms_on_progress(NULL);
			again = false;
			if (has_display && problem[0]) {
				xsdk_log_write("game: %s", problem);
				again = menu_show_problem(problem);
			}
			roms_close();
		}
	}
	menu_sound_close();
	if (has_display)
		video_close();
	BurnLibExit();
	return has_display ? 0 : 1;
}
