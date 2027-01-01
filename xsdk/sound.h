#ifndef FBA_SOUND_H
#define FBA_SOUND_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
	SOUND_RATE = 48000,
	SOUND_REFRESH_SAMPLES = SOUND_RATE / 60,
};

// The core makes made_samples stereo samples for each image, which play in the time of played_samples.
bool sound_open(uint32_t made_samples, uint32_t played_samples);
// Plays one image's sound, pairs of left and right. Never waits.
void sound_play(const int16_t *samples);
// Silences heard because the next sound was late.
uint32_t sound_gaps(void);
void sound_close(void);

#ifdef __cplusplus
}
#endif

#endif
