#include "app_config.h"
#include <string.h>
#include "nvs.h"

#define NS "app"

static const char *fallback(const char *key)
{
    if (!strcmp(key, "ssid")) return CONFIG_APP_WIFI_SSID;
    if (!strcmp(key, "pass")) return CONFIG_APP_WIFI_PASSWORD;
    if (!strcmp(key, "gkey")) return CONFIG_APP_GEMINI_API_KEY;
    if (!strcmp(key, "model")) return CONFIG_APP_GEMINI_MODEL;
    return "";
}

bool app_config_get(const char *key, char *out, size_t cap)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK) {
        size_t len = cap;
        esp_err_t e = nvs_get_str(h, key, out, &len);
        nvs_close(h);
        if (e == ESP_OK && out[0]) return true;
    }
    const char *f = fallback(key);
    if (f && *f) { strlcpy(out, f, cap); return true; }
    out[0] = 0;
    return false;
}

esp_err_t app_config_set(const char *key, const char *val)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_set_str(h, key, val);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}

esp_err_t app_config_erase(const char *key)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK) return e;
    e = nvs_erase_key(h, key);
    if (e == ESP_OK || e == ESP_ERR_NVS_NOT_FOUND) { nvs_commit(h); e = ESP_OK; }
    nvs_close(h);
    return e;
}
