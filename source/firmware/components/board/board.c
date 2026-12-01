#include "board.h"

esp_err_t board_spi_bus_init(void)
{
    spi_bus_config_t bus_config = {
        .sclk_io_num     = BOARD_SPI_SCLK_GPIO,
        .mosi_io_num     = BOARD_SPI_MOSI_GPIO,
        .miso_io_num     = BOARD_SPI_MISO_GPIO,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = BOARD_LCD_HORIZONTAL_RESOLUTION * 40 * sizeof(uint16_t),
    };

    return spi_bus_initialize(BOARD_SPI_HOST, &bus_config, SPI_DMA_CH_AUTO);
}
