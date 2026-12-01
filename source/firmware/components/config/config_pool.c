#include "config_internal.h"
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"

static const char *TAG = "iris_config";

// ── Pool freeing ──────────────────────────────────────────────────────────────

void free_device_pool(iris_config_t *config)
{
    for (uint16_t device_index = 0; device_index < config->device_count; device_index++) {
        free(config->device_pool[device_index].name);
    }

    free(config->device_pool);
    config->device_pool  = NULL;
    config->device_count = 0;
}

void free_function_pool(iris_config_t *config)
{
    for (uint16_t function_index = 0; function_index < config->function_count; function_index++) {
        iris_function_t *function_record = &config->function_pool[function_index];

        free(function_record->name);

        if (function_record->device_type == IRIS_DEVICE_TYPE_REST) {
            free(function_record->data.rest.url);
            free(function_record->data.rest.body);
        }
    }

    free(config->function_pool);
    config->function_pool  = NULL;
    config->function_count = 0;
}

void free_sequence_pool(iris_config_t *config)
{
    for (uint16_t sequence_index = 0; sequence_index < config->sequence_count; sequence_index++) {
        free(config->sequence_pool[sequence_index].actions);
    }

    free(config->sequence_pool);
    config->sequence_pool  = NULL;
    config->sequence_count = 0;
}

void free_state_pool(iris_config_t *config)
{
    for (uint16_t state_index = 0; state_index < config->state_count; state_index++) {
        iris_state_t *state_record = &config->state_pool[state_index];

        free(state_record->name);
        free(state_record->active_devices);
        free(state_record->physical_buttons);

        // A failed parse can leave a count set with no array behind it.
        if (state_record->screen_buttons) {
            for (uint16_t screen_button_index = 0; screen_button_index < state_record->screen_button_count; screen_button_index++) {
                free(state_record->screen_buttons[screen_button_index].label);
            }
        }

        free(state_record->screen_buttons);
    }

    free(config->state_pool);
    config->state_pool  = NULL;
    config->state_count = 0;
}

// ── Shared helpers ────────────────────────────────────────────────────────────

static esp_err_t read_record(iris_reader_t reader, const iris_index_entry_t *index_entry, uint8_t **record_bytes_output)
{
    // malloc(0) may return NULL; always allocate at least one byte.
    uint8_t *record_bytes = malloc(index_entry->data_length > 0 ? index_entry->data_length : 1);

    if (!record_bytes) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t error = reader.read(reader.context, index_entry->data_offset, record_bytes, index_entry->data_length);

    if (error != ESP_OK) {
        free(record_bytes);
        return error;
    }

    *record_bytes_output = record_bytes;

    return ESP_OK;
}

// Resolves the status of a finished record parse: truncation beats allocation
// failure because a truncated record also leaves string pointers NULL.
static esp_err_t finish_record(const record_cursor_t *cursor, bool allocation_failed, const char *record_kind, uint16_t record_id)
{
    if (cursor->overflowed) {
        ESP_LOGE(TAG, "%s %u is truncated or malformed", record_kind, record_id);
        return ESP_ERR_INVALID_SIZE;
    }

    if (allocation_failed) {
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

static void read_action(record_cursor_t *cursor, iris_action_t *output)
{
    output->device_id   = cursor_read_u16(cursor);
    output->function_id = cursor_read_u16(cursor);
    output->data        = cursor_read_u16(cursor);
}

// ── Pool population ───────────────────────────────────────────────────────────

esp_err_t populate_device_pool(iris_reader_t reader, iris_section_index_t *device_section_index, iris_config_t *output)
{
    uint16_t device_count = device_section_index->entry_count;

    if (device_count == 0) {
        return ESP_OK;
    }

    output->device_pool = calloc(device_count, sizeof(iris_device_t));

    if (!output->device_pool) {
        return ESP_ERR_NO_MEM;
    }

    output->device_count = device_count;

    for (uint16_t device_pool_index = 0; device_pool_index < device_count; device_pool_index++) {
        uint8_t *record_bytes;
        const iris_index_entry_t *index_entry = &device_section_index->entries[device_pool_index];
        esp_err_t error = read_record(reader, index_entry, &record_bytes);

        if (error != ESP_OK) {
            return error;
        }

        record_cursor_t cursor = cursor_create(record_bytes, index_entry->data_length);
        iris_device_t *parsed_device = &output->device_pool[device_pool_index];

        parsed_device->id                    = cursor_read_u16(&cursor);
        parsed_device->type                  = (iris_device_type_t)cursor_read_u8(&cursor);
        parsed_device->power_mode            = (iris_power_mode_t)cursor_read_u8(&cursor);
        parsed_device->power_on_function_id  = cursor_read_u16(&cursor);
        parsed_device->power_off_function_id = cursor_read_u16(&cursor);
        parsed_device->name                  = cursor_read_string(&cursor);

        error = finish_record(&cursor, parsed_device->name == NULL, "device", index_entry->id);
        free(record_bytes);

        if (error != ESP_OK) {
            return error;
        }
    }

    return ESP_OK;
}

static esp_err_t parse_function_data(record_cursor_t *cursor, iris_function_t *parsed_function, bool *allocation_failed)
{
    if (parsed_function->device_type == IRIS_DEVICE_TYPE_REST) {
        parsed_function->data.rest.method = cursor_read_u8(cursor);
        parsed_function->data.rest.url    = cursor_read_string(cursor);
        char *body                        = cursor_read_string(cursor);

        *allocation_failed = parsed_function->data.rest.url == NULL || body == NULL;

        if (body && body[0] == '\0') {
            free(body);
            body = NULL;
        }

        parsed_function->data.rest.body = body;
        return ESP_OK;
    }

    if (parsed_function->device_type == IRIS_DEVICE_TYPE_IR) {
        parsed_function->data.ir.protocol = cursor_read_u8(cursor);
        parsed_function->data.ir.code     = cursor_read_u64(cursor);
        return ESP_OK;
    }

    // Other device types carry data this firmware cannot interpret yet; the
    // function still loads so the rest of the config remains usable.
    return ESP_OK;
}

esp_err_t populate_function_pool(iris_reader_t reader, iris_config_t *output)
{
    uint16_t function_count = output->function_section_index.entry_count;

    if (function_count == 0) {
        return ESP_OK;
    }

    output->function_pool = calloc(function_count, sizeof(iris_function_t));

    if (!output->function_pool) {
        return ESP_ERR_NO_MEM;
    }

    output->function_count = function_count;

    for (uint16_t function_pool_index = 0; function_pool_index < function_count; function_pool_index++) {
        uint8_t *record_bytes;
        const iris_index_entry_t *index_entry = &output->function_section_index.entries[function_pool_index];
        esp_err_t error = read_record(reader, index_entry, &record_bytes);

        if (error != ESP_OK) {
            return error;
        }

        record_cursor_t cursor = cursor_create(record_bytes, index_entry->data_length);
        iris_function_t *parsed_function = &output->function_pool[function_pool_index];

        parsed_function->id        = cursor_read_u16(&cursor);
        parsed_function->device_id = cursor_read_u16(&cursor);
        parsed_function->name      = cursor_read_string(&cursor);

        // Device type is duplicated onto the function to allow dispatch without a second lookup.
        const iris_device_t *device = iris_config_get_device(output, parsed_function->device_id);
        parsed_function->device_type = device ? device->type : IRIS_DEVICE_TYPE_IR;

        bool allocation_failed = parsed_function->name == NULL;
        bool data_allocation_failed = false;
        parse_function_data(&cursor, parsed_function, &data_allocation_failed);

        error = finish_record(&cursor, allocation_failed || data_allocation_failed, "function", index_entry->id);
        free(record_bytes);

        if (error != ESP_OK) {
            return error;
        }
    }

    return ESP_OK;
}

esp_err_t populate_sequence_pool(iris_reader_t reader, iris_config_t *output)
{
    uint16_t sequence_count = output->sequence_section_index.entry_count;

    if (sequence_count == 0) {
        return ESP_OK;
    }

    output->sequence_pool = calloc(sequence_count, sizeof(iris_sequence_t));

    if (!output->sequence_pool) {
        return ESP_ERR_NO_MEM;
    }

    output->sequence_count = sequence_count;

    for (uint16_t sequence_pool_index = 0; sequence_pool_index < sequence_count; sequence_pool_index++) {
        uint8_t *record_bytes;
        const iris_index_entry_t *index_entry = &output->sequence_section_index.entries[sequence_pool_index];
        esp_err_t error = read_record(reader, index_entry, &record_bytes);

        if (error != ESP_OK) {
            return error;
        }

        record_cursor_t cursor = cursor_create(record_bytes, index_entry->data_length);
        iris_sequence_t *parsed_sequence = &output->sequence_pool[sequence_pool_index];
        bool allocation_failed = false;

        parsed_sequence->id           = cursor_read_u16(&cursor);
        parsed_sequence->delay_ms     = cursor_read_u16(&cursor);
        parsed_sequence->action_count = cursor_read_u8(&cursor);

        if (parsed_sequence->action_count > 0 && !cursor.overflowed) {
            parsed_sequence->actions = calloc(parsed_sequence->action_count, sizeof(iris_action_t));
            allocation_failed = parsed_sequence->actions == NULL;

            for (uint8_t action_index = 0; action_index < parsed_sequence->action_count && !allocation_failed; action_index++) {
                read_action(&cursor, &parsed_sequence->actions[action_index]);
            }
        }

        error = finish_record(&cursor, allocation_failed, "sequence", index_entry->id);
        free(record_bytes);

        if (error != ESP_OK) {
            return error;
        }
    }

    return ESP_OK;
}

static bool parse_physical_buttons(record_cursor_t *cursor, iris_state_t *parsed_state)
{
    parsed_state->physical_button_count = cursor_read_u8(cursor);

    if (parsed_state->physical_button_count == 0 || cursor->overflowed) {
        return true;
    }

    parsed_state->physical_buttons = calloc(parsed_state->physical_button_count, sizeof(iris_physical_button_t));

    if (!parsed_state->physical_buttons) {
        return false;
    }

    for (uint8_t physical_button_index = 0; physical_button_index < parsed_state->physical_button_count; physical_button_index++) {
        iris_physical_button_t *button = &parsed_state->physical_buttons[physical_button_index];
        button->button_code     = cursor_read_u8(cursor);
        button->assignment_type = (iris_assignment_type_t)cursor_read_u8(cursor);

        if (button->assignment_type == IRIS_ASSIGN_SEQUENCE) {
            button->sequence_id = cursor_read_u16(cursor);
        } else if (button->assignment_type == IRIS_ASSIGN_ACTION) {
            read_action(cursor, &button->action);
        } else {
            // Physical buttons are always assigned; an unknown type means the
            // record layout is not what this firmware expects.
            cursor->overflowed = true;
            return true;
        }
    }

    return true;
}

static bool parse_screen_buttons(record_cursor_t *cursor, iris_state_t *parsed_state)
{
    parsed_state->screen_button_count = cursor_read_u16(cursor);

    if (parsed_state->screen_button_count == 0 || cursor->overflowed) {
        return true;
    }

    parsed_state->screen_buttons = calloc(parsed_state->screen_button_count, sizeof(iris_screen_button_t));

    if (!parsed_state->screen_buttons) {
        return false;
    }

    for (uint16_t screen_button_index = 0; screen_button_index < parsed_state->screen_button_count; screen_button_index++) {
        iris_screen_button_t *button = &parsed_state->screen_buttons[screen_button_index];

        button->label = cursor_read_string(cursor);

        if (!button->label) {
            return cursor->overflowed;
        }

        button->icon_id         = cursor_read_u16(cursor);
        button->assignment_type = (iris_assignment_type_t)cursor_read_u8(cursor);

        if (button->assignment_type == IRIS_ASSIGN_SEQUENCE) {
            button->sequence_id = cursor_read_u16(cursor);
        } else if (button->assignment_type == IRIS_ASSIGN_ACTION) {
            read_action(cursor, &button->action);
        } else if (button->assignment_type != IRIS_ASSIGN_UNASSIGNED) {
            cursor->overflowed = true;
            return true;
        }
    }

    return true;
}

esp_err_t populate_state_pool(iris_reader_t reader, iris_config_t *output)
{
    uint16_t state_count = output->state_section_index.entry_count;

    if (state_count == 0) {
        return ESP_OK;
    }

    output->state_pool = calloc(state_count, sizeof(iris_state_t));

    if (!output->state_pool) {
        return ESP_ERR_NO_MEM;
    }

    output->state_count = state_count;

    for (uint16_t state_pool_index = 0; state_pool_index < state_count; state_pool_index++) {
        uint8_t *record_bytes;
        const iris_index_entry_t *index_entry = &output->state_section_index.entries[state_pool_index];
        esp_err_t error = read_record(reader, index_entry, &record_bytes);

        if (error != ESP_OK) {
            return error;
        }

        record_cursor_t cursor = cursor_create(record_bytes, index_entry->data_length);
        iris_state_t *parsed_state = &output->state_pool[state_pool_index];
        bool allocation_failed = false;

        parsed_state->id              = cursor_read_u16(&cursor);
        parsed_state->state_type      = (iris_state_type_t)cursor_read_u8(&cursor);
        parsed_state->button_fallback = cursor_read_u8(&cursor) != 0;
        parsed_state->on_activate     = cursor_read_u16(&cursor);
        parsed_state->on_deactivate   = cursor_read_u16(&cursor);
        parsed_state->name            = cursor_read_string(&cursor);
        allocation_failed             = parsed_state->name == NULL;

        parsed_state->active_device_count = cursor_read_u16(&cursor);

        if (parsed_state->active_device_count > 0 && !cursor.overflowed && !allocation_failed) {
            parsed_state->active_devices = calloc(parsed_state->active_device_count, sizeof(iris_device_id_t));
            allocation_failed = parsed_state->active_devices == NULL;

            for (uint16_t active_device_index = 0; active_device_index < parsed_state->active_device_count && !allocation_failed; active_device_index++) {
                parsed_state->active_devices[active_device_index] = cursor_read_u16(&cursor);
            }
        }

        if (!allocation_failed) {
            allocation_failed = !parse_physical_buttons(&cursor, parsed_state);
        }

        if (!allocation_failed) {
            allocation_failed = !parse_screen_buttons(&cursor, parsed_state);
        }

        error = finish_record(&cursor, allocation_failed, "state", index_entry->id);
        free(record_bytes);

        if (error != ESP_OK) {
            return error;
        }
    }

    return ESP_OK;
}
