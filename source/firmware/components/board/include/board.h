#pragma once

#include "sdkconfig.h"
#include "driver/spi_master.h"
#include "esp_err.h"

// The fixed pin map every OpenIRis build shares. Hardware variants differ in
// what is wired to the mux inputs, which is described by the config file, not
// by a different firmware build.

#define BOARD_SPI_HOST                SPI2_HOST
#define BOARD_SPI_SCLK_GPIO           CONFIG_IRIS_SPI_SCLK_GPIO
#define BOARD_SPI_MOSI_GPIO           CONFIG_IRIS_SPI_MOSI_GPIO
#define BOARD_SPI_MISO_GPIO           CONFIG_IRIS_SPI_MISO_GPIO

#define BOARD_LCD_CS_GPIO             CONFIG_IRIS_LCD_CS_GPIO
#define BOARD_LCD_DC_GPIO             CONFIG_IRIS_LCD_DC_GPIO
#define BOARD_LCD_RESET_GPIO          CONFIG_IRIS_LCD_RESET_GPIO
#define BOARD_LCD_BACKLIGHT_GPIO      CONFIG_IRIS_LCD_BACKLIGHT_GPIO
#define BOARD_LCD_HORIZONTAL_RESOLUTION CONFIG_IRIS_LCD_HORIZONTAL_RESOLUTION
#define BOARD_LCD_VERTICAL_RESOLUTION CONFIG_IRIS_LCD_VERTICAL_RESOLUTION
#define BOARD_LCD_PIXEL_CLOCK_HZ      (CONFIG_IRIS_LCD_PIXEL_CLOCK_MHZ * 1000 * 1000)

// Kconfig leaves disabled bools undefined; turn them into plain true/false.
#ifdef CONFIG_IRIS_LCD_MIRROR_X
#define BOARD_LCD_MIRROR_X            true
#else
#define BOARD_LCD_MIRROR_X            false
#endif

#ifdef CONFIG_IRIS_LCD_MIRROR_Y
#define BOARD_LCD_MIRROR_Y            true
#else
#define BOARD_LCD_MIRROR_Y            false
#endif

#ifdef CONFIG_IRIS_LCD_INVERT_COLORS
#define BOARD_LCD_INVERT_COLORS       true
#else
#define BOARD_LCD_INVERT_COLORS       false
#endif

#ifdef CONFIG_IRIS_LCD_BGR_ORDER
#define BOARD_LCD_BGR_ORDER           true
#else
#define BOARD_LCD_BGR_ORDER           false
#endif

#define BOARD_SD_CS_GPIO              CONFIG_IRIS_SD_CS_GPIO

#define BOARD_MUX_SELECT_0_GPIO       CONFIG_IRIS_MUX_SELECT_0_GPIO
#define BOARD_MUX_SELECT_1_GPIO       CONFIG_IRIS_MUX_SELECT_1_GPIO
#define BOARD_MUX_SELECT_2_GPIO       CONFIG_IRIS_MUX_SELECT_2_GPIO
#define BOARD_MUX_0_OUTPUT_GPIO       CONFIG_IRIS_MUX_0_OUTPUT_GPIO
#define BOARD_MUX_1_OUTPUT_GPIO       CONFIG_IRIS_MUX_1_OUTPUT_GPIO
#define BOARD_MUX_2_OUTPUT_GPIO       CONFIG_IRIS_MUX_2_OUTPUT_GPIO

#define BOARD_ENCODER_A_GPIO          CONFIG_IRIS_ENCODER_A_GPIO
#define BOARD_ENCODER_B_GPIO          CONFIG_IRIS_ENCODER_B_GPIO
#define BOARD_ENCODER_PUSH_GPIO       CONFIG_IRIS_ENCODER_PUSH_GPIO
#define BOARD_ENCODER_STEPS_PER_DETENT CONFIG_IRIS_ENCODER_STEPS_PER_DETENT

#define BOARD_IR_LED_GPIO             CONFIG_IRIS_IR_LED_GPIO

// Initializes the SPI bus shared by the display and the SD card. Must run
// before display_init() and storage_init().
esp_err_t board_spi_bus_init(void);
