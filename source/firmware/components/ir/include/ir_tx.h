#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t ir_tx_init(int gpio);

// Blocks until the frame (and any protocol-mandated repeats) has been sent.
esp_err_t ir_tx_send(uint8_t protocol, uint64_t code, bool is_repeat);
