#include "display.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_lcd_ili9341.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

static const char *TAG = "display";

#define DISPLAY_BUFFER_LINES 40

esp_err_t display_init(void)
{
    if (BOARD_LCD_BACKLIGHT_GPIO >= 0) {
        gpio_config_t backlight_config = {
            .pin_bit_mask = 1ULL << BOARD_LCD_BACKLIGHT_GPIO,
            .mode         = GPIO_MODE_OUTPUT,
        };
        gpio_config(&backlight_config);
        gpio_set_level(BOARD_LCD_BACKLIGHT_GPIO, 0);
    }

    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num       = BOARD_LCD_DC_GPIO,
        .cs_gpio_num       = BOARD_LCD_CS_GPIO,
        .pclk_hz           = BOARD_LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits      = 8,
        .lcd_param_bits    = 8,
        .spi_mode          = 0,
        .trans_queue_depth = 10,
    };

    esp_err_t error = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BOARD_SPI_HOST, &io_config, &io_handle);

    if (error != ESP_OK) {
        return error;
    }

    esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BOARD_LCD_RESET_GPIO,
        .rgb_ele_order  = BOARD_LCD_BGR_ORDER ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };

    error = esp_lcd_new_panel_ili9341(io_handle, &panel_config, &panel_handle);

    if (error != ESP_OK) {
        return error;
    }

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, BOARD_LCD_INVERT_COLORS));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

    const lvgl_port_cfg_t port_config = ESP_LVGL_PORT_INIT_CONFIG();
    error = lvgl_port_init(&port_config);

    if (error != ESP_OK) {
        return error;
    }

    const lvgl_port_display_cfg_t display_config = {
        .io_handle     = io_handle,
        .panel_handle  = panel_handle,
        .buffer_size   = BOARD_LCD_HORIZONTAL_RESOLUTION * DISPLAY_BUFFER_LINES,
        .double_buffer = true,
        .hres          = BOARD_LCD_HORIZONTAL_RESOLUTION,
        .vres          = BOARD_LCD_VERTICAL_RESOLUTION,
        .monochrome    = false,
        .color_format  = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy  = false,
            .mirror_x = BOARD_LCD_MIRROR_X,
            .mirror_y = BOARD_LCD_MIRROR_Y,
        },
        .flags = {
            .buff_dma   = true,
            .swap_bytes = true,  // ILI9341 expects big-endian RGB565
        },
    };

    if (!lvgl_port_add_disp(&display_config)) {
        ESP_LOGE(TAG, "failed to register display with LVGL");
        return ESP_FAIL;
    }

    if (BOARD_LCD_BACKLIGHT_GPIO >= 0) {
        gpio_set_level(BOARD_LCD_BACKLIGHT_GPIO, 1);
    }

    ESP_LOGI(TAG, "ILI9341 %dx%d ready", BOARD_LCD_HORIZONTAL_RESOLUTION, BOARD_LCD_VERTICAL_RESOLUTION);

    return ESP_OK;
}

bool display_lock(uint32_t timeout_ms)
{
    return lvgl_port_lock(timeout_ms);
}

void display_unlock(void)
{
    lvgl_port_unlock();
}
