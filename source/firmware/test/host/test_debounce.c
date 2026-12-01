#include "test_framework.h"
#include "debounce.h"

static const debounce_config_t config = {
    .threshold_samples  = 4,
    .scan_period_ms     = 5,
    .repeat_delay_ms    = 400,
    .repeat_interval_ms = 100,
};

static int count_events(debounce_input_t *input, bool raw_active, int tick_count, debounce_event_t wanted_event)
{
    int event_count = 0;

    for (int tick = 0; tick < tick_count; tick++) {
        if (debounce_update(input, &config, raw_active) == wanted_event) {
            event_count++;
        }
    }

    return event_count;
}

static void test_press_requires_stable_samples(void)
{
    debounce_input_t input = {0};

    EXPECT_EQ(DEBOUNCE_EVENT_NONE, debounce_update(&input, &config, true));
    EXPECT_EQ(DEBOUNCE_EVENT_NONE, debounce_update(&input, &config, true));
    EXPECT_EQ(DEBOUNCE_EVENT_NONE, debounce_update(&input, &config, true));
    EXPECT_EQ(DEBOUNCE_EVENT_PRESSED, debounce_update(&input, &config, true));
    EXPECT_EQ(DEBOUNCE_EVENT_NONE, debounce_update(&input, &config, true));
}

static void test_bounce_is_rejected(void)
{
    debounce_input_t input = {0};
    int press_count = 0;

    for (int tick = 0; tick < 40; tick++) {
        if (debounce_update(&input, &config, tick % 2 == 0) == DEBOUNCE_EVENT_PRESSED) {
            press_count++;
        }
    }

    EXPECT_EQ(0, press_count);
}

static void test_release_after_press(void)
{
    debounce_input_t input = {0};

    EXPECT_EQ(1, count_events(&input, true, 10, DEBOUNCE_EVENT_PRESSED));
    EXPECT_EQ(1, count_events(&input, false, 10, DEBOUNCE_EVENT_RELEASED));
    EXPECT_TRUE(!input.pressed);
}

static void test_repeat_timing(void)
{
    debounce_input_t input = {0};

    count_events(&input, true, 4, DEBOUNCE_EVENT_PRESSED);

    // 400 ms delay then every 100 ms: over one second of holding, 7 repeats
    // (at 400, 500, ..., 1000 ms).
    EXPECT_EQ(7, count_events(&input, true, 1000 / 5, DEBOUNCE_EVENT_REPEAT));
}

void run_debounce_tests(void)
{
    RUN_TEST(test_press_requires_stable_samples);
    RUN_TEST(test_bounce_is_rejected);
    RUN_TEST(test_release_after_press);
    RUN_TEST(test_repeat_timing);
}
