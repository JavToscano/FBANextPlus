// A thread of its own feeds the output, so the sounds go on while the menu draws or a game loads.
#include "menu_sound.h"

#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "menu_sounds.h"
#include "xsdk/audio.h"
#include "xsdk/log.h"

enum {
	// 21 ms: the sound follows the button closely.
	FRAMES_AHEAD = 4,
	WAIT_MS = 50,
	NONE = -1,
};

typedef struct {
	const int16_t *samples;
	uint32_t count;
} Sound;

#define SOUND(name) { name, sizeof name / sizeof *name }
static const Sound sounds[] = { SOUND(sound_move), SOUND(sound_select), SOUND(sound_back), SOUND(sound_system) };

static pthread_t feeder;
static bool is_open;
static bool is_enabled = true;
// Written by the menu's thread and read by the feeder.
static int wanted = NONE;
static bool quitting;

static void *feed(void *unused)
{
	(void)unused;
	int playing = NONE;
	uint32_t at = 0;
	// Silent frames after the last sound, so that it's all heard before closing.
	int silent = 0;
	for (;;) {
		float *frame;
		const NTSTATUS status = xsdk_audio_next_frame(WAIT_MS, &frame);
		const int next = __atomic_exchange_n(&wanted, NONE, __ATOMIC_ACQ_REL);
		if (next != NONE) {
			playing = next;
			at = 0;
		}
		const bool quit = __atomic_load_n(&quitting, __ATOMIC_ACQUIRE);
		if (status != 0) {
			if (quit)
				break;
			continue;
		}
		memset(frame, 0, XSDK_AUDIO_FRAME_FLOATS * sizeof *frame);
		if (playing != NONE) {
			float *const left = frame + XSDK_AUDIO_FRONT_LEFT * XSDK_AUDIO_FRAME_SAMPLES;
			float *const right = frame + XSDK_AUDIO_FRONT_RIGHT * XSDK_AUDIO_FRAME_SAMPLES;
			for (uint32_t i = 0; i < XSDK_AUDIO_FRAME_SAMPLES && at < sounds[playing].count; i++, at++)
				left[i] = right[i] = sounds[playing].samples[at] / 32768.0f;
			if (at >= sounds[playing].count)
				playing = NONE;
			silent = 0;
		} else {
			silent++;
		}
		xsdk_audio_queue_frame();
		if (quit && silent > FRAMES_AHEAD)
			break;
	}
	return NULL;
}

void menu_sound_open(void)
{
	if (is_open)
		return;
	const NTSTATUS status = xsdk_audio_open(FRAMES_AHEAD);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("menu: xsdk_audio_open failed: 0x%08X", (unsigned)status);
		return;
	}
	wanted = NONE;
	quitting = false;
	if (pthread_create(&feeder, NULL, feed, NULL) != 0) {
		xsdk_log_write("menu: the sound thread didn't start");
		xsdk_audio_close();
		return;
	}
	is_open = true;
}

void menu_sound_enable(bool on)
{
	is_enabled = on;
}

void menu_sound_play(MenuSound sound)
{
	if (is_open && is_enabled)
		__atomic_store_n(&wanted, (int)sound, __ATOMIC_RELEASE);
}

void menu_sound_close(void)
{
	if (!is_open)
		return;
	__atomic_store_n(&quitting, true, __ATOMIC_RELEASE);
	pthread_join(feeder, NULL);
	xsdk_audio_close();
	is_open = false;
}
