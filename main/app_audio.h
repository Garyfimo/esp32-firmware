#pragma once
#include <stdint.h>
#include <stddef.h>

void app_audio_start(void);
int app_audio_level(void); /* RMS of last block, 0..~32768 */
/* Blocks until max_samples 16-bit mono samples have been recorded into dst. */
void app_audio_record(int16_t *dst, size_t max_samples);
/* Plays 16-bit mono samples at AUDIO_SAMPLE_RATE through the speaker (blocking). */
void app_audio_play(const int16_t *samples, size_t count);
