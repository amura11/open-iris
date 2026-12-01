#pragma once

#include "iris_types.h"
#include "button_codes.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

// Scans the mux-wired buttons and the rotary encoder, maps physical inputs to
// logical buttons using the config's hardware table, and posts debounced
// iris_button_event_t values to `event_queue`.
esp_err_t input_start(const iris_hardware_t *hardware, QueueHandle_t event_queue);
