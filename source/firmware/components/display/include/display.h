#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// Brings up the ILI9341 panel and LVGL. LVGL runs in its own task (via
// esp_lvgl_port); every other task must hold the display lock while touching
// LVGL objects. Requires the shared SPI bus (board_spi_bus_init).
esp_err_t display_init(void);

bool display_lock(uint32_t timeout_ms);
void display_unlock(void);
