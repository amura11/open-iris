#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

// Protocol bytes as written by the configurator (IR_PROTOCOL_BYTE).
#define IR_PROTOCOL_NEC      0x01
#define IR_PROTOCOL_SONY     0x02
#define IR_PROTOCOL_RC5      0x03
#define IR_PROTOCOL_SAMSUNG  0x04
#define IR_PROTOCOL_RAW      0x05

#define IR_MAX_PULSES 48

// One carrier-on period followed by one carrier-off period. Maps one-to-one
// onto an RMT symbol.
typedef struct
{
    uint16_t mark_us;
    uint16_t space_us;
} ir_pulse_t;

typedef struct
{
    uint32_t carrier_hz;
    ir_pulse_t pulses[IR_MAX_PULSES];
    uint16_t pulse_count;
    uint8_t frame_count;        // times to transmit the frame (Sony requires 3)
    uint32_t frame_period_us;   // start-to-start spacing between repeated frames
} ir_frame_t;

// Code conventions (all MSB-first, matching the device catalog):
//   NEC, Samsung  32-bit value, e.g. 0xE0E040BF.
//   Sony          12/15/20-bit value. The bit count is taken from bits 56–63
//                 when non-zero, otherwise inferred from the value's magnitude.
//   RC5           (address << 6) | command, command 0–63; set bit 12 for
//                 extended commands 64–127. The toggle bit is supplied by the
//                 caller and flips on each new press.
//   Raw           not supported yet.
//
// `is_repeat` asks for the protocol's hold-to-repeat form where it has one
// (NEC's short repeat frame); other protocols resend the full frame.
esp_err_t ir_encode(uint8_t protocol, uint64_t code, bool is_repeat, bool rc5_toggle, ir_frame_t *output);
