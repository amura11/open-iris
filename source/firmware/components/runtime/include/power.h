#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "config.h"

// Assumed power state of each device. IR is one-way, so this is the firmware's
// best belief, not ground truth; it can drift if the user uses another remote.
typedef enum
{
    IRIS_POWER_UNKNOWN = 0,
    IRIS_POWER_OFF     = 1,
    IRIS_POWER_ON      = 2,
} iris_power_state_t;

typedef struct
{
    iris_device_id_t device_id;
    iris_power_state_t state;
} iris_device_power_t;

typedef struct
{
    iris_device_power_t *entries;  // one per power-managed device in the config
    uint16_t entry_count;
} iris_power_tracker_t;

esp_err_t iris_power_tracker_init(iris_power_tracker_t *tracker, const iris_config_t *config);
void iris_power_tracker_free(iris_power_tracker_t *tracker);

// Returns IRIS_POWER_UNKNOWN for devices that are not power-managed.
iris_power_state_t iris_power_tracker_get(const iris_power_tracker_t *tracker, iris_device_id_t device_id);
void iris_power_tracker_set(iris_power_tracker_t *tracker, iris_device_id_t device_id, iris_power_state_t state);
