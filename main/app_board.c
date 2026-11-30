#include "app_board.h"
#include "board_config.h"
#include "esp_log.h"

static const char *TAG = "board";
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_axp;

static void axp_write(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = { reg, val };
    esp_err_t e = i2c_master_transmit(s_axp, buf, sizeof(buf), 100);
    if (e != ESP_OK) ESP_LOGW(TAG, "AXP2101 write 0x%02x failed: %s", reg, esp_err_to_name(e));
}

void app_board_init(void)
{
    i2c_master_bus_config_t cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &s_bus));

    i2c_device_config_t dev = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = AXP2101_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(s_bus, &dev, &s_axp));

    /* Same power sequence the board vendor firmware uses. */
    axp_write(0x22, 0b110);               /* PWRON > OFFLEVEL as power-off source */
    axp_write(0x27, 0x10);                /* hold 4 s to power off */
    axp_write(0x80, 0x01);                /* disable all DCs but DC1 */
    axp_write(0x90, 0x00);                /* disable all LDOs */
    axp_write(0x91, 0x00);
    axp_write(0x82, (3300 - 1500) / 100); /* DC1 = 3.3 V */
    axp_write(0x92, (3300 - 500) / 100);  /* ALDO1 = 3.3 V */
    axp_write(0x90, 0x01);                /* enable ALDO1 (mic supply) */
    axp_write(0x64, 0x02);                /* charge target 4.1 V */
    axp_write(0x61, 0x02);                /* precharge 50 mA */
    axp_write(0x62, 0x08);                /* charge current 200 mA */
    axp_write(0x63, 0x01);                /* termination current 25 mA */
    ESP_LOGI(TAG, "I2C + AXP2101 ready");
}

i2c_master_bus_handle_t app_board_i2c(void) { return s_bus; }
