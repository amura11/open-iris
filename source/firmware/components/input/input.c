#include "input.h"
#include "debounce.h"
#include "board.h"
#include <string.h>
#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/task.h"

static const char *TAG = "input";

#define INPUT_SCAN_PERIOD_MS       5
#define INPUT_MUX_SETTLE_US        3    // 74HC151 propagation is ~20 ns; this covers input RC
#define INPUT_ENCODER_COUNT_LIMIT  10000
#define INPUT_TASK_STACK_SIZE      3072
#define INPUT_TASK_PRIORITY        6

static const debounce_config_t debounce_config = {
    .threshold_samples  = 4,
    .scan_period_ms     = INPUT_SCAN_PERIOD_MS,
    .repeat_delay_ms    = 400,
    .repeat_interval_ms = 110,
};

static const gpio_num_t mux_select_gpios[3] = { BOARD_MUX_SELECT_0_GPIO, BOARD_MUX_SELECT_1_GPIO, BOARD_MUX_SELECT_2_GPIO };
static const gpio_num_t mux_output_gpios[IRIS_MAX_MUX_COUNT] = { BOARD_MUX_0_OUTPUT_GPIO, BOARD_MUX_1_OUTPUT_GPIO, BOARD_MUX_2_OUTPUT_GPIO };

static iris_hardware_t hardware_map;
static QueueHandle_t output_queue;
static debounce_input_t debounce_states[IRIS_INPUT_ADDRESS_COUNT];
static pcnt_unit_handle_t encoder_unit = NULL;
static int encoder_last_count          = 0;
static int encoder_accumulated_steps   = 0;

static void post_event(uint8_t button_code, iris_button_event_type_t event_type)
{
    iris_button_event_t event = { .button_code = button_code, .event_type = event_type };

    // Never block the scan loop; a full queue means the UI is busy (e.g. a long
    // sequence) and dropping input is better than replaying it late.
    if (xQueueSend(output_queue, &event, 0) != pdTRUE) {
        ESP_LOGW(TAG, "event queue full; dropped button 0x%02x", button_code);
    }
}

static void process_sample(uint8_t input_address, bool raw_active)
{
    uint8_t button_code = hardware_map.button_codes[input_address];

    if (button_code == IRIS_BUTTON_NONE) {
        return;
    }

    switch (debounce_update(&debounce_states[input_address], &debounce_config, raw_active)) {
        case DEBOUNCE_EVENT_PRESSED:
            post_event(button_code, IRIS_BUTTON_EVENT_PRESS);
            break;

        case DEBOUNCE_EVENT_REPEAT:
            if (iris_button_repeats(button_code)) {
                post_event(button_code, IRIS_BUTTON_EVENT_REPEAT);
            }
            break;

        case DEBOUNCE_EVENT_RELEASED:
            post_event(button_code, IRIS_BUTTON_EVENT_RELEASE);
            break;

        default:
            break;
    }
}

static void scan_muxes(void)
{
    for (uint8_t channel = 0; channel < IRIS_MUX_CHANNEL_COUNT; channel++) {
        gpio_set_level(mux_select_gpios[0], channel & 0x01);
        gpio_set_level(mux_select_gpios[1], (channel >> 1) & 0x01);
        gpio_set_level(mux_select_gpios[2], (channel >> 2) & 0x01);
        esp_rom_delay_us(INPUT_MUX_SETTLE_US);

        // All muxes share the select lines, so one settle covers every mux.
        for (uint8_t mux_index = 0; mux_index < hardware_map.mux_count; mux_index++) {
            bool level_high = gpio_get_level(mux_output_gpios[mux_index]) != 0;
            process_sample((uint8_t)((mux_index << 3) | channel), level_high == hardware_map.active_high);
        }
    }
}

static void scan_encoder(void)
{
    if (hardware_map.button_codes[IRIS_INPUT_ADDRESS_ENCODER_PUSH] != IRIS_BUTTON_NONE) {
        process_sample(IRIS_INPUT_ADDRESS_ENCODER_PUSH, gpio_get_level(BOARD_ENCODER_PUSH_GPIO) == 0);
    }

    if (!encoder_unit) {
        return;
    }

    int count = 0;
    pcnt_unit_get_count(encoder_unit, &count);
    encoder_accumulated_steps += count - encoder_last_count;
    encoder_last_count = count;

    // Keep well inside the counter limits. The few counts that may land
    // between the read and the clear are negligible for a hand-turned knob.
    if (count > INPUT_ENCODER_COUNT_LIMIT / 2 || count < -INPUT_ENCODER_COUNT_LIMIT / 2) {
        pcnt_unit_clear_count(encoder_unit);
        encoder_last_count = 0;
    }

    while (encoder_accumulated_steps >= BOARD_ENCODER_STEPS_PER_DETENT) {
        encoder_accumulated_steps -= BOARD_ENCODER_STEPS_PER_DETENT;
        uint8_t button_code = hardware_map.button_codes[IRIS_INPUT_ADDRESS_ENCODER_CW];

        if (button_code != IRIS_BUTTON_NONE) {
            post_event(button_code, IRIS_BUTTON_EVENT_PRESS);
            post_event(button_code, IRIS_BUTTON_EVENT_RELEASE);
        }
    }

    while (encoder_accumulated_steps <= -BOARD_ENCODER_STEPS_PER_DETENT) {
        encoder_accumulated_steps += BOARD_ENCODER_STEPS_PER_DETENT;
        uint8_t button_code = hardware_map.button_codes[IRIS_INPUT_ADDRESS_ENCODER_CCW];

        if (button_code != IRIS_BUTTON_NONE) {
            post_event(button_code, IRIS_BUTTON_EVENT_PRESS);
            post_event(button_code, IRIS_BUTTON_EVENT_RELEASE);
        }
    }
}

static void input_task(void *argument)
{
    (void)argument;
    TickType_t last_wake_time = xTaskGetTickCount();

    while (true) {
        scan_muxes();
        scan_encoder();
        vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(INPUT_SCAN_PERIOD_MS));
    }
}

static esp_err_t configure_muxes(void)
{
    if (hardware_map.mux_count == 0) {
        return ESP_OK;
    }

    gpio_config_t select_config = {
        .pin_bit_mask = (1ULL << mux_select_gpios[0]) | (1ULL << mux_select_gpios[1]) | (1ULL << mux_select_gpios[2]),
        .mode         = GPIO_MODE_OUTPUT,
    };

    esp_err_t error = gpio_config(&select_config);

    if (error != ESP_OK) {
        return error;
    }

    uint64_t output_mask = 0;

    for (uint8_t mux_index = 0; mux_index < hardware_map.mux_count; mux_index++) {
        output_mask |= 1ULL << mux_output_gpios[mux_index];
    }

    // The 74HC151 drives Y actively, so no pull is needed (GPIO 34–39 have none anyway).
    gpio_config_t output_config = {
        .pin_bit_mask = output_mask,
        .mode         = GPIO_MODE_INPUT,
    };

    return gpio_config(&output_config);
}

static bool encoder_rotation_mapped(void)
{
    return hardware_map.button_codes[IRIS_INPUT_ADDRESS_ENCODER_CW] != IRIS_BUTTON_NONE
        || hardware_map.button_codes[IRIS_INPUT_ADDRESS_ENCODER_CCW] != IRIS_BUTTON_NONE;
}

static esp_err_t configure_encoder(void)
{
    if (hardware_map.button_codes[IRIS_INPUT_ADDRESS_ENCODER_PUSH] != IRIS_BUTTON_NONE) {
        gpio_config_t push_config = {
            .pin_bit_mask = 1ULL << BOARD_ENCODER_PUSH_GPIO,
            .mode         = GPIO_MODE_INPUT,
            .pull_up_en   = GPIO_PULLUP_ENABLE,
        };

        esp_err_t error = gpio_config(&push_config);

        if (error != ESP_OK) {
            return error;
        }
    }

    if (!encoder_rotation_mapped()) {
        return ESP_OK;
    }

    pcnt_unit_config_t unit_config = {
        .high_limit = INPUT_ENCODER_COUNT_LIMIT,
        .low_limit  = -INPUT_ENCODER_COUNT_LIMIT,
    };

    ESP_ERROR_CHECK(pcnt_new_unit(&unit_config, &encoder_unit));

    pcnt_glitch_filter_config_t filter_config = { .max_glitch_ns = 1000 };
    ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(encoder_unit, &filter_config));

    // Full quadrature decoding: both channels count on both edges, giving four
    // counts per detent on common mechanical encoders.
    pcnt_chan_config_t channel_a_config = { .edge_gpio_num = BOARD_ENCODER_A_GPIO, .level_gpio_num = BOARD_ENCODER_B_GPIO };
    pcnt_chan_config_t channel_b_config = { .edge_gpio_num = BOARD_ENCODER_B_GPIO, .level_gpio_num = BOARD_ENCODER_A_GPIO };
    pcnt_channel_handle_t channel_a;
    pcnt_channel_handle_t channel_b;

    ESP_ERROR_CHECK(pcnt_new_channel(encoder_unit, &channel_a_config, &channel_a));
    ESP_ERROR_CHECK(pcnt_new_channel(encoder_unit, &channel_b_config, &channel_b));
    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(channel_a, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE));
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(channel_a, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(channel_b, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE));
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(channel_b, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));

    // PCNT does not configure pulls; most encoder modules have their own, but
    // enable the internal ones too so a bare encoder works.
    gpio_set_pull_mode(BOARD_ENCODER_A_GPIO, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(BOARD_ENCODER_B_GPIO, GPIO_PULLUP_ONLY);

    ESP_ERROR_CHECK(pcnt_unit_enable(encoder_unit));
    ESP_ERROR_CHECK(pcnt_unit_clear_count(encoder_unit));

    return pcnt_unit_start(encoder_unit);
}

esp_err_t input_start(const iris_hardware_t *hardware, QueueHandle_t event_queue)
{
    hardware_map = *hardware;
    output_queue = event_queue;
    memset(debounce_states, 0, sizeof(debounce_states));

    esp_err_t error = configure_muxes();

    if (error != ESP_OK) {
        return error;
    }

    error = configure_encoder();

    if (error != ESP_OK) {
        return error;
    }

    ESP_LOGI(TAG, "scanning %u mux(es), encoder %s", hardware_map.mux_count, encoder_unit ? "on" : "off");

    BaseType_t created = xTaskCreate(input_task, "input", INPUT_TASK_STACK_SIZE, NULL, INPUT_TASK_PRIORITY, NULL);

    return created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
