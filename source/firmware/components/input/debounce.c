#include "debounce.h"

debounce_event_t debounce_update(debounce_input_t *input, const debounce_config_t *config, bool raw_active)
{
    if (raw_active) {
        if (input->integrator < config->threshold_samples) {
            input->integrator++;
        }
    } else if (input->integrator > 0) {
        input->integrator--;
    }

    if (!input->pressed && input->integrator == config->threshold_samples) {
        input->pressed        = true;
        input->held_ms        = 0;
        input->next_repeat_ms = config->repeat_delay_ms;
        return DEBOUNCE_EVENT_PRESSED;
    }

    if (input->pressed && input->integrator == 0) {
        input->pressed = false;
        return DEBOUNCE_EVENT_RELEASED;
    }

    if (!input->pressed) {
        return DEBOUNCE_EVENT_NONE;
    }

    input->held_ms += config->scan_period_ms;

    if (input->held_ms >= input->next_repeat_ms) {
        input->next_repeat_ms += config->repeat_interval_ms;
        return DEBOUNCE_EVENT_REPEAT;
    }

    return DEBOUNCE_EVENT_NONE;
}
