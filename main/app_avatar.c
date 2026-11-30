#include "app_avatar.h"
#include <stdlib.h>
#include <string.h>
#include "app_config.h"
#include "avatar_sprites.h"
#include "board_config.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "lvgl.h"

/* Integer scale so the sprite fills ~70% of the panel width (466 px -> x10 = 320 px). */
#define SCALE      ((LCD_H_RES * 7 / 10) / AVATAR_N)
#define CANVAS_PX  (AVATAR_N * SCALE)
#define FRAME_MS   110
#define HAPPY_MS   900

static const char *TAG = "avatar";
static lv_obj_t *s_canvas;
static uint16_t *s_buf;
#define SPR(f) AVATAR_FRAMES[set][f]
static volatile int s_set;
static volatile avatar_state_t s_state = AVATAR_STATE_IDLE;
static volatile int64_t s_talk_until_us, s_happy_until_us, s_expr_until_us;
static volatile avatar_expr_t s_expr = EXPR_NONE;
static int64_t s_blink_at_us, s_blink_end_us;
static const char *const *s_last;
static int s_last_dy = 99;

static uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static uint16_t color_of(char c)
{
    switch (c) {
    case 'W': return rgb565(250, 246, 235);
    case 'S': return rgb565(218, 210, 196);
    case 'G': return rgb565(196, 189, 176);
    case 'R': return rgb565(232, 52, 52);
    case 'r': return rgb565(168, 30, 40);
    case 'Y': return rgb565(255, 190, 40);
    case 'O': return rgb565(240, 130, 30);
    case 'K': return rgb565(22, 22, 28);
    case 'B': return rgb565(170, 215, 255);
    case 'P': return rgb565(255, 150, 165);
    case 'M': return rgb565(150, 30, 50);
    case 'C': return rgb565(120, 170, 235);
    case 'H': return rgb565(240, 50, 95);
    case 'h': return rgb565(255, 175, 195);
    case 'F': return rgb565(150, 95, 52);
    case 'D': return rgb565(96, 60, 36);
    case 'T': return rgb565(236, 200, 160);
    case 'L': return rgb565(250, 228, 196);
    default:  return 0; /* transparent -> black (AMOLED pixel off) */
    }
}

/* Draws a sprite scaled with nearest-neighbour, shifted dy sprite-pixels down. */
static void draw_sprite(const char *const *spr, int dy)
{
    for (int sy = 0; sy < CANVAS_PX; sy++) {
        int row = sy / SCALE - dy;
        uint16_t *dst = s_buf + sy * CANVAS_PX;
        if (row < 0 || row >= AVATAR_N) {
            for (int x = 0; x < CANVAS_PX; x++) dst[x] = 0;
            continue;
        }
        const char *src = spr[row];
        for (int sx = 0; sx < AVATAR_N; sx++) {
            uint16_t c = color_of(src[sx]);
            for (int k = 0; k < SCALE; k++) dst[sx * SCALE + k] = c;
        }
    }
}

/* Frame + vertical offset for a requested expression. */
static const char *const *expression_frame(avatar_expr_t e, int set, int64_t now, int *dy)
{
    int bob = ((now / (FRAME_MS * 2000LL)) & 1) ? -1 : 0;
    switch (e) {
    case EXPR_SMILE:
        *dy = bob;
        return SPR(FR_SMILE);
    case EXPR_CRY:                                     /* tears alternate every ~330 ms, slow sob sway */
        *dy = ((now / (FRAME_MS * 4000LL)) & 1) ? 1 : 0;
        return ((now / (FRAME_MS * 3000LL)) & 1) ? SPR(FR_CRY1) : SPR(FR_CRY2);
    case EXPR_LOVE:
        *dy = bob;
        return ((now / (FRAME_MS * 3000LL)) & 1) ? SPR(FR_LOVE) : SPR(FR_LOVE2);
    case EXPR_LISTEN:
        *dy = ((now / (FRAME_MS * 3000LL)) & 1) ? -1 : 0;
        return SPR(FR_LISTEN);
    case EXPR_SPEAK:
        *dy = bob;
        return ((now / (FRAME_MS * 1000LL)) & 1) ? SPR(FR_TALK) : SPR(FR_IDLE);
    default:
        *dy = 0;
        return SPR(FR_IDLE);
    }
}

static void tick(lv_timer_t *t)
{
    int64_t now = esp_timer_get_time();
    avatar_state_t st = s_state;
    int set = s_set;
    const char *const *spr = SPR(FR_IDLE);
    int dy = 0;

    if (st == AVATAR_STATE_TALKING && now >= s_talk_until_us) {
        s_state = st = AVATAR_STATE_IDLE;
        s_happy_until_us = now + HAPPY_MS * 1000LL;
    }

    switch (st) {
    case AVATAR_STATE_TALKING:
        spr = ((now / (FRAME_MS * 1000LL)) & 1) ? SPR(FR_TALK) : SPR(FR_IDLE);
        dy = ((now / (FRAME_MS * 2000LL)) & 1) ? -1 : 0;
        break;
    case AVATAR_STATE_LISTENING:
        spr = SPR(FR_LISTEN);
        dy = ((now / (FRAME_MS * 3000LL)) & 1) ? -1 : 0;
        break;
    case AVATAR_STATE_THINKING: {
        int phase = (int)((now / 350000LL) % 4);       /* dots build up: 1, 2, 3, 3 */
        spr = phase == 0 ? SPR(FR_THINK1) : phase == 1 ? SPR(FR_THINK2) : SPR(FR_THINK);
        dy = ((now / 600000LL) & 1) ? 1 : 0;           /* gentle sway so it never looks frozen */
        break;
    }
    default:
        if (s_expr != EXPR_NONE) {
            if (now >= s_expr_until_us) {
                s_expr = EXPR_NONE;
            } else {
                spr = expression_frame(s_expr, set, now, &dy);
                break;
            }
        }
        if (now < s_happy_until_us) { spr = SPR(FR_HAPPY); break; }
        if (now >= s_blink_at_us) {
            s_blink_end_us = now + 160000;
            s_blink_at_us = now + 2000000 + (esp_random() % 3000000);
        }
        spr = (now < s_blink_end_us) ? SPR(FR_BLINK) : SPR(FR_IDLE);
        break;
    }

    if (spr == s_last && dy == s_last_dy) return; /* nothing changed */
    s_last = spr; s_last_dy = dy;
    draw_sprite(spr, dy);
    lv_obj_invalidate(s_canvas);
}

void app_avatar_start(void)
{
    char id[16];
    if (app_config_get("avatar", id, sizeof(id))) {
        for (int i = 0; i < AVATAR_SET_COUNT; i++) if (!strcmp(id, AVATAR_IDS[i])) s_set = i;
    }
    size_t bytes = (size_t)CANVAS_PX * CANVAS_PX * sizeof(uint16_t);
    s_buf = heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_buf) { ESP_LOGE(TAG, "no PSRAM for canvas (%u bytes)", (unsigned)bytes); return; }

    lvgl_port_lock(0);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    s_canvas = lv_canvas_create(scr);
    lv_canvas_set_buffer(s_canvas, s_buf, CANVAS_PX, CANVAS_PX, LV_COLOR_FORMAT_RGB565);
    /* Slightly above centre so the reply text fits underneath on a round panel. */
    lv_obj_align(s_canvas, LV_ALIGN_CENTER, 0, -(LCD_V_RES / 12));
    s_blink_at_us = esp_timer_get_time() + 2000000;
    lv_timer_create(tick, FRAME_MS, NULL);
    lvgl_port_unlock();
}

void app_avatar_set_state(avatar_state_t s) { s_state = s; }

int app_avatar_current(void) { return s_set; }
const char *app_avatar_current_id(void) { return AVATAR_IDS[s_set]; }

bool app_avatar_select_by_name(const char *name)
{
    for (int i = 0; i < AVATAR_SET_COUNT; i++) {
        if (!strcmp(name, AVATAR_IDS[i])) {
            s_set = i;
            app_config_set("avatar", name);   /* remembered across reboots */
            return true;
        }
    }
    return false;
}

void app_avatar_express(avatar_expr_t e, uint32_t duration_ms)
{
    s_state = AVATAR_STATE_IDLE;
    s_expr_until_us = esp_timer_get_time() + (int64_t)duration_ms * 1000;
    s_expr = e;
}

void app_avatar_love_for(uint32_t duration_ms) { app_avatar_express(EXPR_LOVE, duration_ms); }

void app_avatar_talk_for(uint32_t duration_ms)
{
    s_talk_until_us = esp_timer_get_time() + (int64_t)duration_ms * 1000;
    s_state = AVATAR_STATE_TALKING;
}
