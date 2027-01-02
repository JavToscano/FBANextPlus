// The game's sound. The display sets the pace and isn't exactly 60 Hz, so the sound is stretched or squeezed by up to
// 0.5% to keep the same amount of it waiting to play.
#include "sound.h"

#include <string.h>

#include "xsdk/audio.h"
#include "xsdk/log.h"

enum {
	FRAMES_AHEAD = 12,
	// Samples waiting, on average, when the next image's sound arrives: 25 ms, which with the core's own time has the
	// sound heard as its image shows, two refreshes after it's made (video.c). It covers one late image too.
	TARGET_SAMPLES = 1200,
	// About 10 ms: a refresh has been missed, or nearly.
	LOW_SAMPLES = 500,
	PENDING_SAMPLES = 4096,
	MOST_IMAGE_SAMPLES = 4096,
	// Samples of the last image that the curve through four needs to go on into this one.
	KEPT_SAMPLES = 3,
};

static const float MOST_STRETCH = 0.005f;
static const float LEVEL_SMOOTHING = 0.05f;

// Two one-pole low-pass filters in a row, at 12 kHz: 1 - exp(-2 pi 12000 / 48000).
static const float SOFTNESS = 0.792f;

static bool is_open;
static bool soft;
static float filtered[2][2];
static float volume = 1.0f;
static uint32_t image_samples;
static float normal_step;
// Stereo samples not handed to the kernel yet, as they don't fill one of its frames or it had no room.
static float pending[PENDING_SAMPLES][2];
static uint32_t pending_count;
static uint32_t queued_frames;
static uint32_t gaps;
static uint32_t arrival_level;
static float smooth_level;
// This image's samples, after the last image's final ones.
static float input[KEPT_SAMPLES + MOST_IMAGE_SAMPLES][2];
// Where the next sample is read, from 0, between input[1] and input[2].
static float position;

bool sound_open(uint32_t made_samples, uint32_t played_samples)
{
	if (made_samples == 0 || made_samples > MOST_IMAGE_SAMPLES) {
		xsdk_log_write("sound: %u samples an image isn't supported", (unsigned)made_samples);
		return false;
	}
	const NTSTATUS status = xsdk_audio_open(FRAMES_AHEAD);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("sound: xsdk_audio_open failed: 0x%08X", (unsigned)status);
		return false;
	}
	pending_count = 0;
	queued_frames = 0;
	gaps = 0;
	arrival_level = TARGET_SAMPLES;
	image_samples = made_samples;
	normal_step = (float)made_samples / (float)played_samples;
	smooth_level = TARGET_SAMPLES;
	position = 0.0f;
	memset(input, 0, sizeof input);
	memset(filtered, 0, sizeof filtered);
	is_open = true;
	return true;
}

static void add_sample(float left, float right)
{
	if (pending_count == PENDING_SAMPLES)
		return;
	pending[pending_count][0] = left;
	pending[pending_count][1] = right;
	pending_count++;
}

// Between b and c, on a curve through all four (Catmull-Rom). A straight line would dull the treble, and by an amount that
// changes as the stretch does.
static float curve(float a, float b, float c, float d, float part)
{
	return b + 0.5f * part * (c - a + part * (2.0f * a - 5.0f * b + 4.0f * c - d + part * (3.0f * (b - c) + d - a)));
}

static uint32_t waiting_samples(void)
{
	XsdkAudioStats stats;
	xsdk_audio_stats(&stats);
	return pending_count + (queued_frames - stats.played) * XSDK_AUDIO_FRAME_SAMPLES;
}

// Hands the kernel the whole frames it has room for.
static void queue_pending(void)
{
	uint32_t used = 0;
	while (pending_count - used >= XSDK_AUDIO_FRAME_SAMPLES) {
		float *frame;
		if (xsdk_audio_next_frame(0, &frame) != 0)
			break;
		memset(frame, 0, XSDK_AUDIO_FRAME_FLOATS * sizeof *frame);
		float *const left = frame + XSDK_AUDIO_FRONT_LEFT * XSDK_AUDIO_FRAME_SAMPLES;
		float *const right = frame + XSDK_AUDIO_FRONT_RIGHT * XSDK_AUDIO_FRAME_SAMPLES;
		for (uint32_t i = 0; i < XSDK_AUDIO_FRAME_SAMPLES; i++) {
			left[i] = pending[used + i][0];
			right[i] = pending[used + i][1];
		}
		xsdk_audio_queue_frame();
		queued_frames++;
		used += XSDK_AUDIO_FRAME_SAMPLES;
	}
	pending_count -= used;
	memmove(pending, pending[used], pending_count * sizeof pending[0]);
}

void sound_set_soft(bool on)
{
	soft = on;
}

static float softened(float value, float state[2])
{
	state[0] += SOFTNESS * (value - state[0]);
	state[1] += SOFTNESS * (state[0] - state[1]);
	return state[1];
}

void sound_set_volume(uint32_t percent)
{
	volume = percent / 100.0f;
}

static float at_volume(int16_t sample)
{
	const float value = sample / 32768.0f * volume;
	return value > 1.0f ? 1.0f : value < -1.0f ? -1.0f : value;
}

void sound_play(const int16_t *samples)
{
	if (!is_open)
		return;
	uint32_t level = waiting_samples();
	// Nothing waits before the first image.
	arrival_level = queued_frames ? level : TARGET_SAMPLES;
	if (level < XSDK_AUDIO_FRAME_SAMPLES) {
		// It ran out, or is starting: wait with silence for a full cushion, rather than crackle until it's back.
		gaps += queued_frames != 0;
		for (; level < TARGET_SAMPLES; level++)
			add_sample(0.0f, 0.0f);
		smooth_level = TARGET_SAMPLES;
	}
	smooth_level += ((float)level - smooth_level) * LEVEL_SMOOTHING;
	float error = (smooth_level - TARGET_SAMPLES) / TARGET_SAMPLES;
	if (error > 1.0f)
		error = 1.0f;
	if (error < -1.0f)
		error = -1.0f;

	const float step = normal_step * (1.0f + error * MOST_STRETCH);
	for (uint32_t i = 0; i < image_samples; i++)
		for (uint32_t side = 0; side < 2; side++) {
			const float value = at_volume(samples[i * 2 + side]);
			input[KEPT_SAMPLES + i][side] = soft ? softened(value, filtered[side]) : value;
		}
	while (position < image_samples) {
		const uint32_t first = (uint32_t)position;
		const float part = position - (float)first;
		float out[2];
		for (uint32_t side = 0; side < 2; side++)
			out[side] = curve(input[first][side], input[first + 1][side], input[first + 2][side],
				input[first + 3][side], part);
		add_sample(out[0], out[1]);
		position += step;
	}
	position -= image_samples;
	memmove(input, input[image_samples], KEPT_SAMPLES * sizeof input[0]);
	queue_pending();
}

bool sound_is_low(void)
{
	return is_open && arrival_level < LOW_SAMPLES;
}

uint32_t sound_gaps(void)
{
	return gaps;
}

void sound_close(void)
{
	if (is_open)
		xsdk_audio_close();
	is_open = false;
}
