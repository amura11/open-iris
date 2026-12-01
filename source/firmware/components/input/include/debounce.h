#pragma once

#include <stdbool.h>
#include <stdint.h>

// Integrating debouncer with hold-to-repeat, advanced once per scan tick.
// A state change is accepted only after `threshold_samples` consecutive
// agreeing samples, which rejects contact bounce without any timers.

typedef struct
{
    uint8_t threshold_samples;
    uint16_t scan_period_ms;
    uint16_t repeat_delay_ms;      // hold time before the first repeat
    uint16_t repeat_interval_ms;   // time between subsequent repeats
} debounce_config_t;

typedef struct
{
    uint8_t integrator;
    bool pressed;
    uint32_t held_ms;
    uint32_t next_repeat_ms;
} debounce_input_t;

typedef enum
{
    DEBOUNCE_EVENT_NONE,
    DEBOUNCE_EVENT_PRESSED,
    DEBOUNCE_EVENT_REPEAT,
    DEBOUNCE_EVENT_RELEASED,
} debounce_event_t;

debounce_event_t debounce_update(debounce_input_t *input, const debounce_config_t *config, bool raw_active);
