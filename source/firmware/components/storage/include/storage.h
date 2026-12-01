#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define STORAGE_SD_MOUNT_POINT    "/sdcard"
#define STORAGE_FLASH_MOUNT_POINT "/flash"
#define STORAGE_CONFIG_FILE_NAME  "remote.bin"
#define STORAGE_MAX_CONFIG_SIZE   (128 * 1024)

// Mounts the SD card (if one is inserted) and the internal LittleFS partition.
// Requires the shared SPI bus (board_spi_bus_init). A missing card is not an
// error; a flash mount failure is.
esp_err_t storage_init(void);

bool storage_sd_mounted(void);

// Reads remote.bin from the SD card if present there, otherwise from flash.
// On success the caller owns `*buffer_output` and must free() it.
esp_err_t storage_read_config(uint8_t **buffer_output, size_t *length_output, const char **source_output);

// Writes remote.bin to the SD card when one is mounted, otherwise to flash, so
// the next boot reads back exactly what was written.
esp_err_t storage_write_config(const uint8_t *data, size_t length, const char **destination_output);
