#pragma once

#include "config.h"
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

// ── Section index ─────────────────────────────────────────────────────────────

typedef struct {
    uint16_t id;
    uint32_t data_offset;  // absolute byte offset in the source
    uint16_t data_length;
} iris_index_entry_t;      // 8 bytes — matches INDEX_ENTRY_SIZE in the binary format

typedef struct {
    iris_index_entry_t *entries;  // heap-allocated; sorted ascending by id
    uint16_t entry_count;
} iris_section_index_t;

// ── Config struct (opaque to callers; heap-allocated by iris_config_load) ─────

struct iris_config_t {
    iris_state_id_t root_state_id;
    iris_reader_t reader;
    iris_section_index_t state_section_index;
    iris_section_index_t sequence_section_index;
    iris_section_index_t function_section_index;
    iris_section_index_t data_blocks_section_index;
    iris_device_t *device_pool;
    uint16_t device_count;
    iris_function_t *function_pool;
    uint16_t function_count;
    iris_sequence_t *sequence_pool;
    uint16_t sequence_count;
    iris_state_t *state_pool;
    uint16_t state_count;
    bool has_hardware;
    iris_hardware_t hardware;
};

// ── Binary format constants ───────────────────────────────────────────────────

#define IRIS_VERSION             IRIS_CONFIG_FORMAT_VERSION
#define TAG_STATES               0x01
#define TAG_SEQS                 0x02
#define TAG_DEVICES              0x03
#define TAG_FUNCTIONS            0x04
#define TAG_DATA_BLOCKS          0x05
#define TAG_HARDWARE             0x06
#define HEADER_SIZE              7
#define MANIFEST_ENTRY_SIZE      11
#define INDEX_ENTRY_SIZE         8
#define HARDWARE_FORMAT_VERSION  0x01
#define HARDWARE_FLAG_ACTIVE_HIGH 0x01

// ── Byte reading utilities (config_util.c) ────────────────────────────────────

uint16_t read_u16_le(const uint8_t *data);
uint32_t read_u32_le(const uint8_t *data);
uint64_t read_u64_le(const uint8_t *data);

// ── Bounds-checked record cursor (config_util.c) ──────────────────────────────
// Every read past the end of the record sets `overflowed` and returns zero, so
// parsers can read a whole record and check for truncation once at the end.

typedef struct {
    const uint8_t *data;
    size_t length;
    size_t position;
    bool overflowed;
} record_cursor_t;

record_cursor_t cursor_create(const uint8_t *data, size_t length);
uint8_t cursor_read_u8(record_cursor_t *cursor);
uint16_t cursor_read_u16(record_cursor_t *cursor);
uint64_t cursor_read_u64(record_cursor_t *cursor);

// Copies the null-terminated string at the cursor into a new heap allocation.
// Sets `overflowed` if no terminator exists before the end of the record.
// Returns NULL on overflow or allocation failure.
char *cursor_read_string(record_cursor_t *cursor);

// ── Buffer-backed reader (config_util.c) ──────────────────────────────────────

typedef struct {
    const uint8_t *buffer;
    size_t buffer_length;
} buffer_read_context_t;

esp_err_t buffer_read_callback(void *context, uint32_t offset, uint8_t *output, uint16_t length);

// ── Section index operations (config_index.c) ─────────────────────────────────

esp_err_t load_section_index(iris_reader_t reader, uint32_t index_offset, uint16_t entry_count, iris_section_index_t *output);
const iris_index_entry_t *index_find(const iris_section_index_t *section_index, uint16_t id);
void free_section_index(iris_section_index_t *section_index);

// ── Pool freeing (config_pool.c) ──────────────────────────────────────────────

void free_device_pool(iris_config_t *config);
void free_function_pool(iris_config_t *config);
void free_sequence_pool(iris_config_t *config);
void free_state_pool(iris_config_t *config);

// ── Pool population (config_pool.c) ───────────────────────────────────────────
// Each function allocates its pool with calloc and populates it. On failure,
// the pool is left partially filled; the caller must call iris_config_free to
// release all pools that were already allocated.

esp_err_t populate_device_pool(iris_reader_t reader, iris_section_index_t *device_section_index, iris_config_t *output);
esp_err_t populate_function_pool(iris_reader_t reader, iris_config_t *output);
esp_err_t populate_sequence_pool(iris_reader_t reader, iris_config_t *output);
esp_err_t populate_state_pool(iris_reader_t reader, iris_config_t *output);

// ── Hardware section (config_hardware.c) ──────────────────────────────────────

esp_err_t parse_hardware_section(iris_reader_t reader, uint32_t data_offset, uint16_t byte_length, iris_hardware_t *output);
