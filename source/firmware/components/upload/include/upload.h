#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

// Validates an uploaded file before it is written. Return ESP_OK to accept.
typedef esp_err_t (*upload_validate_fn_t)(const uint8_t *data, size_t length);

// Stores an accepted file. On success the upload task restarts the device.
typedef esp_err_t (*upload_store_fn_t)(const uint8_t *data, size_t length);

// Listens on the console UART for the protocol described in upload_protocol.h.
esp_err_t upload_start(uint8_t config_format_version, upload_validate_fn_t validate, upload_store_fn_t store);
