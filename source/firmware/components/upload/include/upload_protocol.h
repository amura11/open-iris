#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Line-based serial protocol for pushing a config onto the remote. Every
// protocol line starts with "IRIS " so hosts can pick replies out of the
// interleaved log output on the same UART.
//
//   host → device   IRIS PING
//   device → host   IRIS PONG <protocol_version> <config_format_version>
//
//   host → device   IRIS PUT <byte_length> <crc32_hex>
//   device → host   IRIS READY                      (then host sends raw bytes)
//   device → host   IRIS OK | IRIS ERROR <reason>   (device restarts after OK)

#define UPLOAD_PROTOCOL_VERSION  1
#define UPLOAD_MAX_LINE_LENGTH   64

typedef enum
{
    UPLOAD_COMMAND_INVALID,
    UPLOAD_COMMAND_PING,
    UPLOAD_COMMAND_PUT,
} upload_command_type_t;

typedef struct
{
    upload_command_type_t type;
    uint32_t byte_length;   // PUT only
    uint32_t crc32;         // PUT only
} upload_command_t;

// Returns false for lines that are not protocol commands at all (e.g. noise),
// true with type INVALID for malformed "IRIS ..." lines.
bool upload_parse_command(const char *line, upload_command_t *output);

// Standard IEEE 802.3 CRC-32 (same as zlib). Start with crc = 0.
uint32_t upload_crc32_update(uint32_t crc, const uint8_t *data, size_t length);

// Accumulates bytes into lines. Carriage returns are dropped; over-long lines
// are discarded whole rather than truncated into something that might parse.
typedef struct
{
    char text[UPLOAD_MAX_LINE_LENGTH];
    size_t length;
    bool overflowed;
} upload_line_buffer_t;

// Returns true when `byte` completes a line; the line is then in `buffer->text`.
bool upload_line_buffer_push(upload_line_buffer_t *buffer, uint8_t byte);
