#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    AVATAR_STATE_IDLE,      /* eyes open, random blinking */
    AVATAR_STATE_LISTENING, /* wide eyes, little bounce */
    AVATAR_STATE_THINKING,  /* looks up, thought bubbles */
    AVATAR_STATE_TALKING,   /* beak flaps */
} avatar_state_t;

/* Order matches CHARACTERS in tools/gen_avatar.py. */
enum { AVATAR_ID_CHICKEN = 0, AVATAR_ID_MONKEY = 1, AVATAR_ID_BEE = 2 };

/* Call after app_display_start(). */
void app_avatar_start(void);
void app_avatar_set_state(avatar_state_t s);
int app_avatar_current(void);                    /* AVATAR_ID_* */
const char *app_avatar_current_id(void);         /* "chicken", "monkey" */
bool app_avatar_select_by_name(const char *name); /* saves to NVS; false if unknown */
/* Heart eyes + floating hearts for duration_ms. */
void app_avatar_love_for(uint32_t duration_ms);
/* Talk (flap beak) for duration_ms, then smile briefly and return to idle. */
void app_avatar_talk_for(uint32_t duration_ms);
