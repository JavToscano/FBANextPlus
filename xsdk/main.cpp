// Shows the list of games and runs those picked from it. Pressing both sticks in ends a game, and then the program.
#include <errno.h>
#include <sys/stat.h>
#include <time.h>

#include "burnint.h"
#include "cheats.h"
#include "game_options.h"
#include "update_screen.h"
#include "hiscore.h"
#include "input.h"
#include "lang.h"
#include "menu.h"
#include "menu_sound.h"
#include "roms.h"
#include "skin.h"
#include "sound.h"
#include "states.h"
#include "video.h"

extern "C" {
#include "xsdk/log.h"
}

enum {
	// Images a second, in hundredths, as the core counts them.
	DISPLAY_RATE = 6000,
	SLOWEST_RATE = 2000,
	// Games this close to the display's rate show an image on every refresh, for smoothness.
	RATE_MARGIN = 50,
	LOG_FRAMES = 600,
	// So that the image keeps moving.
	MOST_SKIPPED_IN_A_ROW = 3,
	// A frame not drawn that takes longer than this makes up no time: none is skipped for a while.
	SKIP_HELPS_BELOW_US = 16000,
	FRAMES_WITHOUT_SKIPPING = 600,
};

// A part of each frame's time, in microseconds.
struct Part {
	UINT32 count;
	UINT64 total;
	UINT64 slowest;
};

// Time spent since it was last reported.
struct Timing {
	UINT64 began;
	Part drawn;		// the core's, for frames drawn
	Part skipped;	// and for the rest
	Part show;		// without the wait for the display
	Part sound;
};

static UINT64 now_us()
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (UINT64)now.tv_sec * 1000000 + now.tv_nsec / 1000;
}

static void add_time(Part *part, UINT64 time)
{
	part->count++;
	part->total += time;
	if (time > part->slowest)
		part->slowest = time;
}

static double average_ms(const Part *part)
{
	return part->count ? part->total / 1000.0 / part->count : 0.0;
}

static void restart(Timing *timing, UINT64 now)
{
	memset(timing, 0, sizeof *timing);
	timing->began = now;
}

static void report(Timing *timing)
{
	const UINT64 now = now_us();
	const UINT32 frames = timing->drawn.count + timing->skipped.count;
	if (frames == 0)
		return;
	xsdk_log_write("speed: %.1f fps, core %.2f ms, slowest %.2f ms, %u frames skipped at %.2f ms, slowest %.2f ms",
		frames * 1000000.0 / (double)(now - timing->began), average_ms(&timing->drawn), timing->drawn.slowest / 1000.0,
		(unsigned)timing->skipped.count, average_ms(&timing->skipped), timing->skipped.slowest / 1000.0);
	xsdk_log_write("speed: show %.2f ms, slowest %.2f ms, sound %.2f ms, slowest %.2f ms, %u refreshes missed, "
		"%u sound gaps", average_ms(&timing->show), timing->show.slowest / 1000.0, average_ms(&timing->sound),
		timing->sound.slowest / 1000.0, (unsigned)video_missed(), (unsigned)sound_gaps());
	restart(timing, now);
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

// Runs the started game until a player presses both sticks in. False if the display fails first.
static bool run(UINT16 *pixels)
{
	static INT16 sound[SOUND_RATE * 100 / SLOWEST_RATE * 2];
	// Images due since the last refresh: a slower game's stays for another refresh now and then, to keep its speed.
	const double images_per_refresh = is_steady() ? 1.0 : (double)nBurnFPS / DISPLAY_RATE;
	double due = 0.0;
	Timing log;
	restart(&log, now_us());
	UINT32 skipped_in_a_row = 0;
	UINT32 not_skipping = 0;
	while (input_read()) {
		bool drawn = false;
		bool skipped = false;
		for (due += images_per_refresh; due >= 1.0; due -= 1.0) {
			// Behind, the sound is running out: a frame that isn't drawn takes less time, and is followed at once.
			const bool skip = !not_skipping && skipped_in_a_row < MOST_SKIPPED_IN_A_ROW && sound_is_low();
			if (not_skipping)
				not_skipping--;
			skipped_in_a_row = skip ? skipped_in_a_row + 1 : 0;
			(skip ? skipped : drawn) = true;
			const UINT64 start = now_us();
			pBurnDraw = skip ? NULL : (UINT8 *)pixels;
			pBurnSoundOut = sound;
			// Games without emulated sound never write it, and what's left from another would buzz.
			memset(sound, 0, nBurnSoundLen * 2 * sizeof *sound);
			BurnDrvFrame();
			const UINT64 core = now_us();
			sound_play(sound);
			add_time(skip ? &log.skipped : &log.drawn, core - start);
			if (skip && core - start >= SKIP_HELPS_BELOW_US)
				not_skipping = FRAMES_WITHOUT_SKIPPING;
			add_time(&log.sound, now_us() - core);
		}
		// With nothing new to show, there's no waiting for the display either.
		if (drawn || !skipped) {
			if (!video_show(pixels))
				return false;
			add_time(&log.show, video_work_us());
		}
		if (log.drawn.count + log.skipped.count >= LOG_FRAMES)
			report(&log);
	}
	report(&log);
	return true;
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
	memset(&image, 0, sizeof image);	// smooth, as the cabinet's shape is the screen's
	image.width = SKIN_WIDTH;
	image.height = SKIN_HEIGHT;
	image.aspect_x = 16;
	image.aspect_y = 9;
	return video_open(&image);
}

// Runs the active driver. The menu stays on the display until the game has started, and is back on it afterwards, unless
// the display fails. What kept the game from starting goes in problem.
static bool play(char *problem, size_t size, bool restarted, bool *restart)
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
	nInterpolation = 3;	// samples, such as voices and effects: linear sounds metallic in 1941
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
		cheats_load();
		menu_played();
		time_t saved;
		const bool go_on = !restarted && state_offered() && state_slot(STATE_AUTO, &saved) == SLOT_USED && menu_ask_continue();
		input_open();
		BurnRecalcPal();
		VideoImage image;
		menu_apply_picture(&image);
		image.width = width;
		image.height = height;
		image.aspect_x = aspect_x;
		image.aspect_y = aspect_y;
		image.vertical = (BurnDrvGetFlags() & BDF_ORIENTATION_VERTICAL) != 0;
		image.flipped = (BurnDrvGetFlags() & BDF_ORIENTATION_FLIPPED) != 0;
		video_close();
		has_display = video_open(&image);
		if (has_display) {
			// A file that can't be loaded leaves the game at its start.
			if (go_on)
				state_load(STATE_AUTO);
			for (;;) {
				menu_sound_close();
				// Without sound, the game still runs.
				sound_open(nBurnSoundLen, is_steady() ? (INT32)SOUND_REFRESH_SAMPLES : nBurnSoundLen);
				sound_set_volume(game_options.volume);
				// CPS1's, as 1941's music sounds metallic without it.
				const UINT32 board = BurnDrvGetHardwareCode() & HARDWARE_PUBLIC_MASK;
				sound_set_soft(board == HARDWARE_CAPCOM_CPS1 || board == HARDWARE_CAPCOM_CPS1_GENERIC
					|| board == HARDWARE_CAPCOM_CPSCHANGER);
				const bool paused = run(pixels);
				sound_close();
				menu_sound_open();
				video_close();
				has_display = open_menu_display();
				if (!has_display || !paused)
					break;
				const PauseResult picked = menu_pause(pixels, &image);
				if (picked != PAUSE_RESUME) {
					*restart = picked == PAUSE_RESTART;
					// Left from the pause screen: kept, to continue from.
					if (picked == PAUSE_QUIT && state_offered())
						state_save(STATE_AUTO);
					break;
				}
				menu_apply_picture(&image);
				video_close();
				has_display = video_open(&image);
				if (!has_display)
					break;
				input_resume();
			}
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

// The core saves into these and doesn't make them: high scores, and the settings of games that keep their own.
static void make_save_folders()
{
	static const char *const folders[] = { "game:\\scores", "game:\\config", "game:\\config\\games" };
	for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++)
		if (mkdir(folders[i], 0777) != 0 && errno != EEXIST)
			xsdk_log_write("saves: %s couldn't be made, error %d", folders[i], errno);
}

int main()
{
	xsdk_log_write("FBANextPlus " FBANEXTPLUS_VERSION);
	BurnLibInit();
	EnableHiscores = 1;
	make_save_folders();
	menu_open();
	bool has_display = open_menu_display();
	menu_sound_open();
	while (has_display && menu_choose()) {
		bool again = true;
		bool restarted = false;
		while (has_display && again) {
			char problem[128] = "";
			menu_show_loading();
			roms_on_progress(menu_loading_progress);
			bool restart = false;
			has_display = play(problem, sizeof problem, restarted, &restart);
			roms_on_progress(NULL);
			again = restart;
			restarted = restart;
			if (has_display && problem[0]) {
				xsdk_log_write("game: %s", problem);
				again = menu_show_problem(problem);
			}
			roms_close();
		}
	}
	menu_close();
	menu_sound_close();
	if (has_display)
		video_close();
	BurnLibExit();
	if (menu_updated())
		update_restart();
	return has_display ? 0 : 1;
}
