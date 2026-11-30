#include "app_ai.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "app_audio.h"
#include "app_avatar.h"
#include "app_config.h"
#include "app_display.h"
#include "app_sound.h"
#include "app_wifi.h"
#include "board_config.h"
#include "cJSON.h"
#include "driver/gpio.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/base64.h"

#define REC_SECONDS   4
#define RESP_MAX      (32 * 1024)

static const char *TAG = "ai";

static void *psram_alloc(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

static void put_le32(uint8_t *p, uint32_t v) { p[0]=v; p[1]=v>>8; p[2]=v>>16; p[3]=v>>24; }

/* Wraps 16-bit mono PCM in a WAV container. */
static uint8_t *make_wav(const int16_t *pcm, size_t samples, size_t *out_len)
{
    size_t data = samples * 2, total = 44 + data;
    uint8_t *w = psram_alloc(total);
    if (!w) return NULL;
    memcpy(w, "RIFF", 4); put_le32(w + 4, 36 + data); memcpy(w + 8, "WAVEfmt ", 8);
    put_le32(w + 16, 16); w[20] = 1; w[21] = 0; w[22] = 1; w[23] = 0;
    put_le32(w + 24, AUDIO_SAMPLE_RATE); put_le32(w + 28, AUDIO_SAMPLE_RATE * 2);
    w[32] = 2; w[33] = 0; w[34] = 16; w[35] = 0;
    memcpy(w + 36, "data", 4); put_le32(w + 40, data);
    memcpy(w + 44, pcm, data);
    *out_len = total;
    return w;
}

static size_t b64_size(size_t n) { return 4 * ((n + 2) / 3); }

/* Appends base64 of src at dst; returns bytes written. */
static size_t b64_put(char *dst, size_t cap, const uint8_t *src, size_t n)
{
    size_t o = 0;
    mbedtls_base64_encode((unsigned char *)dst, cap, &o, src, n);
    return o;
}

/* Sends the request, writes reply text into out. Returns true on success. */
static bool gemini_ask(const char *api_key, const uint8_t *wav, size_t wav_len, char *out, size_t out_cap)
{
    static const char *p1 = "{\"system_instruction\":{\"parts\":[{\"text\":\"" CONFIG_APP_AI_PROMPT
        "\"}]},\"contents\":[{\"parts\":[{\"inline_data\":{\"mime_type\":\"audio/wav\",\"data\":\"";
    static const char *p2 = "\"}},";
    static const char *p5 = "{\"text\":\"Answer the spoken question.\"}]}]}";

    size_t cap = strlen(p1) + b64_size(wav_len) + strlen(p2) + strlen(p5) + 16;
    char *body = psram_alloc(cap);
    char *resp = psram_alloc(RESP_MAX);
    if (!body || !resp) { free(body); free(resp); snprintf(out, out_cap, "Out of memory"); return false; }

    size_t n = 0;
    n += snprintf(body + n, cap - n, "%s", p1);
    n += b64_put(body + n, cap - n, wav, wav_len);
    n += snprintf(body + n, cap - n, "%s", p2);
    n += snprintf(body + n, cap - n, "%s", p5);

    /* Candidate model names: the saved/configured one first, then known aliases. A 404 means the
     * name no longer exists, so try the next one; the one that works is remembered in NVS. */
    char models[3][64];
    int nm = 0;
    char saved[64] = "";
    if (app_config_get("model", saved, sizeof(saved))) strlcpy(models[nm++], saved, sizeof(models[0]));
    static const char *fallbacks[] = { "gemini-flash-latest", "gemini-2.5-flash" };
    for (int i = 0; i < 2; i++) {
        bool dup = false;
        for (int j = 0; j < nm; j++) if (!strcmp(models[j], fallbacks[i])) dup = true;
        if (!dup && nm < 3) strlcpy(models[nm++], fallbacks[i], sizeof(models[0]));
    }

    bool ok = false;
    snprintf(out, out_cap, "Network error");
    for (int mi = 0; mi < nm; mi++) {
        char url[160];
        snprintf(url, sizeof(url),
                 "https://generativelanguage.googleapis.com/v1beta/models/%s:generateContent", models[mi]);
        esp_http_client_config_t cfg = {
            .url = url, .method = HTTP_METHOD_POST, .timeout_ms = 40000,
            .crt_bundle_attach = esp_crt_bundle_attach,
        };
        esp_http_client_handle_t c = esp_http_client_init(&cfg);
        esp_http_client_set_header(c, "Content-Type", "application/json");
        esp_http_client_set_header(c, "x-goog-api-key", api_key);

        int status = 0;
        esp_err_t oe = esp_http_client_open(c, n);
        if (oe != ESP_OK) {
            ESP_LOGE(TAG, "connect failed: %s (free internal heap %u)", esp_err_to_name(oe),
                     (unsigned)esp_get_free_internal_heap_size());
            snprintf(out, out_cap, "Can't reach Google\n(%s)", esp_err_to_name(oe));
        }
        if (oe == ESP_OK) {
            int w = esp_http_client_write(c, body, n);
            if (w != (int)n) {
                ESP_LOGE(TAG, "upload %d of %u bytes", w, (unsigned)n);
                snprintf(out, out_cap, "Upload failed");
            }
            int hl = (w == (int)n) ? (int)esp_http_client_fetch_headers(c) : -1;
            if (w == (int)n && hl < 0) {
                ESP_LOGE(TAG, "no response headers");
                snprintf(out, out_cap, "No reply from Google");
            }
            if (w == (int)n && hl >= 0) {
                status = esp_http_client_get_status_code(c);
                int total = 0, r;
                while (total < RESP_MAX - 1 &&
                       (r = esp_http_client_read(c, resp + total, RESP_MAX - 1 - total)) > 0) total += r;
                resp[total] = 0;
                cJSON *root = cJSON_Parse(resp);
                if (status == 200) {
                    cJSON *t = cJSON_GetObjectItem(
                        cJSON_GetArrayItem(cJSON_GetObjectItem(
                            cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(root, "candidates"), 0),
                                                "content"), "parts"), 0), "text");
                    if (cJSON_IsString(t)) { strlcpy(out, t->valuestring, out_cap); ok = true; }
                    else snprintf(out, out_cap, "No text in reply");
                } else {
                    ESP_LOGE(TAG, "HTTP %d (%s): %.300s", status, models[mi], resp);
                    cJSON *msg = cJSON_GetObjectItem(cJSON_GetObjectItem(root, "error"), "message");
                    snprintf(out, out_cap, "Gemini error %d\n%.90s", status,
                             cJSON_IsString(msg) ? msg->valuestring : "");
                }
                cJSON_Delete(root);
            }
        }
        esp_http_client_cleanup(c);
        if (ok) {
            if (strcmp(models[mi], saved) != 0) {
                ESP_LOGI(TAG, "model %s works, remembering it", models[mi]);
                app_config_set("model", models[mi]);
            }
            break;
        }
        if (status != 404) break;                        /* only an unknown model tries the next name */
        ESP_LOGW(TAG, "model %s not found, trying the next one", models[mi]);
    }
    free(body); free(resp);
    return ok;
}

static void run_query(void)
{
    if (!app_wifi_connected()) { app_display_set_reply("No WiFi"); return; }
    char key[96];
    if (!app_config_get("gkey", key, sizeof(key))) { app_display_set_reply("Set the Gemini key\nin the app"); return; }

    if (!app_wifi_wait_time(0)) {
        app_display_set_reply("Syncing the clock...");
        if (!app_wifi_wait_time(10000)) {
            ESP_LOGE(TAG, "clock not set (NTP unreachable?)");
            app_display_set_reply("Can't get the time.\nCheck the internet.");
            return;
        }
    }

    size_t n = REC_SECONDS * AUDIO_SAMPLE_RATE;
    int16_t *pcm = psram_alloc(n * sizeof(int16_t));
    if (!pcm) { app_display_set_reply("Out of memory"); return; }

    app_display_set_reply("Listening...");
    app_avatar_set_state(AVATAR_STATE_LISTENING);
    app_sound_play(SND_LISTEN, 0);
    app_sound_wait();               /* don't record our own beep */
    app_audio_record(pcm, n);

    app_display_set_reply("Thinking...");
    app_avatar_set_state(AVATAR_STATE_THINKING);

    size_t wav_len;
    uint8_t *wav = make_wav(pcm, n, &wav_len);
    free(pcm);

    char reply[512];
    if (wav) gemini_ask(key, wav, wav_len, reply, sizeof(reply));
    else snprintf(reply, sizeof(reply), "Out of memory");
    free(wav);

    ESP_LOGI(TAG, "reply: %s", reply);
    app_display_set_reply(reply);
    uint32_t ms = strlen(reply) * 60;
    ms = ms < 1200 ? 1200 : (ms > 8000 ? 8000 : ms);
    app_avatar_talk_for(ms);
    app_sound_play(SND_TALK, ms);
}

static void ai_task(void *arg)
{
    gpio_config_t g = { .pin_bit_mask = 1ULL << PIN_BOOT_BUTTON, .mode = GPIO_MODE_INPUT,
                        .pull_up_en = GPIO_PULLUP_ENABLE };
    gpio_config(&g);
    for (;;) {
        if (gpio_get_level(PIN_BOOT_BUTTON) == 0) {
            vTaskDelay(pdMS_TO_TICKS(30));
            if (gpio_get_level(PIN_BOOT_BUTTON) == 0) {
                run_query();
                while (gpio_get_level(PIN_BOOT_BUTTON) == 0) vTaskDelay(pdMS_TO_TICKS(50));
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void app_ai_start(void)
{
    xTaskCreatePinnedToCore(ai_task, "ai", 10240, NULL, 3, NULL, 0);
}
