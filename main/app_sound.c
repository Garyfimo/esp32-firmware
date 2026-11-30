#include "app_sound.h"
#include <math.h>
#include <stdbool.h>
#include "app_audio.h"
#include "app_avatar.h"
#include "board_config.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define FS        AUDIO_SAMPLE_RATE
#define BUF_MAX   (FS / 4)          /* 250 ms */
#define TWO_PI    6.2831853f
#define PI_F      3.14159265f

typedef struct { app_sound_t snd; uint32_t arg; } msg_t;

static QueueHandle_t s_q;
static volatile int s_pending;
static int16_t s_buf[BUF_MAX];

static float rnd01(void) { return (esp_random() & 0xFFFF) / 65535.0f; }
static float noise(void) { return rnd01() * 2.0f - 1.0f; }
static void gap(int ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

static void play(int n) { app_audio_play(s_buf, (size_t)n); }

static int16_t clamp16(float v)
{
    if (v > 32767.f) return 32767;
    if (v < -32768.f) return -32768;
    return (int16_t)v;
}

static int nsamples(int dur_ms)
{
    int n = dur_ms * FS / 1000;
    return n > BUF_MAX ? BUF_MAX : n;
}

/* ===================================================================== chicken voice */

/* "buk": falling pitch, fast attack, noisy onset, a few harmonics for a nasal tone. */
static void cluck(float f0, int dur_ms, float amp)
{
    int n = nsamples(dur_ms);
    float d = dur_ms / 1000.0f, ph = 0;
    for (int i = 0; i < n; i++) {
        float t = (float)i / FS;
        float f = f0 * (1.0f - 0.45f * t / d);
        ph += TWO_PI * f / FS;
        float env = (1.0f - expf(-t / 0.004f)) * expf(-t / (d * 0.35f));
        float v = sinf(ph) + 0.5f * sinf(2 * ph) + 0.3f * sinf(3 * ph) + 0.3f * noise() * expf(-t / 0.012f);
        s_buf[i] = clamp16(v * env * amp * 0.45f * 32767.f);
    }
    play(n);
}

/* Chick "peep": quick upward chirp. */
static void peep(float f_start, float f_end, int dur_ms, float amp)
{
    int n = nsamples(dur_ms);
    float ph = 0;
    for (int i = 0; i < n; i++) {
        float x = (float)i / n;
        ph += TWO_PI * (f_start + (f_end - f_start) * x) / FS;
        s_buf[i] = clamp16((sinf(ph) + 0.25f * sinf(2 * ph)) * sinf(PI_F * x) * amp * 0.4f * 32767.f);
    }
    play(n);
}

static void chicken_talk(uint32_t total_ms)
{
    int64_t end = esp_timer_get_time() + (int64_t)total_ms * 1000;
    while (esp_timer_get_time() < end) {
        int clucks = 1 + (int)(rnd01() * 3.0f);          /* "buk" .. "buk-buk-buk" */
        for (int c = 0; c < clucks && esp_timer_get_time() < end; c++) {
            cluck(430.f + rnd01() * 260.f, 70 + (int)(rnd01() * 50.f), 0.8f);
            gap(50 + (int)(rnd01() * 60.f));
        }
        gap(120 + (int)(rnd01() * 180.f));
    }
}

static void chicken_voice(const msg_t *m)
{
    switch (m->snd) {
    case SND_BOOT:   peep(2400, 3300, 90, 0.7f); gap(70); peep(2600, 3600, 90, 0.7f); break;
    case SND_LISTEN: peep(2800, 3600, 70, 0.6f); break;
    case SND_THINK:  cluck(380.f, 110, 0.6f); break;
    case SND_SMILE:  peep(2500, 3300, 100, 0.6f); break;
    case SND_CRY:
        peep(3000, 2000, 230, 0.6f); gap(90); peep(2800, 1800, 240, 0.6f); gap(150); peep(2600, 1500, 240, 0.6f);
        break;
    case SND_TALK:   chicken_talk(m->arg ? m->arg : 1500); break;
    case SND_LOVE:
        peep(2600, 3100, 80, 0.7f); gap(50); peep(3000, 3500, 80, 0.7f); gap(50); peep(3400, 4000, 110, 0.7f);
        break;
    }
}

/* ===================================================================== monkey voice */

/* "hoo": rounded hoot with a little vibrato; pitch glides from f0 to f1. */
static void hoo(float f0, float f1, int dur_ms, float amp)
{
    int n = nsamples(dur_ms);
    float ph = 0;
    for (int i = 0; i < n; i++) {
        float x = (float)i / n, t = (float)i / FS;
        float f = (f0 + (f1 - f0) * x) * (1.0f + 0.03f * sinf(TWO_PI * 6.0f * t));
        ph += TWO_PI * f / FS;
        float env = sinf(PI_F * x);
        env *= env;                                       /* smooth, round attack and release */
        float v = sinf(ph) + 0.35f * sinf(2 * ph) + 0.12f * sinf(3 * ph) + 0.03f * noise();
        s_buf[i] = clamp16(v * env * amp * 0.5f * 32767.f);
    }
    play(n);
}

/* "eek": bright, harsh screech: many harmonics, a little noise, quick pitch glide. */
static void eek(float f0, float f1, int dur_ms, float amp)
{
    int n = nsamples(dur_ms);
    float ph = 0, d = dur_ms / 1000.0f;
    for (int i = 0; i < n; i++) {
        float x = (float)i / n, t = (float)i / FS;
        ph += TWO_PI * (f0 + (f1 - f0) * x) / FS;
        float v = 0;
        for (int k = 1; k <= 5; k++) v += sinf(k * ph) / k;
        v += 0.18f * noise();
        float env = (1.0f - expf(-t / 0.003f)) * expf(-t / (d * 0.6f));
        s_buf[i] = clamp16(v * env * amp * 0.35f * 32767.f);
    }
    play(n);
}

static void monkey_talk(uint32_t total_ms)
{
    int64_t end = esp_timer_get_time() + (int64_t)total_ms * 1000;
    while (esp_timer_get_time() < end) {
        if (rnd01() < 0.6f) {                               /* "ooh-ooh-ooh" */
            int hoots = 2 + (int)(rnd01() * 3.0f);
            for (int h = 0; h < hoots && esp_timer_get_time() < end; h++) {
                float f = 260.f + rnd01() * 150.f;
                hoo(f, f * (0.75f + rnd01() * 0.6f), 90 + (int)(rnd01() * 50.f), 0.9f);
                gap(40 + (int)(rnd01() * 50.f));
            }
        } else {                                            /* "ah-ah!" / "eek!" */
            int calls = 1 + (int)(rnd01() * 2.0f);
            for (int c = 0; c < calls && esp_timer_get_time() < end; c++) {
                float f = 900.f + rnd01() * 500.f;
                eek(f, f * (0.6f + rnd01() * 0.9f), 80 + (int)(rnd01() * 60.f), 0.85f);
                gap(60 + (int)(rnd01() * 60.f));
            }
        }
        gap(130 + (int)(rnd01() * 200.f));
    }
}

static void monkey_voice(const msg_t *m)
{
    switch (m->snd) {
    case SND_BOOT:   hoo(300, 140, 130, 0.9f); gap(40); hoo(340, 150, 130, 0.9f); gap(60); eek(1000, 1600, 110, 0.8f); break;
    case SND_LISTEN: eek(1500, 2200, 60, 0.7f); break;
    case SND_THINK:  hoo(240, 300, 220, 0.7f); break;
    case SND_SMILE:  hoo(300, 420, 140, 0.8f); break;
    case SND_CRY:
        eek(1300, 700, 200, 0.6f); gap(120); hoo(420, 220, 240, 0.7f); gap(150);
        eek(1100, 600, 220, 0.5f); gap(120); hoo(380, 200, 240, 0.7f);
        break;
    case SND_TALK:   monkey_talk(m->arg ? m->arg : 1500); break;
    case SND_LOVE:
        hoo(320, 380, 110, 0.9f); gap(40); hoo(380, 440, 110, 0.9f); gap(40); hoo(440, 560, 180, 0.9f);
        break;
    }
}

/* ===================================================================== bee voice */

/* "bzzz": sawtooth-like tone with ~30 Hz amplitude modulation for wing-flap feel. */
static void bzz(float f0, int dur_ms, float amp)
{
    int n = nsamples(dur_ms);
    float ph = 0, d = dur_ms / 1000.0f;
    for (int i = 0; i < n; i++) {
        float t = (float)i / FS;
        ph += TWO_PI * f0 / FS;
        float v = 0;
        for (int k = 1; k <= 6; k++) v += sinf(k * ph) / k;    /* sawtooth-ish, buzzy */
        v += 0.08f * noise();
        float trem = 0.65f + 0.35f * sinf(TWO_PI * 32.0f * t); /* wing-beat tremolo */
        float env = (1.0f - expf(-t / 0.006f)) * expf(-t / (d * 0.7f));
        s_buf[i] = clamp16(v * trem * env * amp * 0.28f * 32767.f);
    }
    play(n);
}

/* short upward glide: a "zip" past your ear. */
static void zip(float f0, float f1, int dur_ms, float amp)
{
    int n = nsamples(dur_ms);
    float ph = 0;
    for (int i = 0; i < n; i++) {
        float x = (float)i / n;
        ph += TWO_PI * (f0 + (f1 - f0) * x) / FS;
        float v = sinf(ph) + 0.3f * sinf(2 * ph);
        s_buf[i] = clamp16(v * sinf(PI_F * x) * amp * 0.4f * 32767.f);
    }
    play(n);
}

static void bee_talk(uint32_t total_ms)
{
    int64_t end = esp_timer_get_time() + (int64_t)total_ms * 1000;
    while (esp_timer_get_time() < end) {
        int bursts = 1 + (int)(rnd01() * 3.0f);              /* "bzz" .. "bzz-bzz-bzz" */
        for (int b = 0; b < bursts && esp_timer_get_time() < end; b++) {
            bzz(220.f + rnd01() * 160.f, 80 + (int)(rnd01() * 70.f), 0.9f);
            gap(30 + (int)(rnd01() * 50.f));
        }
        gap(110 + (int)(rnd01() * 180.f));
    }
}

static void bee_voice(const msg_t *m)
{
    switch (m->snd) {
    case SND_BOOT:   bzz(260, 120, 0.9f); gap(50); bzz(340, 140, 0.9f); break;
    case SND_LISTEN: zip(1600, 2400, 70, 0.6f); break;
    case SND_THINK:  bzz(180, 240, 0.7f); break;
    case SND_SMILE:  zip(1200, 1900, 90, 0.6f); break;
    case SND_CRY:
        bzz(260, 220, 0.8f); gap(100); bzz(210, 240, 0.8f); gap(100); bzz(170, 240, 0.8f);
        break;
    case SND_TALK:   bee_talk(m->arg ? m->arg : 1500); break;
    case SND_LOVE:
        bzz(280, 110, 0.9f); gap(40); bzz(360, 110, 0.9f); gap(40); bzz(460, 170, 0.9f);
        break;
    }
}

/* ===================================================================== task */

static void sound_task(void *arg)
{
    msg_t m;
    for (;;) {
        if (xQueueReceive(s_q, &m, portMAX_DELAY) != pdTRUE) continue;
        switch (app_avatar_current()) {
        case AVATAR_ID_BEE:    bee_voice(&m);     break;
        case AVATAR_ID_MONKEY: monkey_voice(&m);  break;
        default:               chicken_voice(&m); break;
        }
        s_pending--;
    }
}

void app_sound_start(void)
{
    s_q = xQueueCreate(8, sizeof(msg_t));
    xTaskCreatePinnedToCore(sound_task, "sound", 4096, NULL, 4, NULL, 1);
}

void app_sound_play(app_sound_t s, uint32_t arg_ms)
{
    if (!s_q) return;
    msg_t m = { s, arg_ms };
    s_pending++;
    if (xQueueSend(s_q, &m, 0) != pdTRUE) s_pending--;
}

void app_sound_wait(void)
{
    while (s_pending > 0) vTaskDelay(pdMS_TO_TICKS(20));
}
