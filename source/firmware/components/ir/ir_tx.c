#include "ir_tx.h"
#include "ir_encode.h"
#include "driver/rmt_tx.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ir_tx";

#define IR_RESOLUTION_HZ     1000000   // 1 tick = 1 µs, so pulse durations map directly
#define IR_CARRIER_DUTY      0.33f
#define IR_TRANSMIT_TIMEOUT_MS 500

static rmt_channel_handle_t tx_channel   = NULL;
static rmt_encoder_handle_t copy_encoder = NULL;
static uint32_t applied_carrier_hz       = 0;
static bool rc5_toggle                   = false;

esp_err_t ir_tx_init(int gpio)
{
    rmt_tx_channel_config_t channel_config = {
        .gpio_num          = gpio,
        .clk_src           = RMT_CLK_SRC_DEFAULT,
        .resolution_hz     = IR_RESOLUTION_HZ,
        .mem_block_symbols = 64,
        .trans_queue_depth = 4,
    };

    esp_err_t error = rmt_new_tx_channel(&channel_config, &tx_channel);

    if (error != ESP_OK) {
        return error;
    }

    rmt_copy_encoder_config_t encoder_config = {};
    error = rmt_new_copy_encoder(&encoder_config, &copy_encoder);

    if (error != ESP_OK) {
        return error;
    }

    return rmt_enable(tx_channel);
}

static esp_err_t apply_carrier(uint32_t carrier_hz)
{
    if (carrier_hz == applied_carrier_hz) {
        return ESP_OK;
    }

    rmt_carrier_config_t carrier_config = {
        .frequency_hz = carrier_hz,
        .duty_cycle   = IR_CARRIER_DUTY,
    };

    esp_err_t error = rmt_apply_carrier(tx_channel, &carrier_config);

    if (error == ESP_OK) {
        applied_carrier_hz = carrier_hz;
    }

    return error;
}

esp_err_t ir_tx_send(uint8_t protocol, uint64_t code, bool is_repeat)
{
    if (!tx_channel) {
        return ESP_ERR_INVALID_STATE;
    }

    // RC5 receivers use the toggle bit to tell a new press from a held key.
    if (protocol == IR_PROTOCOL_RC5 && !is_repeat) {
        rc5_toggle = !rc5_toggle;
    }

    ir_frame_t frame;
    esp_err_t error = ir_encode(protocol, code, is_repeat, rc5_toggle, &frame);

    if (error != ESP_OK) {
        ESP_LOGW(TAG, "cannot encode protocol 0x%02x: %s", protocol, esp_err_to_name(error));
        return error;
    }

    rmt_symbol_word_t symbols[IR_MAX_PULSES];
    uint32_t frame_duration_us = 0;

    for (uint16_t pulse_index = 0; pulse_index < frame.pulse_count; pulse_index++) {
        symbols[pulse_index] = (rmt_symbol_word_t){
            .level0    = 1,
            .duration0 = frame.pulses[pulse_index].mark_us,
            .level1    = 0,
            .duration1 = frame.pulses[pulse_index].space_us,
        };
        frame_duration_us += frame.pulses[pulse_index].mark_us + frame.pulses[pulse_index].space_us;
    }

    error = apply_carrier(frame.carrier_hz);

    if (error != ESP_OK) {
        return error;
    }

    rmt_transmit_config_t transmit_config = { .loop_count = 0 };

    for (uint8_t frame_index = 0; frame_index < frame.frame_count; frame_index++) {
        if (frame_index > 0 && frame.frame_period_us > frame_duration_us) {
            uint32_t gap_us = frame.frame_period_us - frame_duration_us;
            vTaskDelay(pdMS_TO_TICKS((gap_us + 999) / 1000));
        }

        error = rmt_transmit(tx_channel, copy_encoder, symbols, frame.pulse_count * sizeof(rmt_symbol_word_t), &transmit_config);

        if (error == ESP_OK) {
            error = rmt_tx_wait_all_done(tx_channel, IR_TRANSMIT_TIMEOUT_MS);
        }

        if (error != ESP_OK) {
            ESP_LOGE(TAG, "transmit failed: %s", esp_err_to_name(error));
            return error;
        }
    }

    ESP_LOGD(TAG, "sent protocol 0x%02x code 0x%llx%s", protocol, (unsigned long long)code, is_repeat ? " (repeat)" : "");

    return ESP_OK;
}
