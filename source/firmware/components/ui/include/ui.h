#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "iris_types.h"

// On-device UI. All functions take the display lock themselves, so they can be
// called from any task.

void ui_init(void);

// Full-screen message with the wordmark: boot, missing config, errors.
void ui_show_message(const char *title, const char *detail);

// The state screen: header with the state name (and the active activity when
// viewing something else), then the state's screen buttons as a list with one
// highlighted. Rebuilds only when `state` changes; otherwise moves the highlight.
void ui_show_state(const iris_state_t *state, uint16_t selected_index, const iris_state_t *active_state);

// Lights the gold "emitter" dot in the header while IR is being sent.
void ui_set_transmitting(bool transmitting);
