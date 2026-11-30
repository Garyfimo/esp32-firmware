#pragma once
#include <stdint.h>

typedef enum {
    SND_BOOT,    /* two happy peeps */
    SND_LISTEN,  /* short peep: "go ahead" */
    SND_THINK,   /* low "hmm" cluck */
    SND_TALK,    /* random clucking for arg_ms milliseconds */
    SND_LOVE,    /* three rising peeps */
    SND_SMILE,   /* one happy note */
    SND_CRY,     /* sad falling whimpers */
} app_sound_t;

/* Chicken noises, synthesized on the fly (no audio assets). Call after app_audio_start(). */
void app_sound_start(void);
void app_sound_play(app_sound_t s, uint32_t arg_ms); /* queued, returns immediately */
void app_sound_wait(void);                           /* blocks until the queue is drained */
