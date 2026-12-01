#include "runtime.h"
#include <string.h>
#include "esp_log.h"

static const char *TAG = "iris_runtime";

// ── Helpers ───────────────────────────────────────────────────────────────────

static void mark_view_changed(iris_runtime_t *runtime)
{
    runtime->view_generation++;
}

static void notify_session_changed(iris_runtime_t *runtime)
{
    if (runtime->hooks.session_changed) {
        runtime->hooks.session_changed(runtime->hooks.context);
    }
}

static void delay(iris_runtime_t *runtime, uint32_t milliseconds)
{
    if (milliseconds > 0 && runtime->hooks.delay_ms) {
        runtime->hooks.delay_ms(runtime->hooks.context, milliseconds);
    }
}

static void reset_stack(iris_runtime_t *runtime, iris_state_id_t base_state_id)
{
    runtime->stack[0]          = base_state_id;
    runtime->selected_index[0] = 0;
    runtime->stack_depth       = 1;
    mark_view_changed(runtime);
}

static bool state_lists_device(const iris_state_t *state, iris_device_id_t device_id)
{
    if (!state) {
        return false;
    }

    for (uint16_t device_index = 0; device_index < state->active_device_count; device_index++) {
        if (state->active_devices[device_index] == device_id) {
            return true;
        }
    }

    return false;
}

// ── Power ─────────────────────────────────────────────────────────────────────

static esp_err_t send_function_by_id(iris_runtime_t *runtime, const iris_device_t *device, iris_function_id_t function_id)
{
    const iris_function_t *function_record = iris_config_get_function(runtime->config, function_id);

    if (!function_record) {
        ESP_LOGW(TAG, "power function %u for device %u not found", function_id, device->id);
        return ESP_ERR_NOT_FOUND;
    }

    return runtime->hooks.send_function(runtime->hooks.context, device, function_record, IRIS_NO_ID, false);
}

// Returns true if a command was sent.
static bool power_device(iris_runtime_t *runtime, const iris_device_t *device, bool turn_on)
{
    iris_power_state_t assumed_state = iris_power_tracker_get(&runtime->power, device->id);
    iris_power_state_t target_state  = turn_on ? IRIS_POWER_ON : IRIS_POWER_OFF;
    iris_function_id_t function_id   = turn_on ? device->power_on_function_id : device->power_off_function_id;

    switch (device->power_mode) {
        case IRIS_POWER_MODE_DISCRETE:
            break;

        case IRIS_POWER_MODE_TOGGLE:
            // A toggle code flips the device, so only send it when we believe the
            // device is in the opposite state. Unknown is treated as opposite.
            if (assumed_state == target_state) {
                return false;
            }

            function_id = device->power_on_function_id;
            break;

        default:
            return false;
    }

    if (function_id == IRIS_NO_ID) {
        ESP_LOGW(TAG, "device %u has no power %s function", device->id, turn_on ? "on" : "off");
        return false;
    }

    send_function_by_id(runtime, device, function_id);
    iris_power_tracker_set(&runtime->power, device->id, target_state);

    return true;
}

// Powers off devices only `from` needs, then powers on devices only `to` needs.
// Devices shared by both are left untouched.
static void transition_power(iris_runtime_t *runtime, const iris_state_t *from_state, const iris_state_t *to_state)
{
    bool sent_any = false;

    if (from_state) {
        for (uint16_t device_index = 0; device_index < from_state->active_device_count; device_index++) {
            iris_device_id_t device_id = from_state->active_devices[device_index];
            const iris_device_t *device = iris_config_get_device(runtime->config, device_id);

            if (!device || state_lists_device(to_state, device_id)) {
                continue;
            }

            if (sent_any) {
                delay(runtime, IRIS_POWER_COMMAND_GAP_MS);
            }

            sent_any |= power_device(runtime, device, false);
        }
    }

    for (uint16_t device_index = 0; device_index < to_state->active_device_count; device_index++) {
        iris_device_id_t device_id = to_state->active_devices[device_index];
        const iris_device_t *device = iris_config_get_device(runtime->config, device_id);

        if (!device || state_lists_device(from_state, device_id)) {
            continue;
        }

        if (sent_any) {
            delay(runtime, IRIS_POWER_COMMAND_GAP_MS);
        }

        sent_any |= power_device(runtime, device, true);
    }
}

esp_err_t iris_runtime_power_off_all(iris_runtime_t *runtime)
{
    const iris_state_t *previous_active = iris_runtime_active_state(runtime);

    if (previous_active && previous_active->on_deactivate != IRIS_NO_ID) {
        iris_runtime_run_sequence(runtime, previous_active->on_deactivate);
    }

    bool sent_any = false;
    uint16_t device_count = iris_config_get_device_count(runtime->config);

    for (uint16_t device_index = 0; device_index < device_count; device_index++) {
        const iris_device_t *device = iris_config_get_device_at(runtime->config, device_index);

        if (iris_power_tracker_get(&runtime->power, device->id) == IRIS_POWER_OFF) {
            continue;
        }

        if (sent_any) {
            delay(runtime, IRIS_POWER_COMMAND_GAP_MS);
        }

        sent_any |= power_device(runtime, device, false);
    }

    if (previous_active) {
        runtime->active_state_id = IRIS_NO_ID;

        if (runtime->stack[0] == previous_active->id) {
            reset_stack(runtime, iris_config_get_root_state(runtime->config)->id);
        }

        mark_view_changed(runtime);
    }

    notify_session_changed(runtime);

    return ESP_OK;
}

// ── Navigation ────────────────────────────────────────────────────────────────

static esp_err_t activate_persistent_state(iris_runtime_t *runtime, const iris_state_t *target_state)
{
    const iris_state_t *previous_active = iris_runtime_active_state(runtime);

    ESP_LOGI(TAG, "activating \"%s\"", target_state->name);

    // Power before lifecycle hooks, so on-activate sequences (e.g. input
    // selection) find their devices already on.
    transition_power(runtime, previous_active, target_state);

    if (previous_active && previous_active->on_deactivate != IRIS_NO_ID) {
        iris_runtime_run_sequence(runtime, previous_active->on_deactivate);
    }

    runtime->active_state_id = target_state->id;
    reset_stack(runtime, target_state->id);
    notify_session_changed(runtime);

    if (target_state->on_activate != IRIS_NO_ID) {
        iris_runtime_run_sequence(runtime, target_state->on_activate);
    }

    return ESP_OK;
}

static void push_state(iris_runtime_t *runtime, iris_state_id_t state_id)
{
    if (runtime->stack[runtime->stack_depth - 1] == state_id) {
        return;
    }

    if (runtime->stack_depth == IRIS_RUNTIME_MAX_STACK_DEPTH) {
        // Drop the oldest overlay but keep the base (Root or the active state).
        memmove(&runtime->stack[1], &runtime->stack[2], (IRIS_RUNTIME_MAX_STACK_DEPTH - 2) * sizeof(runtime->stack[0]));
        memmove(&runtime->selected_index[1], &runtime->selected_index[2], (IRIS_RUNTIME_MAX_STACK_DEPTH - 2) * sizeof(runtime->selected_index[0]));
        runtime->stack_depth--;
    }

    runtime->stack[runtime->stack_depth]          = state_id;
    runtime->selected_index[runtime->stack_depth] = 0;
    runtime->stack_depth++;
    mark_view_changed(runtime);
}

esp_err_t iris_runtime_navigate(iris_runtime_t *runtime, iris_state_id_t target_state_id)
{
    const iris_state_t *target_state = iris_config_get_state(runtime->config, target_state_id);

    if (!target_state) {
        ESP_LOGW(TAG, "navigate: state %u not found", target_state_id);
        return ESP_ERR_NOT_FOUND;
    }

    switch (target_state->state_type) {
        case IRIS_STATE_ROOT:
            reset_stack(runtime, target_state->id);
            return ESP_OK;

        case IRIS_STATE_PERSISTENT:
            if (target_state->id == runtime->active_state_id) {
                reset_stack(runtime, target_state->id);
                return ESP_OK;
            }

            return activate_persistent_state(runtime, target_state);

        case IRIS_STATE_EPHEMERAL:
            push_state(runtime, target_state->id);
            return ESP_OK;

        default:
            ESP_LOGW(TAG, "navigate: state %u has unknown type %d", target_state_id, target_state->state_type);
            return ESP_ERR_NOT_SUPPORTED;
    }
}

static void go_home(iris_runtime_t *runtime)
{
    const iris_state_t *current = iris_runtime_current_state(runtime);
    const iris_state_t *root    = iris_config_get_root_state(runtime->config);
    bool has_active             = runtime->active_state_id != IRIS_NO_ID;

    if (current->state_type == IRIS_STATE_ROOT) {
        if (has_active) {
            reset_stack(runtime, runtime->active_state_id);
        }

        return;
    }

    if (current->state_type == IRIS_STATE_EPHEMERAL && has_active) {
        reset_stack(runtime, runtime->active_state_id);
        return;
    }

    reset_stack(runtime, root->id);
}

static void go_back(iris_runtime_t *runtime)
{
    const iris_state_t *current = iris_runtime_current_state(runtime);

    if (current->state_type == IRIS_STATE_EPHEMERAL && runtime->stack_depth > 1) {
        runtime->stack_depth--;
        mark_view_changed(runtime);
        return;
    }

    go_home(runtime);
}

// ── Actions & sequences ───────────────────────────────────────────────────────

static esp_err_t run_system_function(iris_runtime_t *runtime, iris_function_id_t function_id, uint16_t data)
{
    switch (function_id) {
        case IRIS_SYS_FN_NAVIGATE:
            return iris_runtime_navigate(runtime, data);

        case IRIS_SYS_FN_PAUSE:
            delay(runtime, data);
            return ESP_OK;

        case IRIS_SYS_FN_POWER_OFF_ACTIVE:
            return iris_runtime_power_off_all(runtime);

        default:
            ESP_LOGW(TAG, "unknown system function 0x%04x", function_id);
            return ESP_ERR_NOT_SUPPORTED;
    }
}

esp_err_t iris_runtime_run_action(iris_runtime_t *runtime, const iris_action_t *action, bool is_repeat)
{
    if (action->device_id == IRIS_SYSTEM_DEVICE_ID) {
        // System functions are never auto-repeated: repeating a navigation or
        // power-off would be surprising at best.
        if (is_repeat) {
            return ESP_OK;
        }

        return run_system_function(runtime, action->function_id, action->data);
    }

    const iris_function_t *function_record = iris_config_get_function(runtime->config, action->function_id);

    if (!function_record) {
        ESP_LOGW(TAG, "function %u not found", action->function_id);
        return ESP_ERR_NOT_FOUND;
    }

    const iris_device_t *device = iris_config_get_device(runtime->config, function_record->device_id);

    if (!device) {
        ESP_LOGW(TAG, "device %u for function %u not found", function_record->device_id, function_record->id);
        return ESP_ERR_NOT_FOUND;
    }

    return runtime->hooks.send_function(runtime->hooks.context, device, function_record, action->data, is_repeat);
}

esp_err_t iris_runtime_run_sequence(iris_runtime_t *runtime, iris_sequence_id_t sequence_id)
{
    const iris_sequence_t *sequence_record = iris_config_get_sequence(runtime->config, sequence_id);

    if (!sequence_record) {
        ESP_LOGW(TAG, "sequence %u not found", sequence_id);
        return ESP_ERR_NOT_FOUND;
    }

    // Activation hooks can navigate, and navigation can run hooks; bound the
    // recursion so a config with a cycle cannot overflow the stack.
    if (runtime->nesting_depth >= IRIS_RUNTIME_MAX_NESTING) {
        ESP_LOGW(TAG, "sequence %u skipped: nesting limit reached", sequence_id);
        return ESP_ERR_INVALID_STATE;
    }

    runtime->nesting_depth++;

    for (uint8_t action_index = 0; action_index < sequence_record->action_count; action_index++) {
        if (action_index > 0) {
            delay(runtime, sequence_record->delay_ms);
        }

        esp_err_t error = iris_runtime_run_action(runtime, &sequence_record->actions[action_index], false);

        if (error != ESP_OK) {
            ESP_LOGW(TAG, "action %u of sequence %u failed: 0x%x", action_index, sequence_id, error);
        }
    }

    runtime->nesting_depth--;

    return ESP_OK;
}

// ── Button dispatch ───────────────────────────────────────────────────────────

static const iris_physical_button_t *find_physical_button(const iris_state_t *state, uint8_t button_code)
{
    if (!state) {
        return NULL;
    }

    for (uint8_t button_index = 0; button_index < state->physical_button_count; button_index++) {
        if (state->physical_buttons[button_index].button_code == button_code) {
            return &state->physical_buttons[button_index];
        }
    }

    return NULL;
}

static const iris_physical_button_t *resolve_physical_button(const iris_runtime_t *runtime, uint8_t button_code)
{
    const iris_state_t *current = iris_runtime_current_state(runtime);
    const iris_physical_button_t *button = find_physical_button(current, button_code);

    if (!button && current->state_type == IRIS_STATE_EPHEMERAL && current->button_fallback) {
        button = find_physical_button(iris_runtime_active_state(runtime), button_code);
    }

    return button;
}

static void move_selection(iris_runtime_t *runtime, int direction)
{
    const iris_state_t *current = iris_runtime_current_state(runtime);
    uint16_t *selected = &runtime->selected_index[runtime->stack_depth - 1];

    if (current->screen_button_count == 0) {
        return;
    }

    if (direction < 0 && *selected > 0) {
        (*selected)--;
        mark_view_changed(runtime);
    } else if (direction > 0 && *selected + 1 < current->screen_button_count) {
        (*selected)++;
        mark_view_changed(runtime);
    }
}

static void run_selected_screen_button(iris_runtime_t *runtime)
{
    const iris_state_t *current = iris_runtime_current_state(runtime);
    uint16_t selected = iris_runtime_selected_index(runtime);

    if (selected >= current->screen_button_count) {
        return;
    }

    const iris_screen_button_t *button = &current->screen_buttons[selected];

    if (button->assignment_type == IRIS_ASSIGN_SEQUENCE) {
        iris_runtime_run_sequence(runtime, button->sequence_id);
    } else if (button->assignment_type == IRIS_ASSIGN_ACTION) {
        iris_runtime_run_action(runtime, &button->action, false);
    }
}

static void handle_menu_button(iris_runtime_t *runtime, uint8_t button_code, iris_button_event_type_t event_type)
{
    bool is_press = event_type == IRIS_BUTTON_EVENT_PRESS;
    bool is_press_or_repeat = is_press || event_type == IRIS_BUTTON_EVENT_REPEAT;

    switch (button_code) {
        case IRIS_BUTTON_MENU_UP:
            if (is_press_or_repeat) {
                move_selection(runtime, -1);
            }
            break;

        case IRIS_BUTTON_MENU_DOWN:
            if (is_press_or_repeat) {
                move_selection(runtime, 1);
            }
            break;

        case IRIS_BUTTON_MENU_SELECT:
            if (is_press) {
                run_selected_screen_button(runtime);
            }
            break;

        case IRIS_BUTTON_MENU_BACK:
            if (is_press) {
                go_back(runtime);
            }
            break;

        case IRIS_BUTTON_MENU_HOME:
            if (is_press) {
                go_home(runtime);
            }
            break;

        default:
            break;
    }
}

void iris_runtime_handle_button(iris_runtime_t *runtime, uint8_t button_code, iris_button_event_type_t event_type)
{
    if (iris_button_is_menu(button_code)) {
        handle_menu_button(runtime, button_code, event_type);
        return;
    }

    if (event_type == IRIS_BUTTON_EVENT_RELEASE) {
        return;
    }

    bool is_repeat = event_type == IRIS_BUTTON_EVENT_REPEAT;

    if (is_repeat && !iris_button_repeats(button_code)) {
        return;
    }

    const iris_physical_button_t *button = resolve_physical_button(runtime, button_code);

    if (!button) {
        // An unassigned power button still does something useful: end the activity.
        if (button_code == IRIS_BUTTON_POWER && !is_repeat) {
            iris_runtime_power_off_all(runtime);
        }

        return;
    }

    if (button->assignment_type == IRIS_ASSIGN_SEQUENCE) {
        // Repeating a whole sequence while a button is held is never what the
        // user wants; only single actions repeat.
        if (!is_repeat) {
            iris_runtime_run_sequence(runtime, button->sequence_id);
        }

        return;
    }

    iris_runtime_run_action(runtime, &button->action, is_repeat);
}

// ── View ──────────────────────────────────────────────────────────────────────

const iris_state_t *iris_runtime_current_state(const iris_runtime_t *runtime)
{
    return iris_config_get_state(runtime->config, runtime->stack[runtime->stack_depth - 1]);
}

const iris_state_t *iris_runtime_active_state(const iris_runtime_t *runtime)
{
    if (runtime->active_state_id == IRIS_NO_ID) {
        return NULL;
    }

    return iris_config_get_state(runtime->config, runtime->active_state_id);
}

uint16_t iris_runtime_selected_index(const iris_runtime_t *runtime)
{
    return runtime->selected_index[runtime->stack_depth - 1];
}

uint32_t iris_runtime_view_generation(const iris_runtime_t *runtime)
{
    return runtime->view_generation;
}

// ── Lifecycle ─────────────────────────────────────────────────────────────────

esp_err_t iris_runtime_init(iris_runtime_t *runtime, const iris_config_t *config, const iris_runtime_hooks_t *hooks)
{
    memset(runtime, 0, sizeof(*runtime));

    const iris_state_t *root = iris_config_get_root_state(config);

    if (!root || !hooks->send_function) {
        return ESP_ERR_INVALID_ARG;
    }

    runtime->config          = config;
    runtime->hooks           = *hooks;
    runtime->active_state_id = IRIS_NO_ID;
    reset_stack(runtime, root->id);

    return iris_power_tracker_init(&runtime->power, config);
}

void iris_runtime_deinit(iris_runtime_t *runtime)
{
    iris_power_tracker_free(&runtime->power);
}

// ── Session persistence ───────────────────────────────────────────────────────
// Layout: version(1) active_state_id(2) entry_count(2) then per entry
// device_id(2) state(1). Little-endian, matching the config file.

size_t iris_runtime_session_size(const iris_runtime_t *runtime)
{
    return 5 + (size_t)runtime->power.entry_count * 3;
}

size_t iris_runtime_save_session(const iris_runtime_t *runtime, uint8_t *buffer, size_t buffer_length)
{
    size_t required_length = iris_runtime_session_size(runtime);

    if (buffer_length < required_length) {
        return 0;
    }

    buffer[0] = IRIS_RUNTIME_SESSION_VERSION;
    buffer[1] = runtime->active_state_id & 0xFF;
    buffer[2] = runtime->active_state_id >> 8;
    buffer[3] = runtime->power.entry_count & 0xFF;
    buffer[4] = runtime->power.entry_count >> 8;

    for (uint16_t entry_index = 0; entry_index < runtime->power.entry_count; entry_index++) {
        const iris_device_power_t *entry = &runtime->power.entries[entry_index];
        uint8_t *entry_bytes = buffer + 5 + entry_index * 3;
        entry_bytes[0] = entry->device_id & 0xFF;
        entry_bytes[1] = entry->device_id >> 8;
        entry_bytes[2] = (uint8_t)entry->state;
    }

    return required_length;
}

void iris_runtime_restore_session(iris_runtime_t *runtime, const uint8_t *buffer, size_t buffer_length)
{
    if (buffer_length < 5 || buffer[0] != IRIS_RUNTIME_SESSION_VERSION) {
        return;
    }

    iris_state_id_t active_state_id = (iris_state_id_t)(buffer[1] | (buffer[2] << 8));
    uint16_t entry_count            = (uint16_t)(buffer[3] | (buffer[4] << 8));

    if (buffer_length < 5 + (size_t)entry_count * 3) {
        return;
    }

    for (uint16_t entry_index = 0; entry_index < entry_count; entry_index++) {
        const uint8_t *entry_bytes = buffer + 5 + entry_index * 3;
        iris_device_id_t device_id = (iris_device_id_t)(entry_bytes[0] | (entry_bytes[1] << 8));
        uint8_t state              = entry_bytes[2];

        if (state <= IRIS_POWER_ON) {
            iris_power_tracker_set(&runtime->power, device_id, (iris_power_state_t)state);
        }
    }

    const iris_state_t *active_state = iris_config_get_state(runtime->config, active_state_id);

    if (active_state && active_state->state_type == IRIS_STATE_PERSISTENT) {
        runtime->active_state_id = active_state->id;
        reset_stack(runtime, active_state->id);
    }
}
