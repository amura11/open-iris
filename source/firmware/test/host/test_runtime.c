#include "test_framework.h"
#include "runtime.h"
#include <stdlib.h>

// Scenario built on fixtures/remote.bin — see firmware-config.fixture.ts:
//   state 0 Home (root):        screen [Watch TV → navigate 1, Lights → REST fn 20, Spare]
//   state 1 Watch TV (persist): devices {0 TV toggle, 1 Receiver discrete}, on_activate seq 1,
//                               VOL_UP → fn 12, POWER → seq 0, screen [Menu → navigate 2]
//   state 2 Menu (ephemeral):   fallback on, DPAD_UP → fn 1
//   seq 0 (250 ms): power-off-active, navigate 0
//   seq 1 (400 ms): pause 1500, fn 2 (HDMI 1)

#define MAX_RECORDED 32

typedef struct
{
    iris_function_id_t sent_functions[MAX_RECORDED];
    bool sent_repeat_flags[MAX_RECORDED];
    int sent_count;
    uint32_t delays[MAX_RECORDED];
    int delay_count;
    int session_change_count;
} recorder_t;

static esp_err_t record_send(void *context, const iris_device_t *device, const iris_function_t *function, uint16_t data, bool is_repeat)
{
    (void)device;
    (void)data;
    recorder_t *recorder = context;

    if (recorder->sent_count < MAX_RECORDED) {
        recorder->sent_repeat_flags[recorder->sent_count] = is_repeat;
        recorder->sent_functions[recorder->sent_count++]  = function->id;
    }

    return ESP_OK;
}

static void record_delay(void *context, uint32_t milliseconds)
{
    recorder_t *recorder = context;

    if (recorder->delay_count < MAX_RECORDED) {
        recorder->delays[recorder->delay_count++] = milliseconds;
    }
}

static void record_session_change(void *context)
{
    ((recorder_t *)context)->session_change_count++;
}

static iris_config_t *fixture_config = NULL;
static recorder_t recorder;
static iris_runtime_t runtime;

static void set_up(void)
{
    memset(&recorder, 0, sizeof(recorder));
    iris_runtime_hooks_t hooks = {
        .send_function   = record_send,
        .delay_ms        = record_delay,
        .session_changed = record_session_change,
        .context         = &recorder,
    };

    if (iris_runtime_init(&runtime, fixture_config, &hooks) != ESP_OK) {
        fprintf(stderr, "runtime init failed\n");
        exit(2);
    }
}

static void tear_down(void)
{
    iris_runtime_deinit(&runtime);
}

static void clear_recorder(void)
{
    memset(&recorder, 0, sizeof(recorder));
}

static void press(uint8_t button_code)
{
    iris_runtime_handle_button(&runtime, button_code, IRIS_BUTTON_EVENT_PRESS);
}

static void activate_watch_tv(void)
{
    press(IRIS_BUTTON_MENU_SELECT);  // "Watch TV" is the first screen button on Home
}

// ── Tests ─────────────────────────────────────────────────────────────────────

static void test_starts_on_root_with_no_activity(void)
{
    set_up();

    EXPECT_EQ(0, iris_runtime_current_state(&runtime)->id);
    EXPECT_TRUE(iris_runtime_active_state(&runtime) == NULL);
    EXPECT_EQ(0, iris_runtime_selected_index(&runtime));

    tear_down();
}

static void test_activation_powers_devices_then_runs_on_activate(void)
{
    set_up();
    activate_watch_tv();

    EXPECT_EQ(1, iris_runtime_current_state(&runtime)->id);
    EXPECT_EQ(1, iris_runtime_active_state(&runtime)->id);

    REQUIRE(recorder.sent_count == 3);
    EXPECT_EQ(0, recorder.sent_functions[0]);   // TV toggle (assumed unknown → send)
    EXPECT_EQ(10, recorder.sent_functions[1]);  // Receiver discrete on
    EXPECT_EQ(2, recorder.sent_functions[2]);   // on_activate: HDMI 1

    REQUIRE(recorder.delay_count == 3);
    EXPECT_EQ(IRIS_POWER_COMMAND_GAP_MS, recorder.delays[0]);
    EXPECT_EQ(1500, recorder.delays[1]);        // pause action
    EXPECT_EQ(400, recorder.delays[2]);         // sequence inter-action delay

    EXPECT_EQ(IRIS_POWER_ON, iris_power_tracker_get(&runtime.power, 0));
    EXPECT_EQ(IRIS_POWER_ON, iris_power_tracker_get(&runtime.power, 1));
    EXPECT_TRUE(recorder.session_change_count > 0);

    tear_down();
}

static void test_reactivating_active_state_sends_nothing(void)
{
    set_up();
    activate_watch_tv();
    iris_runtime_navigate(&runtime, 0);
    clear_recorder();

    iris_runtime_navigate(&runtime, 1);

    EXPECT_EQ(0, recorder.sent_count);
    EXPECT_EQ(1, iris_runtime_current_state(&runtime)->id);

    tear_down();
}

static void test_toggle_device_is_not_toggled_when_already_on(void)
{
    set_up();
    iris_power_tracker_set(&runtime.power, 0, IRIS_POWER_ON);

    activate_watch_tv();

    REQUIRE(recorder.sent_count == 2);
    EXPECT_EQ(10, recorder.sent_functions[0]);  // only the receiver; the TV is already on
    EXPECT_EQ(2, recorder.sent_functions[1]);

    tear_down();
}

static void test_physical_button_and_repeat(void)
{
    set_up();
    activate_watch_tv();
    clear_recorder();

    press(IRIS_BUTTON_VOL_UP);
    iris_runtime_handle_button(&runtime, IRIS_BUTTON_VOL_UP, IRIS_BUTTON_EVENT_REPEAT);
    iris_runtime_handle_button(&runtime, IRIS_BUTTON_VOL_UP, IRIS_BUTTON_EVENT_RELEASE);

    REQUIRE(recorder.sent_count == 2);
    EXPECT_EQ(12, recorder.sent_functions[0]);
    EXPECT_TRUE(!recorder.sent_repeat_flags[0]);
    EXPECT_EQ(12, recorder.sent_functions[1]);
    EXPECT_TRUE(recorder.sent_repeat_flags[1]);

    tear_down();
}

static void test_non_repeating_buttons_ignore_repeat(void)
{
    set_up();
    activate_watch_tv();
    clear_recorder();

    iris_runtime_handle_button(&runtime, IRIS_BUTTON_POWER, IRIS_BUTTON_EVENT_REPEAT);

    EXPECT_EQ(0, recorder.sent_count);
    EXPECT_EQ(1, iris_runtime_active_state(&runtime)->id);

    tear_down();
}

static void test_ephemeral_fallback_and_back(void)
{
    set_up();
    activate_watch_tv();
    press(IRIS_BUTTON_MENU_SELECT);  // "Menu" on Watch TV pushes the ephemeral state
    clear_recorder();

    EXPECT_EQ(2, iris_runtime_current_state(&runtime)->id);

    press(IRIS_BUTTON_DPAD_UP);  // defined on Menu itself
    press(IRIS_BUTTON_VOL_UP);   // falls back to Watch TV
    press(IRIS_BUTTON_MUTE);     // defined nowhere: inert

    REQUIRE(recorder.sent_count == 2);
    EXPECT_EQ(1, recorder.sent_functions[0]);
    EXPECT_EQ(12, recorder.sent_functions[1]);

    press(IRIS_BUTTON_MENU_BACK);
    EXPECT_EQ(1, iris_runtime_current_state(&runtime)->id);

    tear_down();
}

static void test_no_fallback_without_active_state(void)
{
    set_up();
    iris_runtime_navigate(&runtime, 2);  // Menu over Root, nothing active
    clear_recorder();

    press(IRIS_BUTTON_VOL_UP);

    EXPECT_EQ(0, recorder.sent_count);

    press(IRIS_BUTTON_MENU_BACK);
    EXPECT_EQ(0, iris_runtime_current_state(&runtime)->id);

    tear_down();
}

static void test_home_and_back_follow_navigation_table(void)
{
    set_up();

    press(IRIS_BUTTON_MENU_HOME);  // Root, no active: no-op
    EXPECT_EQ(0, iris_runtime_current_state(&runtime)->id);

    activate_watch_tv();
    press(IRIS_BUTTON_MENU_HOME);  // Active → Root
    EXPECT_EQ(0, iris_runtime_current_state(&runtime)->id);

    press(IRIS_BUTTON_MENU_BACK);  // Root with active → active
    EXPECT_EQ(1, iris_runtime_current_state(&runtime)->id);

    iris_runtime_navigate(&runtime, 2);
    press(IRIS_BUTTON_MENU_HOME);  // Ephemeral with active → active
    EXPECT_EQ(1, iris_runtime_current_state(&runtime)->id);

    tear_down();
}

static void test_power_sequence_turns_everything_off_and_goes_home(void)
{
    set_up();
    activate_watch_tv();
    clear_recorder();

    press(IRIS_BUTTON_POWER);  // assigned to seq 0: power-off-active, navigate 0

    REQUIRE(recorder.sent_count == 2);
    EXPECT_EQ(0, recorder.sent_functions[0]);   // TV toggle
    EXPECT_EQ(11, recorder.sent_functions[1]);  // Receiver discrete off
    EXPECT_TRUE(iris_runtime_active_state(&runtime) == NULL);
    EXPECT_EQ(0, iris_runtime_current_state(&runtime)->id);
    EXPECT_EQ(IRIS_POWER_OFF, iris_power_tracker_get(&runtime.power, 0));

    // Root has no POWER assignment: the built-in power-off runs, and with
    // everything already off it sends nothing.
    clear_recorder();
    press(IRIS_BUTTON_POWER);
    EXPECT_EQ(0, recorder.sent_count);

    tear_down();
}

static void test_power_off_all_treats_unknown_as_on(void)
{
    set_up();

    iris_runtime_power_off_all(&runtime);

    REQUIRE(recorder.sent_count == 2);
    EXPECT_EQ(0, recorder.sent_functions[0]);
    EXPECT_EQ(11, recorder.sent_functions[1]);

    tear_down();
}

static void test_selection_clamps_and_resets_per_level(void)
{
    set_up();

    press(IRIS_BUTTON_MENU_UP);
    EXPECT_EQ(0, iris_runtime_selected_index(&runtime));

    for (int step = 0; step < 5; step++) {
        iris_runtime_handle_button(&runtime, IRIS_BUTTON_MENU_DOWN, IRIS_BUTTON_EVENT_REPEAT);
    }

    EXPECT_EQ(2, iris_runtime_selected_index(&runtime));

    uint32_t generation = iris_runtime_view_generation(&runtime);
    press(IRIS_BUTTON_MENU_DOWN);
    EXPECT_EQ(generation, iris_runtime_view_generation(&runtime));

    iris_runtime_navigate(&runtime, 2);
    EXPECT_EQ(0, iris_runtime_selected_index(&runtime));

    press(IRIS_BUTTON_MENU_BACK);
    EXPECT_EQ(2, iris_runtime_selected_index(&runtime));  // restored on pop

    tear_down();
}

static void test_selecting_unassigned_screen_button_does_nothing(void)
{
    set_up();
    press(IRIS_BUTTON_MENU_DOWN);
    press(IRIS_BUTTON_MENU_DOWN);  // "Spare"
    press(IRIS_BUTTON_MENU_SELECT);

    EXPECT_EQ(0, recorder.sent_count);
    EXPECT_EQ(0, iris_runtime_current_state(&runtime)->id);

    tear_down();
}

static void test_session_round_trip(void)
{
    set_up();
    activate_watch_tv();

    uint8_t buffer[64];
    size_t session_length = iris_runtime_save_session(&runtime, buffer, sizeof(buffer));
    REQUIRE(session_length == iris_runtime_session_size(&runtime));
    EXPECT_EQ(0, iris_runtime_save_session(&runtime, buffer, 2));
    tear_down();

    set_up();
    iris_runtime_restore_session(&runtime, buffer, session_length);

    EXPECT_EQ(1, iris_runtime_active_state(&runtime)->id);
    EXPECT_EQ(1, iris_runtime_current_state(&runtime)->id);
    EXPECT_EQ(IRIS_POWER_ON, iris_power_tracker_get(&runtime.power, 0));
    EXPECT_EQ(0, recorder.sent_count);

    // Truncated or foreign sessions are ignored.
    tear_down();
    set_up();
    iris_runtime_restore_session(&runtime, buffer, session_length - 1);
    EXPECT_TRUE(iris_runtime_active_state(&runtime) == NULL);

    tear_down();
}

static void test_deep_ephemeral_stack_keeps_base(void)
{
    set_up();
    activate_watch_tv();

    // The fixture has a single ephemeral state and pushing the state already on
    // top is a no-op, so relabel the top entry before each push to grow the stack.
    for (int push_index = 0; push_index < 20; push_index++) {
        if (runtime.stack_depth > 1) {
            runtime.stack[runtime.stack_depth - 1] = 1;
        }

        iris_runtime_navigate(&runtime, 2);
    }

    EXPECT_TRUE(runtime.stack_depth <= IRIS_RUNTIME_MAX_STACK_DEPTH);
    EXPECT_EQ(1, runtime.stack[0]);

    tear_down();
}

void run_runtime_tests(void)
{
    FILE *file = fopen(IRIS_FIXTURE_DIRECTORY "/remote.bin", "rb");

    if (!file) {
        exit(2);
    }

    fseek(file, 0, SEEK_END);
    size_t length = (size_t)ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *bytes = malloc(length);
    size_t bytes_read = fread(bytes, 1, length, file);
    fclose(file);

    if (bytes_read != length || iris_config_load_buffer(bytes, length, &fixture_config) != ESP_OK) {
        exit(2);
    }

    free(bytes);

    RUN_TEST(test_starts_on_root_with_no_activity);
    RUN_TEST(test_activation_powers_devices_then_runs_on_activate);
    RUN_TEST(test_reactivating_active_state_sends_nothing);
    RUN_TEST(test_toggle_device_is_not_toggled_when_already_on);
    RUN_TEST(test_physical_button_and_repeat);
    RUN_TEST(test_non_repeating_buttons_ignore_repeat);
    RUN_TEST(test_ephemeral_fallback_and_back);
    RUN_TEST(test_no_fallback_without_active_state);
    RUN_TEST(test_home_and_back_follow_navigation_table);
    RUN_TEST(test_power_sequence_turns_everything_off_and_goes_home);
    RUN_TEST(test_power_off_all_treats_unknown_as_on);
    RUN_TEST(test_selection_clamps_and_resets_per_level);
    RUN_TEST(test_selecting_unassigned_screen_button_does_nothing);
    RUN_TEST(test_session_round_trip);
    RUN_TEST(test_deep_ephemeral_stack_keeps_base);

    iris_config_free(fixture_config);
}
