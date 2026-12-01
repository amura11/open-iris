#include "power.h"
#include <stdlib.h>

esp_err_t iris_power_tracker_init(iris_power_tracker_t *tracker, const iris_config_t *config)
{
    tracker->entries     = NULL;
    tracker->entry_count = 0;

    uint16_t device_count = iris_config_get_device_count(config);
    uint16_t managed_count = 0;

    for (uint16_t device_index = 0; device_index < device_count; device_index++) {
        if (iris_config_get_device_at(config, device_index)->power_mode != IRIS_POWER_MODE_NONE) {
            managed_count++;
        }
    }

    if (managed_count == 0) {
        return ESP_OK;
    }

    tracker->entries = calloc(managed_count, sizeof(iris_device_power_t));

    if (!tracker->entries) {
        return ESP_ERR_NO_MEM;
    }

    for (uint16_t device_index = 0; device_index < device_count; device_index++) {
        const iris_device_t *device = iris_config_get_device_at(config, device_index);

        if (device->power_mode != IRIS_POWER_MODE_NONE) {
            tracker->entries[tracker->entry_count].device_id = device->id;
            tracker->entries[tracker->entry_count].state     = IRIS_POWER_UNKNOWN;
            tracker->entry_count++;
        }
    }

    return ESP_OK;
}

void iris_power_tracker_free(iris_power_tracker_t *tracker)
{
    free(tracker->entries);
    tracker->entries     = NULL;
    tracker->entry_count = 0;
}

static iris_device_power_t *find_entry(const iris_power_tracker_t *tracker, iris_device_id_t device_id)
{
    for (uint16_t entry_index = 0; entry_index < tracker->entry_count; entry_index++) {
        if (tracker->entries[entry_index].device_id == device_id) {
            return &tracker->entries[entry_index];
        }
    }

    return NULL;
}

iris_power_state_t iris_power_tracker_get(const iris_power_tracker_t *tracker, iris_device_id_t device_id)
{
    iris_device_power_t *entry = find_entry(tracker, device_id);

    return entry ? entry->state : IRIS_POWER_UNKNOWN;
}

void iris_power_tracker_set(iris_power_tracker_t *tracker, iris_device_id_t device_id, iris_power_state_t state)
{
    iris_device_power_t *entry = find_entry(tracker, device_id);

    if (entry) {
        entry->state = state;
    }
}
