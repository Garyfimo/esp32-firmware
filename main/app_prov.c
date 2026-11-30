#include "app_prov.h"
#include <stdio.h>
#include <string.h>
#include "app_avatar.h"
#include "app_ble.h"
#include "app_config.h"
#include "app_display.h"
#include "app_sound.h"
#include "app_wifi.h"
#include "esp_log.h"

static const char *TAG = "prov";
static char s_ssid[33];
static char s_pass[65];

static void notify_key_state(void)
{
    char k[80];
    app_ble_notify(app_config_get("gkey", k, sizeof(k)) ? "key:set" : "key:missing");
}

static void on_wifi_status(const char *m)
{
    app_ble_notify(m);
    if (!strncmp(m, "wifi:connecting", 15)) app_display_set_reply("Connecting to WiFi...");
    else if (!strncmp(m, "wifi:connected", 14)) app_display_set_reply("WiFi connected.\nPress BOOT to ask");
    else if (!strcmp(m, "wifi:failed")) app_display_set_reply("WiFi failed.\nCheck the password in the app");
    else if (!strcmp(m, "wifi:unconfigured")) app_display_set_reply("Open the app to\nset up WiFi");
}

void app_prov_init(void) { app_wifi_set_status_cb(on_wifi_status); }

void app_prov_on_cmd(const char *cmd)
{
    ESP_LOGI(TAG, "cmd: %.8s%s", cmd, strlen(cmd) > 8 ? "..." : ""); /* never log secrets in full */
    if (!strcmp(cmd, "scan")) {
        app_wifi_scan_async();
    } else if (!strncmp(cmd, "ssid=", 5)) {
        strlcpy(s_ssid, cmd + 5, sizeof(s_ssid));
    } else if (!strncmp(cmd, "pass=", 5)) {
        strlcpy(s_pass, cmd + 5, sizeof(s_pass));
    } else if (!strcmp(cmd, "connect")) {
        if (app_wifi_connect_new(s_ssid, s_pass) != ESP_OK) app_ble_notify("wifi:failed");
        memset(s_pass, 0, sizeof(s_pass));
    } else if (!strncmp(cmd, "gkey=", 5)) {
        app_config_set("gkey", cmd + 5);
        notify_key_state();
    } else if (!strcmp(cmd, "status")) {
        char m[40];
        if (app_wifi_connected()) snprintf(m, sizeof(m), "wifi:connected:%s", app_wifi_ip());
        else snprintf(m, sizeof(m), "wifi:disconnected");
        app_ble_notify(m);
        notify_key_state();
        snprintf(m, sizeof(m), "avatar:%s", app_avatar_current_id());
        app_ble_notify(m);
    } else if (!strcmp(cmd, "forget")) {
        app_wifi_forget();
    } else if (!strncmp(cmd, "expr=", 5)) {
        const char *e = cmd + 5;
        if (!strcmp(e, "smile"))       { app_avatar_express(EXPR_SMILE, 5000);  app_sound_play(SND_SMILE, 0); }
        else if (!strcmp(e, "cry"))    { app_avatar_express(EXPR_CRY, 6000);    app_sound_play(SND_CRY, 0); }
        else if (!strcmp(e, "love"))   { app_avatar_express(EXPR_LOVE, 5000);   app_sound_play(SND_LOVE, 0); }
        else if (!strcmp(e, "listen")) { app_avatar_express(EXPR_LISTEN, 4000); app_sound_play(SND_LISTEN, 0); }
        else if (!strcmp(e, "speak"))  { app_avatar_express(EXPR_SPEAK, 3000);  app_sound_play(SND_TALK, 3000); }
        else if (!strcmp(e, "idle"))   { app_avatar_express(EXPR_NONE, 0); }
    } else if (!strncmp(cmd, "model=", 6)) {
        app_config_set("model", cmd + 6);
    } else if (!strncmp(cmd, "avatar=", 7)) {
        char m[32];
        if (app_avatar_select_by_name(cmd + 7)) {
            snprintf(m, sizeof(m), "avatar:%s", app_avatar_current_id());
            app_sound_play(SND_BOOT, 0);   /* preview the new voice (no hearts) */
        } else {
            snprintf(m, sizeof(m), "avatar:error");
        }
        app_ble_notify(m);
    } else if (!strcmp(cmd, "love")) {
        app_avatar_love_for(4000);
        app_sound_play(SND_LOVE, 0);
    } else if (!strcmp(cmd, "cluck")) {
        app_avatar_talk_for(1800);
        app_sound_play(SND_TALK, 1800);
    } else if (!strcmp(cmd, "ping")) {
        app_ble_notify("pong");
    }
}
