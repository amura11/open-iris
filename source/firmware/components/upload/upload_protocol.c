#include "upload_protocol.h"
#include <stdio.h>
#include <string.h>

bool upload_parse_command(const char *line, upload_command_t *output)
{
    memset(output, 0, sizeof(*output));

    if (strncmp(line, "IRIS ", 5) != 0) {
        return false;
    }

    const char *command = line + 5;

    if (strcmp(command, "PING") == 0) {
        output->type = UPLOAD_COMMAND_PING;
        return true;
    }

    unsigned long byte_length = 0;
    unsigned long crc32       = 0;
    int consumed_length       = 0;

    if (sscanf(command, "PUT %lu %lx%n", &byte_length, &crc32, &consumed_length) == 2 && command[consumed_length] == '\0' && byte_length > 0) {
        output->type        = UPLOAD_COMMAND_PUT;
        output->byte_length = (uint32_t)byte_length;
        output->crc32       = (uint32_t)crc32;
        return true;
    }

    output->type = UPLOAD_COMMAND_INVALID;
    return true;
}

uint32_t upload_crc32_update(uint32_t crc, const uint8_t *data, size_t length)
{
    crc = ~crc;

    for (size_t byte_index = 0; byte_index < length; byte_index++) {
        crc ^= data[byte_index];

        for (int bit_index = 0; bit_index < 8; bit_index++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }

    return ~crc;
}

bool upload_line_buffer_push(upload_line_buffer_t *buffer, uint8_t byte)
{
    if (byte == '\r') {
        return false;
    }

    if (byte == '\n') {
        bool complete = !buffer->overflowed && buffer->length > 0;
        buffer->text[complete ? buffer->length : 0] = '\0';
        buffer->length     = 0;
        buffer->overflowed = false;
        return complete;
    }

    if (buffer->length + 1 >= UPLOAD_MAX_LINE_LENGTH) {
        buffer->overflowed = true;
        return false;
    }

    buffer->text[buffer->length++] = (char)byte;

    return false;
}
