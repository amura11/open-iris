#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "board.h"
#include "config.h"
#include "display.h"
#include "input.h"
#include "ir_encode.h"
#include "ir_tx.h"
#include "runtime.h"
#include "storage.h"
#include "ui.h"
#include "upload.h"

static const char *TAG = "main";

#define EVENT_QUEUE_LENGTH   16
#define NVS_NAMESPACE        "openiris"
#define NVS_SESSION_KEY      "session"

static iris_runtime_t runtime;
static uint32_t rendered_generation = UINT32_MAX;

// ── Rendering ─────────────────────────────────────────────────────────────────

static void render_if_changed(void)
{
    uint32_t generation = iris_runtime_view_generation(&runtime);

    if (generation == rendered_generation) {
        return;
    }

    rendered_generation = generation;
    ui_show_state(iris_runtime_current_state(&runtime), iris_runtime_selected_index(&runtime), iris_runtime_active_state(&runtime));
}

// ── Session persistence ───────────────────────────────────────────────────────

static void save_session(void)
{
    uint8_t buffer[256];
    size_t session_length = iris_runtime_save_session(&runtime, buffer, sizeof(buffer));
    nvs_handle_t handle;

    if (session_length == 0 || nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) {
        return;
    }

    nvs_set_blob(handle, NVS_SESSION_KEY, buffer, session_length);
    nvs_commit(handle);
    nvs_close(handle);
}

static void restore_session(void)
{
    uint8_t buffer[256];
    size_t session_length = sizeof(buffer);
    nvs_handle_t handle;

    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) {
        return;
    }

    if (nvs_get_blob(handle, NVS_SESSION_KEY, buffer, &session_length) == ESP_OK) {
        iris_runtime_restore_session(&runtime, buffer, session_length);
    }

    nvs_close(handle);
}

static void clear_session(void)
{
    nvs_handle_t handle;

    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_erase_key(handle, NVS_SESSION_KEY);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

// ── Runtime hooks ─────────────────────────────────────────────────────────────

static esp_err_t send_function(void *context, const iris_device_t *device, const iris_function_t *function, uint16_t data, bool is_repeat)
{
    (void)context;
    (void)data;

    if (function->device_type != IRIS_DEVICE_TYPE_IR) {
        ESP_LOGW(TAG, "%s → %s: device type %d not supported yet", device->name, function->name, function->device_type);
        return ESP_ERR_NOT_SUPPORTED;
    }

    ESP_LOGI(TAG, "%s → %s%s", device->name, function->name, is_repeat ? " (repeat)" : "");

    ui_set_transmitting(true);
    esp_err_t error = ir_tx_send(function->data.ir.protocol, function->data.ir.code, is_repeat);
    ui_set_transmitting(false);

    return error;
}

static void delay_ms(void *context, uint32_t milliseconds)
{
    (void)context;

    // Sequences can navigate and then pause; show the new screen during the pause.
    render_if_changed();
    vTaskDelay(pdMS_TO_TICKS(milliseconds));
}

static void session_changed(void *context)
{
    (void)context;
    save_session();
}

// ── Upload callbacks ──────────────────────────────────────────────────────────

static esp_err_t validate_config(const uint8_t *data, size_t length)
{
    iris_config_t *candidate = NULL;
    esp_err_t error = iris_config_load_buffer(data, length, &candidate);

    if (error == ESP_OK) {
        iris_config_free(candidate);
    }

    return error;
}

static esp_err_t store_config(const uint8_t *data, size_t length)
{
    const char *destination = NULL;
    esp_err_t error = storage_write_config(data, length, &destination);

    if (error == ESP_OK) {
        ESP_LOGI(TAG, "config written to %s", destination);
        // Device and state IDs in the old session may mean something else now.
        clear_session();
    }

    return error;
}

// ── Startup ───────────────────────────────────────────────────────────────────

static void init_nvs(void)
{
    esp_err_t error = nvs_flash_init();

    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }

    ESP_ERROR_CHECK(error);
}

static iris_config_t *load_config(void)
{
    uint8_t *buffer = NULL;
    size_t length = 0;
    const char *source = NULL;
    esp_err_t error = storage_read_config(&buffer, &length, &source);

    if (error != ESP_OK) {
        ESP_LOGW(TAG, "no config in %s: %s", source, esp_err_to_name(error));
        ui_show_message("No configuration", "Connect the remote over USB and use \"Send to remote\" in the configurator.");
        return NULL;
    }

    iris_config_t *config = NULL;
    error = iris_config_load_buffer(buffer, length, &config);
    free(buffer);

    if (error != ESP_OK) {
        ESP_LOGE(TAG, "config in %s is invalid: %s", source, esp_err_to_name(error));
        ui_show_message("Invalid configuration", "The stored remote.bin could not be read. Send a new one from the configurator.");
        return NULL;
    }

    ESP_LOGI(TAG, "config loaded from %s (%u bytes)", source, (unsigned)length);

    return config;
}

// Keeps the device alive for uploads when there is nothing else to run.
static void idle_forever(void)
{
    while (true) {
        vTaskDelay(portMAX_DELAY);
    }
}

void app_main(void)
{
    init_nvs();
    ESP_ERROR_CHECK(board_spi_bus_init());
    ESP_ERROR_CHECK(display_init());
    ui_init();
    ui_show_message("Starting", NULL);

    ESP_ERROR_CHECK(storage_init());
    ESP_ERROR_CHECK(ir_tx_init(BOARD_IR_LED_GPIO));
    ESP_ERROR_CHECK(upload_start(IRIS_CONFIG_FORMAT_VERSION, validate_config, store_config));

    iris_config_t *config = load_config();

    if (!config) {
        idle_forever();
    }

    const iris_hardware_t *hardware = iris_config_get_hardware(config);

    if (!hardware) {
        ui_show_message("No button wiring", "This config has no [hardware] table. Export it from a layout that describes the remote's wiring.");
        idle_forever();
    }

    iris_runtime_hooks_t hooks = {
        .send_function   = send_function,
        .delay_ms        = delay_ms,
        .session_changed = session_changed,
        .context         = NULL,
    };

    ESP_ERROR_CHECK(iris_runtime_init(&runtime, config, &hooks));
    restore_session();

    QueueHandle_t event_queue = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(iris_button_event_t));
    ESP_ERROR_CHECK(input_start(hardware, event_queue));

    render_if_changed();

    iris_button_event_t event;

    while (true) {
        if (xQueueReceive(event_queue, &event, portMAX_DELAY) == pdTRUE) {
            iris_runtime_handle_button(&runtime, event.button_code, event.event_type);
            render_if_changed();
        }
    }
}
