#pragma once
#include "driver/i2c_master.h"

/* Brings up the shared I2C bus and the AXP2101 power rails (mic supply etc.). */
void app_board_init(void);
i2c_master_bus_handle_t app_board_i2c(void);
