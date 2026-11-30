#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "app_ai.h"
#include "app_audio.h"
#include "app_avatar.h"
#include "app_ble.h"
#include "app_board.h"
#include "app_display.h"
#include "app_prov.h"
#include "app_sound.h"
#include "app_wifi.h"

static const char *TAG = "main";

void app_main(void)
{
    esp_err_t r = nvs_flash_init();
    if (r == ESP_ERR_NVS_NO_FREE_PAGES || r == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        r = nvs_flash_init();
    }
    ESP_ERROR_CHECK(r);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    app_board_init();
    app_display_start();
    app_avatar_start();
    app_prov_init();
    app_wifi_start();
    app_ble_start(app_prov_on_cmd);
    app_audio_start();
    app_sound_start();
    app_sound_play(SND_BOOT, 0);
    app_avatar_express(EXPR_SMILE, 2500);   /* greet with a smile */
    app_ai_start();

    for (;;) {
        char s[64];
        snprintf(s, sizeof(s), "wifi=%d mic=%d heap=%uK", app_wifi_connected(), app_audio_level(),
                 (unsigned)(esp_get_free_internal_heap_size() / 1024));
        app_ble_set_status(s);
        ESP_LOGI(TAG, "%s", s);
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
