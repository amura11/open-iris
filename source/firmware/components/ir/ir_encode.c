#include "ir_encode.h"
#include <string.h>

// ── Pulse builder ─────────────────────────────────────────────────────────────
// Accepts a stream of (level, duration) half-periods, merging adjacent periods
// of the same level. Needed for Manchester-coded protocols like RC5 where a
// '0' followed by a '1' produces a double-length space.

typedef struct
{
    ir_frame_t *frame;
    bool overflowed;
} pulse_builder_t;

static void builder_add(pulse_builder_t *builder, bool is_mark, uint32_t duration_us)
{
    ir_frame_t *frame = builder->frame;

    if (is_mark) {
        if (frame->pulse_count > 0 && frame->pulses[frame->pulse_count - 1].space_us == 0) {
            frame->pulses[frame->pulse_count - 1].mark_us += duration_us;
            return;
        }

        if (frame->pulse_count == IR_MAX_PULSES) {
            builder->overflowed = true;
            return;
        }

        frame->pulses[frame->pulse_count].mark_us  = duration_us;
        frame->pulses[frame->pulse_count].space_us = 0;
        frame->pulse_count++;
        return;
    }

    // A space before the first mark is just idle time; drop it.
    if (frame->pulse_count == 0) {
        return;
    }

    frame->pulses[frame->pulse_count - 1].space_us += duration_us;
}

static void builder_add_pulse(pulse_builder_t *builder, uint32_t mark_us, uint32_t space_us)
{
    builder_add(builder, true, mark_us);
    builder_add(builder, false, space_us);
}

// ── Protocols ─────────────────────────────────────────────────────────────────

#define NEC_UNIT_US            560
#define NEC_HEADER_MARK_US     9000
#define NEC_HEADER_SPACE_US    4500
#define NEC_REPEAT_SPACE_US    2250
#define NEC_ONE_SPACE_US       1690
#define NEC_FRAME_PERIOD_US    108000
#define SAMSUNG_HEADER_MARK_US 4500

static void encode_pulse_distance_32(pulse_builder_t *builder, uint32_t header_mark_us, uint32_t code)
{
    builder_add_pulse(builder, header_mark_us, NEC_HEADER_SPACE_US);

    for (int bit_index = 31; bit_index >= 0; bit_index--) {
        bool bit_is_one = (code >> bit_index) & 1;
        builder_add_pulse(builder, NEC_UNIT_US, bit_is_one ? NEC_ONE_SPACE_US : NEC_UNIT_US);
    }

    builder_add_pulse(builder, NEC_UNIT_US, NEC_UNIT_US);
}

#define SONY_HEADER_MARK_US 2400
#define SONY_UNIT_US        600
#define SONY_FRAME_PERIOD_US 45000
#define SONY_FRAME_COUNT    3

static uint8_t sony_bit_count(uint64_t code)
{
    uint8_t explicit_bit_count = (uint8_t)(code >> 56);

    if (explicit_bit_count == 12 || explicit_bit_count == 15 || explicit_bit_count == 20) {
        return explicit_bit_count;
    }

    uint32_t value = (uint32_t)(code & 0xFFFFF);

    if (value > 0x7FFF) {
        return 20;
    }

    if (value > 0xFFF) {
        return 15;
    }

    return 12;
}

static void encode_sony(pulse_builder_t *builder, uint64_t code)
{
    uint8_t bit_count = sony_bit_count(code);

    builder_add_pulse(builder, SONY_HEADER_MARK_US, SONY_UNIT_US);

    for (int bit_index = bit_count - 1; bit_index >= 0; bit_index--) {
        bool bit_is_one = (code >> bit_index) & 1;
        builder_add_pulse(builder, bit_is_one ? 2 * SONY_UNIT_US : SONY_UNIT_US, SONY_UNIT_US);
    }
}

#define RC5_HALF_BIT_US      889
#define RC5_FRAME_PERIOD_US  113778
#define RC5_EXTENDED_FLAG    (1u << 12)

static void encode_rc5(pulse_builder_t *builder, uint64_t code, bool toggle)
{
    uint32_t address = (code >> 6) & 0x1F;
    uint32_t command = code & 0x3F;
    bool extended    = (code & RC5_EXTENDED_FLAG) != 0;

    // S1, S2 (inverted command bit 6), toggle, 5 address bits, 6 command bits.
    uint32_t frame_bits = (1u << 13) | ((extended ? 0u : 1u) << 12) | ((toggle ? 1u : 0u) << 11) | (address << 6) | command;

    for (int bit_index = 13; bit_index >= 0; bit_index--) {
        bool bit_is_one = (frame_bits >> bit_index) & 1;

        // Manchester: '1' is space-then-mark, '0' is mark-then-space.
        builder_add(builder, !bit_is_one, RC5_HALF_BIT_US);
        builder_add(builder, bit_is_one, RC5_HALF_BIT_US);
    }
}

esp_err_t ir_encode(uint8_t protocol, uint64_t code, bool is_repeat, bool rc5_toggle, ir_frame_t *output)
{
    memset(output, 0, sizeof(*output));
    output->frame_count = 1;

    pulse_builder_t builder = { .frame = output, .overflowed = false };

    switch (protocol) {
        case IR_PROTOCOL_NEC:
            output->carrier_hz      = 38000;
            output->frame_period_us = NEC_FRAME_PERIOD_US;

            if (is_repeat) {
                builder_add_pulse(&builder, NEC_HEADER_MARK_US, NEC_REPEAT_SPACE_US);
                builder_add_pulse(&builder, NEC_UNIT_US, NEC_UNIT_US);
            } else {
                encode_pulse_distance_32(&builder, NEC_HEADER_MARK_US, (uint32_t)code);
            }
            break;

        case IR_PROTOCOL_SAMSUNG:
            output->carrier_hz      = 38000;
            output->frame_period_us = NEC_FRAME_PERIOD_US;
            encode_pulse_distance_32(&builder, SAMSUNG_HEADER_MARK_US, (uint32_t)code);
            break;

        case IR_PROTOCOL_SONY:
            output->carrier_hz      = 40000;
            output->frame_count     = SONY_FRAME_COUNT;
            output->frame_period_us = SONY_FRAME_PERIOD_US;
            encode_sony(&builder, code);
            break;

        case IR_PROTOCOL_RC5:
            output->carrier_hz      = 36000;
            output->frame_period_us = RC5_FRAME_PERIOD_US;
            encode_rc5(&builder, code, rc5_toggle);
            break;

        default:
            return ESP_ERR_NOT_SUPPORTED;
    }

    if (builder.overflowed) {
        return ESP_ERR_INVALID_SIZE;
    }

    // Give the final mark a trailing space so the receiver sees a clean end
    // of frame even when frames are sent back to back.
    if (output->pulse_count > 0 && output->pulses[output->pulse_count - 1].space_us == 0) {
        output->pulses[output->pulse_count - 1].space_us = RC5_HALF_BIT_US;
    }

    return ESP_OK;
}
