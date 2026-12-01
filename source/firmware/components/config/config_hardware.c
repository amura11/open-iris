#include "config_internal.h"
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"

static const char *TAG = "iris_config";

esp_err_t parse_hardware_section(iris_reader_t reader, uint32_t data_offset, uint16_t byte_length, iris_hardware_t *output)
{
    if (byte_length < 4) {
        ESP_LOGE(TAG, "hardware section too short (%u bytes)", byte_length);
        return ESP_ERR_INVALID_SIZE;
    }

    uint8_t *section_bytes = malloc(byte_length);

    if (!section_bytes) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t error = reader.read(reader.context, data_offset, section_bytes, byte_length);

    if (error != ESP_OK) {
        free(section_bytes);
        return error;
    }

    record_cursor_t cursor = cursor_create(section_bytes, byte_length);
    uint8_t format_version = cursor_read_u8(&cursor);

    if (format_version != HARDWARE_FORMAT_VERSION) {
        ESP_LOGE(TAG, "unsupported hardware section version 0x%02x", format_version);
        free(section_bytes);
        return ESP_ERR_INVALID_VERSION;
    }

    memset(output->button_codes, IRIS_BUTTON_NONE, sizeof(output->button_codes));
    output->mux_count   = cursor_read_u8(&cursor);
    output->active_high = (cursor_read_u8(&cursor) & HARDWARE_FLAG_ACTIVE_HIGH) != 0;

    uint8_t mapping_count = cursor_read_u8(&cursor);

    if (output->mux_count > IRIS_MAX_MUX_COUNT) {
        ESP_LOGW(TAG, "hardware declares %u muxes; only %u are supported", output->mux_count, IRIS_MAX_MUX_COUNT);
        output->mux_count = IRIS_MAX_MUX_COUNT;
    }

    for (uint8_t mapping_index = 0; mapping_index < mapping_count; mapping_index++) {
        uint8_t input_address = cursor_read_u8(&cursor);
        uint8_t button_code   = cursor_read_u8(&cursor);

        if (cursor.overflowed) {
            break;
        }

        if (input_address >= IRIS_INPUT_ADDRESS_COUNT) {
            ESP_LOGW(TAG, "ignoring mapping for unknown input address 0x%02x", input_address);
            continue;
        }

        output->button_codes[input_address] = button_code;
    }

    bool overflowed = cursor.overflowed;
    free(section_bytes);

    if (overflowed) {
        ESP_LOGE(TAG, "hardware section truncated");
        return ESP_ERR_INVALID_SIZE;
    }

    return ESP_OK;
}
