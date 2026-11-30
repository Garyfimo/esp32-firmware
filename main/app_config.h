#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/* Small persistent string store (NVS). Keys: "ssid", "pass", "gkey" (Gemini API key).
 * If a key is unset, falls back to the Kconfig value (empty by default). */
bool app_config_get(const char *key, char *out, size_t cap);
esp_err_t app_config_set(const char *key, const char *val);
esp_err_t app_config_erase(const char *key);
