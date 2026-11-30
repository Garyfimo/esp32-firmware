idf_component_register(
    SRCS "main.c" "app_board.c" "app_wifi.c" "app_ble.c" "app_display.c" "app_audio.c"
         "app_ai.c" "app_config.c" "app_sound.c" "app_prov.c" "app_avatar.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_driver_spi esp_lcd
                  esp_wifi esp_event esp_netif nvs_flash bt esp_timer
                  esp_http_client esp-tls mbedtls)
