#pragma once
#include <stdbool.h>
#include "esp_err.h"

/* Status messages (short text lines):
 *   wifi:unconfigured | wifi:connecting | wifi:connected:<ip> | wifi:failed
 *   wifi:scanning | ap:<rssi>:<ssid> | wifi:scan_done | wifi:forgot */
typedef void (*app_wifi_status_cb_t)(const char *msg);

void app_wifi_set_status_cb(app_wifi_status_cb_t cb);
void app_wifi_start(void);
bool app_wifi_connected(void);
const char *app_wifi_ip(void);
/* Waits until the clock has been set by NTP (needed for HTTPS). */
bool app_wifi_wait_time(int timeout_ms);
/* Saves the credentials to NVS and (re)connects. */
esp_err_t app_wifi_connect_new(const char *ssid, const char *pass);
void app_wifi_forget(void);
/* Scans in the background and reports each network via the status callback. */
void app_wifi_scan_async(void);
