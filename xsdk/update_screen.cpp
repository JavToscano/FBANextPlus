#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <string>

#include "burnint.h"
#include "input.h"
#include "lang.h"
#include "menu_sound.h"
#include "menu_state.h"
#include "skin.h"
#include "update.h"
#include "update_screen.h"
#include "video.h"
#include "xsdk/xam.h"
#include "xsdk/kernel.h"
#include "xsdk/thread.h"
extern "C" {
#include "xsdk/log.h"
}

// Mozilla's certificates (cacert_data.c).
extern "C" const char cacert_data[];
extern "C" const char cacert_end[];

static const char PART[] = "game:\\FBANextPlus.part";

// What the other thread is doing, and what came of it.
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool finished;
static bool cancelled;
static uint32_t received;
static UpdateResult result;
static Release release;
static bool downloading;

static UINT16 screen[SKIN_WIDTH * SKIN_HEIGHT] VIDEO_ALIGNED;

static bool cancel_asked(uint32_t so_far)
{
	pthread_mutex_lock(&lock);
	received = so_far;
	const bool asked = cancelled;
	pthread_mutex_unlock(&lock);
	return asked;
}

static void *work(void *)
{
	// A thread starts on its maker's hardware thread. 4 is on another core, so TLS's sums don't take the screen's time,
	// and the threads curl makes follow it.
	xsdk_thread_move(4);
	const UpdateResult did = downloading
		? update_download(FBANEXTPLUS_VERSION, release, PART, cancel_asked)
		: update_latest(FBANEXTPLUS_VERSION, &release, cancel_asked);
	pthread_mutex_lock(&lock);
	result = did;
	finished = true;
	pthread_mutex_unlock(&lock);
	return NULL;
}

static void draw(const std::vector<Row> &rows, INT32 chosen, const std::string &message, const char *does,
	const uint16_t *behind)
{
	// A quarter of each of its three colors.
	for (INT32 i = 0; i < SKIN_WIDTH * SKIN_HEIGHT; i++)
		screen[i] = (behind[i] >> 2) & 0x39E7;
	draw_rows(screen, "UPDATES", rows, chosen, 0, message, does);
}

static std::vector<Row> rows_of(const std::string &first, const char *second = NULL)
{
	std::vector<Row> rows(1);
	rows[0].label = first;
	rows[0].changes = false;
	if (second) {
		rows.push_back(rows[0]);
		rows[1].label = second;
	}
	return rows;
}

// Shows the screen until something new is pressed, or, with a thread at work, until it's done. 0 in the second case, or
// if the display fails.
static UINT32 wait(const std::vector<Row> &rows, INT32 chosen, const std::string &message, const char *does,
	const uint16_t *behind, UINT32 *before, bool working)
{
	INT32 percent = -1;
	bool drawn = false;
	for (;;) {
		bool done = false;
		uint32_t so_far = 0;
		if (working) {
			pthread_mutex_lock(&lock);
			done = finished;
			so_far = received;
			pthread_mutex_unlock(&lock);
			if (done)
				return 0;
		}
		const INT32 now = working && downloading ? (INT32)((uint64_t)so_far * 100 / release.size) : 0;
		if (!drawn || now != percent) {
			percent = now;
			drawn = true;
			char progress[64];
			snprintf(progress, sizeof progress, "%s %d%%", tr("Downloading"), (int)percent);
			draw(rows, chosen, working && downloading ? std::string(progress) : message, does, behind);
		}
		const UINT32 held = input_menu();
		const UINT32 pressed = held & ~*before;
		*before = held;
		if (pressed)
			return pressed;
		// Even when nothing changes, as in menu_choose.
		if (!video_show(screen))
			return 0;
	}
}

// Runs the check or the download on its own thread, showing `label` until it ends.
static UpdateResult run(const char *label, const uint16_t *behind, UINT32 *before)
{
	finished = cancelled = false;
	received = 0;
	pthread_t thread;
	pthread_attr_t attributes;
	pthread_attr_init(&attributes);
	// TLS needs more stack than a thread starts with.
	pthread_attr_setstacksize(&attributes, 256 * 1024);
	const int failed = pthread_create(&thread, &attributes, work, NULL);
	pthread_attr_destroy(&attributes);
	if (failed)
		return UPDATE_OFFLINE;
	const std::vector<Row> rows = rows_of(tr("Cancel"));
	std::string message = tr(label);
	for (;;) {
		const UINT32 pressed = wait(rows, 0, message, "Choose", behind, before, true);
		if (!pressed)
			break;
		if (pressed & (MENU_ACCEPT | MENU_BACK)) {
			menu_sound_play(MENU_SOUND_BACK);
			pthread_mutex_lock(&lock);
			cancelled = true;
			pthread_mutex_unlock(&lock);
			message = tr("Cancelling...");
		}
	}
	// Still at work only if the display failed.
	pthread_mutex_lock(&lock);
	if (!finished)
		cancelled = true;
	pthread_mutex_unlock(&lock);
	pthread_join(thread, NULL);
	return result;
}

static void tell(const char *message, const uint16_t *behind, UINT32 *before)
{
	const std::vector<Row> rows = rows_of(tr("Close"));
	for (;;) {
		const UINT32 pressed = wait(rows, 0, tr(message), "Choose", behind, before, false);
		if (!pressed || (pressed & (MENU_ACCEPT | MENU_BACK))) {
			menu_sound_play(MENU_SOUND_BACK);
			return;
		}
	}
}

static const char *problem_of(UpdateResult did)
{
	switch (did) {
		case UPDATE_UNTRUSTED: return "The connection isn't safe. Check the console's date and time.";
		case UPDATE_BAD_ANSWER: return "GitHub's answer couldn't be read.";
		case UPDATE_BAD_FILE: return "The download was damaged. Nothing was changed.";
		case UPDATE_NO_ROOM: return "It couldn't be saved. Nothing was changed.";
		default: return "GitHub couldn't be reached.";
	}
}

// The running .xex's name, from the path the loader leaves.
static std::string program_name()
{
	const char *const image = ExLoadedImageName ? ExLoadedImageName : "";
	const char *const slash = strrchr(image, '\\');
	return slash ? slash + 1 : "FBANextPlus.xex";
}

// Puts the download in the program's place, keeping that one beside it.
static bool install()
{
	const std::string program = "game:\\" + program_name();
	const std::string previous = program + ".previous";
	if (rename(program.c_str(), previous.c_str()) != 0) {
		xsdk_log_write("update: %s couldn't be kept", program.c_str());
		return false;
	}
	if (rename(PART, program.c_str()) != 0) {
		xsdk_log_write("update: the download couldn't take its place");
		rename(previous.c_str(), program.c_str());
		return false;
	}
	return true;
}

bool update_screen(const uint16_t *behind, bool asked)
{
	update_trust(cacert_data, cacert_end - cacert_data);
	UINT32 before = ~0u;
	downloading = false;
	UpdateResult did = run("Checking for updates...", behind, &before);
	xsdk_log_write("update: checked, result %d, latest %s", (int)did, did == UPDATE_OK ? release.version : "unknown");
	if (did == UPDATE_CANCELLED)
		return false;
	if (did != UPDATE_OK) {
		if (asked)
			tell(problem_of(did), behind, &before);
		return false;
	}
	if (!update_is_newer(release.version, FBANEXTPLUS_VERSION)) {
		if (asked)
			tell("You have the latest version.", behind, &before);
		return false;
	}

	const std::string download = std::string(tr("Download")) + " " + release.version;
	const std::vector<Row> rows = rows_of(download, tr("Not now"));
	INT32 chosen = 0;
	for (;;) {
		const UINT32 pressed = wait(rows, chosen, tr("A new version is out."), "Choose", behind, &before, false);
		if (!pressed || (pressed & MENU_BACK)) {
			menu_sound_play(MENU_SOUND_BACK);
			return false;
		}
		if (pressed & (MENU_UP | MENU_DOWN)) {
			chosen = !chosen;
			menu_sound_play(MENU_SOUND_MOVE);
			// Drawn again by the next wait.
			continue;
		}
		if (pressed & MENU_ACCEPT)
			break;
	}
	menu_sound_play(MENU_SOUND_SELECT);
	if (chosen != 0)
		return false;

	downloading = true;
	did = run("Downloading", behind, &before);
	xsdk_log_write("update: downloaded, result %d", (int)did);
	if (did == UPDATE_CANCELLED)
		return false;
	if (did == UPDATE_OK && !install())
		did = UPDATE_NO_ROOM;
	if (did != UPDATE_OK) {
		tell(problem_of(did), behind, &before);
		return false;
	}
	return true;
}

void update_restart()
{
	const std::string program = "game:\\" + program_name();
	const int failed = xsdk_launch(program.c_str(), NULL, 0);
	xsdk_log_write("update: %s couldn't be started, %d", program.c_str(), failed);
}
