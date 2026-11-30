#pragma once
#include "driver/gpio.h"
#include "driver/spi_master.h"

/* Waveshare ESP32-S3-Touch-AMOLED-1.75 (466x466 round AMOLED, CO5300 over QSPI).
 * Pin map taken from the xiaozhi-esp32 board config for this board. */

/* Display */
#define LCD_HOST          SPI2_HOST
#define LCD_H_RES         466
#define LCD_V_RES         466
#define PIN_LCD_CS        GPIO_NUM_12
#define PIN_LCD_PCLK      GPIO_NUM_38
#define PIN_LCD_D0        GPIO_NUM_4
#define PIN_LCD_D1        GPIO_NUM_5
#define PIN_LCD_D2        GPIO_NUM_6
#define PIN_LCD_D3        GPIO_NUM_7
#define PIN_LCD_RST       GPIO_NUM_39

/* Shared I2C bus: AXP2101 PMIC (0x34), ES8311 DAC, ES7210 mic ADC, touch, IO expander */
#define PIN_I2C_SDA       GPIO_NUM_15
#define PIN_I2C_SCL       GPIO_NUM_14
#define AXP2101_ADDR      0x34

/* Audio (ES7210 mic ADC + ES8311 speaker DAC share one I2S bus) */
#define AUDIO_SAMPLE_RATE 24000
#define PIN_I2S_MCLK      GPIO_NUM_42
#define PIN_I2S_WS        GPIO_NUM_45
#define PIN_I2S_BCLK      GPIO_NUM_9
#define PIN_I2S_DIN       GPIO_NUM_10
#define PIN_I2S_DOUT      GPIO_NUM_8
#define PIN_AUDIO_PA      GPIO_NUM_46

#define AUDIO_VOLUME      70   /* speaker volume 0..100 */

#define PIN_BOOT_BUTTON   GPIO_NUM_0
