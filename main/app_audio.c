#include "app_audio.h"
#include <math.h>
#include <stdbool.h>
#include "app_board.h"
#include "board_config.h"
#include "driver/i2s_std.h"
#include "driver/i2s_tdm.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "audio";
static esp_codec_dev_handle_t s_in;
static esp_codec_dev_handle_t s_out;
static volatile int s_level;
static int16_t *s_cap;
static size_t s_cap_max;
static volatile size_t s_cap_len;
static volatile bool s_cap_active;

static void audio_task(void *arg)
{
    static int16_t buf[480]; /* 20 ms @ 24 kHz */
    for (;;) {
        if (esp_codec_dev_read(s_in, buf, sizeof(buf)) != ESP_CODEC_DEV_OK) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        int count = sizeof(buf) / sizeof(buf[0]);
        double acc = 0;
        for (int i = 0; i < count; i++) {
            acc += (double)buf[i] * buf[i];
            if (s_cap_active) {
                s_cap[s_cap_len++] = buf[i];
                if (s_cap_len >= s_cap_max) s_cap_active = false;
            }
        }
        s_level = (int)sqrt(acc / count);
        /* TODO: feed samples to keyword spotting / wake-word model here. */
    }
}

void app_audio_start(void)
{
    /* The ES8311 (speaker) and ES7210 (mics) share one I2S bus: TX standard, RX TDM. */
    i2s_chan_handle_t tx = NULL, rx = NULL;
    i2s_chan_config_t cc = {
        .id = I2S_NUM_0, .role = I2S_ROLE_MASTER,
        .dma_desc_num = 6, .dma_frame_num = 240,
        .auto_clear_after_cb = true, .auto_clear_before_cb = false, .intr_priority = 0,
    };
    ESP_ERROR_CHECK(i2s_new_channel(&cc, &tx, &rx));

    i2s_std_config_t std = {
        .clk_cfg = { .sample_rate_hz = AUDIO_SAMPLE_RATE, .clk_src = I2S_CLK_SRC_DEFAULT,
                     .ext_clk_freq_hz = 0, .mclk_multiple = I2S_MCLK_MULTIPLE_256 },
        .slot_cfg = { .data_bit_width = I2S_DATA_BIT_WIDTH_16BIT, .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
                      .slot_mode = I2S_SLOT_MODE_STEREO, .slot_mask = I2S_STD_SLOT_BOTH,
                      .ws_width = I2S_DATA_BIT_WIDTH_16BIT, .ws_pol = false, .bit_shift = true,
                      .left_align = true, .big_endian = false, .bit_order_lsb = false },
        .gpio_cfg = { .mclk = PIN_I2S_MCLK, .bclk = PIN_I2S_BCLK, .ws = PIN_I2S_WS,
                      .dout = PIN_I2S_DOUT, .din = I2S_GPIO_UNUSED },
    };
    i2s_tdm_config_t tdm = {
        .clk_cfg = { .sample_rate_hz = AUDIO_SAMPLE_RATE, .clk_src = I2S_CLK_SRC_DEFAULT,
                     .ext_clk_freq_hz = 0, .mclk_multiple = I2S_MCLK_MULTIPLE_256, .bclk_div = 8 },
        .slot_cfg = { .data_bit_width = I2S_DATA_BIT_WIDTH_16BIT, .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
                      .slot_mode = I2S_SLOT_MODE_STEREO,
                      .slot_mask = I2S_TDM_SLOT0 | I2S_TDM_SLOT1 | I2S_TDM_SLOT2 | I2S_TDM_SLOT3,
                      .ws_width = I2S_TDM_AUTO_WS_WIDTH, .ws_pol = false, .bit_shift = true,
                      .left_align = false, .big_endian = false, .bit_order_lsb = false,
                      .skip_mask = false, .total_slot = I2S_TDM_AUTO_SLOT_NUM },
        .gpio_cfg = { .mclk = PIN_I2S_MCLK, .bclk = PIN_I2S_BCLK, .ws = PIN_I2S_WS,
                      .dout = I2S_GPIO_UNUSED, .din = PIN_I2S_DIN },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx, &std));
    ESP_ERROR_CHECK(i2s_channel_init_tdm_mode(rx, &tdm));
    ESP_ERROR_CHECK(i2s_channel_enable(tx));
    ESP_ERROR_CHECK(i2s_channel_enable(rx));

    audio_codec_i2s_cfg_t i2s_cfg = { .port = I2S_NUM_0, .rx_handle = rx, .tx_handle = tx };
    const audio_codec_data_if_t *data_if = audio_codec_new_i2s_data(&i2s_cfg);
    assert(data_if);

    /* Speaker: ES8311 DAC + power amp on PIN_AUDIO_PA (switched by the codec driver). */
    audio_codec_i2c_cfg_t out_i2c = { .port = I2C_NUM_0, .addr = ES8311_CODEC_DEFAULT_ADDR,
                                      .bus_handle = app_board_i2c() };
    const audio_codec_ctrl_if_t *out_ctrl = audio_codec_new_i2c_ctrl(&out_i2c);
    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    assert(out_ctrl && gpio_if);
    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = out_ctrl, .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = PIN_AUDIO_PA, .use_mclk = true,
        .hw_gain = { .pa_voltage = 5.0, .codec_dac_voltage = 3.3 },
    };
    const audio_codec_if_t *out_codec = es8311_codec_new(&es8311_cfg);
    assert(out_codec);
    esp_codec_dev_cfg_t out_cfg = { .dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = out_codec, .data_if = data_if };
    s_out = esp_codec_dev_new(&out_cfg);
    assert(s_out);
    esp_codec_dev_sample_info_t ofs = { .bits_per_sample = 16, .channel = 1, .sample_rate = AUDIO_SAMPLE_RATE };
    if (esp_codec_dev_open(s_out, &ofs) == ESP_CODEC_DEV_OK) esp_codec_dev_set_out_vol(s_out, AUDIO_VOLUME);
    else ESP_LOGW(TAG, "speaker open failed");

    audio_codec_i2c_cfg_t i2c_cfg = { .port = I2C_NUM_0, .addr = ES7210_CODEC_DEFAULT_ADDR,
                                      .bus_handle = app_board_i2c() };
    const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    assert(ctrl_if);

    es7210_codec_cfg_t es_cfg = {
        .ctrl_if = ctrl_if,
        .mic_selected = ES7210_SEL_MIC1 | ES7210_SEL_MIC2 | ES7210_SEL_MIC3 | ES7210_SEL_MIC4,
    };
    const audio_codec_if_t *codec_if = es7210_codec_new(&es_cfg);
    assert(codec_if);

    esp_codec_dev_cfg_t dev_cfg = { .dev_type = ESP_CODEC_DEV_TYPE_IN, .codec_if = codec_if, .data_if = data_if };
    s_in = esp_codec_dev_new(&dev_cfg);
    assert(s_in);

    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16, .channel = 4,
        .channel_mask = ESP_CODEC_DEV_MAKE_CHANNEL_MASK(0), /* first mic only -> mono */
        .sample_rate = AUDIO_SAMPLE_RATE,
    };
    ESP_ERROR_CHECK(esp_codec_dev_open(s_in, &fs) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL);
    esp_codec_dev_set_in_channel_gain(s_in, ESP_CODEC_DEV_MAKE_CHANNEL_MASK(0), 30.0f);

    xTaskCreatePinnedToCore(audio_task, "audio", 4096, NULL, 6, NULL, 1);
    ESP_LOGI(TAG, "mic running @%d Hz", AUDIO_SAMPLE_RATE);
}

int app_audio_level(void) { return s_level; }

void app_audio_play(const int16_t *samples, size_t count)
{
    if (s_out) esp_codec_dev_write(s_out, (void *)samples, count * sizeof(int16_t));
}

void app_audio_record(int16_t *dst, size_t max_samples)
{
    s_cap = dst; s_cap_max = max_samples; s_cap_len = 0; s_cap_active = true;
    while (s_cap_active) vTaskDelay(pdMS_TO_TICKS(20));
}
