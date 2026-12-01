#include "config_internal.h"
#include <stdlib.h>
#include <string.h>

uint16_t read_u16_le(const uint8_t *data)
{
    return (uint16_t)(data[0] | (data[1] << 8));
}

uint32_t read_u32_le(const uint8_t *data)
{
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

uint64_t read_u64_le(const uint8_t *data)
{
    uint64_t value = 0;

    for (int byte_index = 0; byte_index < 8; byte_index++) {
        value |= ((uint64_t)data[byte_index] << (8 * byte_index));
    }

    return value;
}

// ── Record cursor ─────────────────────────────────────────────────────────────

record_cursor_t cursor_create(const uint8_t *data, size_t length)
{
    return (record_cursor_t){ .data = data, .length = length, .position = 0, .overflowed = false };
}

static bool cursor_take(record_cursor_t *cursor, size_t byte_count, const uint8_t **output)
{
    if (cursor->overflowed || cursor->length - cursor->position < byte_count) {
        cursor->overflowed = true;
        return false;
    }

    *output = cursor->data + cursor->position;
    cursor->position += byte_count;

    return true;
}

uint8_t cursor_read_u8(record_cursor_t *cursor)
{
    const uint8_t *bytes;

    if (!cursor_take(cursor, 1, &bytes)) {
        return 0;
    }

    return bytes[0];
}

uint16_t cursor_read_u16(record_cursor_t *cursor)
{
    const uint8_t *bytes;

    if (!cursor_take(cursor, 2, &bytes)) {
        return 0;
    }

    return read_u16_le(bytes);
}

uint64_t cursor_read_u64(record_cursor_t *cursor)
{
    const uint8_t *bytes;

    if (!cursor_take(cursor, 8, &bytes)) {
        return 0;
    }

    return read_u64_le(bytes);
}

char *cursor_read_string(record_cursor_t *cursor)
{
    if (cursor->overflowed) {
        return NULL;
    }

    size_t remaining_length = cursor->length - cursor->position;
    const uint8_t *start = cursor->data + cursor->position;
    const uint8_t *terminator = memchr(start, '\0', remaining_length);

    if (!terminator) {
        cursor->overflowed = true;
        return NULL;
    }

    size_t string_length = (size_t)(terminator - start);
    char *copy = malloc(string_length + 1);

    if (!copy) {
        return NULL;
    }

    memcpy(copy, start, string_length + 1);
    cursor->position += string_length + 1;

    return copy;
}

// ── Buffer reader ─────────────────────────────────────────────────────────────

esp_err_t buffer_read_callback(void *context, uint32_t offset, uint8_t *output, uint16_t length)
{
    const buffer_read_context_t *buffer_context = context;

    if ((uint64_t)offset + length > buffer_context->buffer_length) {
        return ESP_ERR_INVALID_SIZE;
    }

    memcpy(output, buffer_context->buffer + offset, length);

    return ESP_OK;
}
