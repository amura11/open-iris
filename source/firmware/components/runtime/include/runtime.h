#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "config.h"
#include "power.h"

// The runtime is the remote's brain: navigation stack, active state, button
// resolution, sequence execution and power management. It never touches
// hardware; everything with side effects goes through the hooks below, which
// keeps it testable on the host.

typedef struct
{
    // Transmit one device function. `is_repeat` is true for auto-repeat while a
    // button is held, so protocols with dedicated repeat frames can use them.
    esp_err_t (*send_function)(void *context, const iris_device_t *device, const iris_function_t *function, uint16_t data, bool is_repeat);

    // Block for the given time. Sequences run synchronously on the caller's task.
    void (*delay_ms)(void *context, uint32_t milliseconds);

    // Active state or assumed device power changed; the caller should persist
    // the session (see iris_runtime_save_session). May be NULL.
    void (*session_changed)(void *context);

    void *context;
} iris_runtime_hooks_t;

#define IRIS_RUNTIME_MAX_STACK_DEPTH   8
#define IRIS_RUNTIME_MAX_NESTING       4    // sequences started from sequences (via navigation hooks)
#define IRIS_POWER_COMMAND_GAP_MS      300  // pause between power commands so devices can react

typedef struct
{
    const iris_config_t *config;
    iris_runtime_hooks_t hooks;

    iris_state_id_t stack[IRIS_RUNTIME_MAX_STACK_DEPTH];
    uint16_t selected_index[IRIS_RUNTIME_MAX_STACK_DEPTH];
    uint8_t stack_depth;

    iris_state_id_t active_state_id;  // IRIS_NO_ID when no persistent state is active
    iris_power_tracker_t power;

    uint8_t nesting_depth;
    uint32_t view_generation;         // bumped whenever anything the UI shows changes
} iris_runtime_t;

esp_err_t iris_runtime_init(iris_runtime_t *runtime, const iris_config_t *config, const iris_runtime_hooks_t *hooks);
void iris_runtime_deinit(iris_runtime_t *runtime);

// ── Input ─────────────────────────────────────────────────────────────────────

void iris_runtime_handle_button(iris_runtime_t *runtime, uint8_t button_code, iris_button_event_type_t event_type);

// ── View ──────────────────────────────────────────────────────────────────────

const iris_state_t *iris_runtime_current_state(const iris_runtime_t *runtime);
const iris_state_t *iris_runtime_active_state(const iris_runtime_t *runtime);
uint16_t iris_runtime_selected_index(const iris_runtime_t *runtime);
uint32_t iris_runtime_view_generation(const iris_runtime_t *runtime);

// ── Actions (also used internally) ────────────────────────────────────────────

esp_err_t iris_runtime_navigate(iris_runtime_t *runtime, iris_state_id_t target_state_id);
esp_err_t iris_runtime_run_action(iris_runtime_t *runtime, const iris_action_t *action, bool is_repeat);
esp_err_t iris_runtime_run_sequence(iris_runtime_t *runtime, iris_sequence_id_t sequence_id);

// Ends the current activity: runs the active state's on-deactivate sequence,
// powers off every device assumed on (or unknown) and clears the active state.
// If the user was viewing the activity, the view returns to Root.
esp_err_t iris_runtime_power_off_all(iris_runtime_t *runtime);

// ── Session persistence ───────────────────────────────────────────────────────
// The session (active state + assumed device power) survives reboots so the
// remote does not toggle devices the wrong way after a battery swap.

#define IRIS_RUNTIME_SESSION_VERSION 0x01

// Returns the number of bytes written, or 0 if `buffer_length` is too small.
size_t iris_runtime_save_session(const iris_runtime_t *runtime, uint8_t *buffer, size_t buffer_length);
size_t iris_runtime_session_size(const iris_runtime_t *runtime);

// Unknown device IDs and stale state IDs are ignored; no sequences run.
void iris_runtime_restore_session(iris_runtime_t *runtime, const uint8_t *buffer, size_t buffer_length);
