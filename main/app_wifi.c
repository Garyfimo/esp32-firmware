#include "app_wifi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app_config.h"
#include <time.h>
#include "esp_event.h"
#include "esp_netif_sntp.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "wifi";
static volatile bool s_connected;
static bool s_have_creds;
static bool s_sntp_started;
static volatile bool s_scanning;
static int s_fail;
static char s_ip[16];
static app_wifi_status_cb_t s_cb;
static esp_timer_handle_t s_retry;

static void emit(const char *msg)
{
    ESP_LOGI(TAG, "%s", msg);
    if (s_cb) s_cb(msg);
}

static void retry_cb(void *arg) { esp_wifi_connect(); }

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_have_creds) { emit("wifi:connecting"); esp_wifi_connect(); }
        else emit("wifi:unconfigured");
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *d = data;
        s_connected = false;
        s_ip[0] = 0;
        if (!s_have_creds || d->reason == WIFI_REASON_ASSOC_LEAVE) return;
        s_fail++;
        ESP_LOGW(TAG, "disconnected (reason %d), attempt %d", d->reason, s_fail);
        if (s_fail == 3) emit("wifi:failed");
        if (s_fail < 3) esp_wifi_connect();
        else esp_timer_start_once(s_retry, 8 * 1000000LL); /* keep trying slowly */
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = data;
        snprintf(s_ip, sizeof(s_ip), IPSTR, IP2STR(&e->ip_info.ip));
        s_fail = 0;
        s_connected = true;
        if (!s_sntp_started) {            /* certificates can only be checked with the right date */
            esp_sntp_config_t sc = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
            if (esp_netif_sntp_init(&sc) == ESP_OK) s_sntp_started = true;
        }
        char m[40];
        snprintf(m, sizeof(m), "wifi:connected:%s", s_ip);
        emit(m);
    }
}

static void apply_config(const char *ssid, const char *pass)
{
    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.sta.ssid, ssid, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, pass, sizeof(wc.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
}

void app_wifi_set_status_cb(app_wifi_status_cb_t cb) { s_cb = cb; }

void app_wifi_start(void)
{
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL));
    esp_timer_create_args_t ta = { .callback = retry_cb, .name = "wifi_retry" };
    ESP_ERROR_CHECK(esp_timer_create(&ta, &s_retry));

    char ssid[33], pass[65];
    s_have_creds = app_config_get("ssid", ssid, sizeof(ssid));
    if (s_have_creds) {
        app_config_get("pass", pass, sizeof(pass));
        apply_config(ssid, pass);
    }
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
}

bool app_wifi_connected(void) { return s_connected; }

bool app_wifi_wait_time(int timeout_ms)
{
    for (int waited = 0; waited <= timeout_ms; waited += 200) {
        if (time(NULL) > 1700000000) return true;   /* clock is set (after Nov 2023) */
        vTaskDelay(pdMS_TO_TICKS(200));
    }
    return false;
}
const char *app_wifi_ip(void) { return s_ip; }

esp_err_t app_wifi_connect_new(const char *ssid, const char *pass)
{
    if (!ssid || !*ssid) return ESP_ERR_INVALID_ARG;
    if (!pass) pass = "";
    app_config_set("ssid", ssid);
    app_config_set("pass", pass);
    esp_timer_stop(s_retry);
    s_have_creds = true;
    s_fail = 0;
    esp_wifi_disconnect();
    apply_config(ssid, pass);
    emit("wifi:connecting");
    return esp_wifi_connect();
}

void app_wifi_forget(void)
{
    app_config_erase("ssid");
    app_config_erase("pass");
    s_have_creds = false;
    esp_timer_stop(s_retry);
    esp_wifi_disconnect();
    emit("wifi:forgot");
    emit("wifi:unconfigured");
}

static void scan_task(void *arg)
{
    emit("wifi:scanning");
    wifi_scan_config_t sc = { 0 };
    if (esp_wifi_scan_start(&sc, true) == ESP_OK) {
        uint16_t n = 16;
        wifi_ap_record_t *r = malloc(sizeof(*r) * n);
        if (r && esp_wifi_scan_get_ap_records(&n, r) == ESP_OK) {
            for (int i = 0; i < n; i++) {
                const char *s = (const char *)r[i].ssid;
                if (!s[0]) continue;
                bool dup = false;
                for (int j = 0; j < i; j++) if (!strcmp(s, (const char *)r[j].ssid)) dup = true;
                if (dup) continue;
                char m[48];
                snprintf(m, sizeof(m), "ap:%d:%s", r[i].rssi, s);
                emit(m);
                vTaskDelay(pdMS_TO_TICKS(40));
            }
        }
        free(r);
    } else {
        ESP_LOGW(TAG, "scan failed");
    }
    emit("wifi:scan_done");
    s_scanning = false;
    vTaskDelete(NULL);
}

void app_wifi_scan_async(void)
{
    if (s_scanning) return;
    s_scanning = true;
    xTaskCreate(scan_task, "wifi_scan", 4096, NULL, 3, NULL);
}
