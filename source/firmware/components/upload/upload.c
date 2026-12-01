#include "upload.h"
#include "upload_protocol.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "upload";

#define UPLOAD_UART                 UART_NUM_0
#define UPLOAD_RX_BUFFER_SIZE       4096
#define UPLOAD_MAX_FILE_SIZE        (128 * 1024)
#define UPLOAD_BYTE_TIMEOUT_MS      3000
#define UPLOAD_TASK_STACK_SIZE      4096
#define UPLOAD_TASK_PRIORITY        4
#define UPLOAD_RESTART_DELAY_MS     500

static uint8_t format_version;
static upload_validate_fn_t validate_callback;
static upload_store_fn_t store_callback;

static void reply(const char *format, ...) __attribute__((format(printf, 1, 2)));

static void reply(const char *format, ...)
{
    // Framed as "\n<text>\n" so the reply starts on its own line even if a log
    // line was cut off mid-way on the shared UART.
    char line[UPLOAD_MAX_LINE_LENGTH + 2];
    size_t text_capacity = sizeof(line) - 2;

    va_list arguments;
    va_start(arguments, format);
    int formatted_length = vsnprintf(line + 1, text_capacity, format, arguments);
    va_end(arguments);

    if (formatted_length < 0) {
        return;
    }

    size_t text_length = (size_t)formatted_length < text_capacity - 1 ? (size_t)formatted_length : text_capacity - 1;
    line[0]               = '\n';
    line[1 + text_length] = '\n';
    uart_write_bytes(UPLOAD_UART, line, text_length + 2);
}

static void receive_file(const upload_command_t *command)
{
    if (command->byte_length > UPLOAD_MAX_FILE_SIZE) {
        reply("IRIS ERROR too large");
        return;
    }

    uint8_t *buffer = malloc(command->byte_length);

    if (!buffer) {
        reply("IRIS ERROR out of memory");
        return;
    }

    reply("IRIS READY");

    size_t received_length = 0;

    while (received_length < command->byte_length) {
        int chunk_length = uart_read_bytes(UPLOAD_UART, buffer + received_length, command->byte_length - received_length, pdMS_TO_TICKS(UPLOAD_BYTE_TIMEOUT_MS));

        if (chunk_length <= 0) {
            free(buffer);
            reply("IRIS ERROR timeout after %u of %lu bytes", (unsigned)received_length, (unsigned long)command->byte_length);
            return;
        }

        received_length += (size_t)chunk_length;
    }

    if (upload_crc32_update(0, buffer, received_length) != command->crc32) {
        free(buffer);
        reply("IRIS ERROR crc mismatch");
        return;
    }

    if (validate_callback(buffer, received_length) != ESP_OK) {
        free(buffer);
        reply("IRIS ERROR invalid config");
        return;
    }

    esp_err_t error = store_callback(buffer, received_length);
    free(buffer);

    if (error != ESP_OK) {
        reply("IRIS ERROR write failed");
        return;
    }

    ESP_LOGI(TAG, "stored %u byte config; restarting", (unsigned)received_length);
    reply("IRIS OK");
    uart_wait_tx_done(UPLOAD_UART, pdMS_TO_TICKS(100));
    vTaskDelay(pdMS_TO_TICKS(UPLOAD_RESTART_DELAY_MS));
    esp_restart();
}

static void upload_task(void *argument)
{
    (void)argument;
    upload_line_buffer_t line_buffer = {0};
    uint8_t byte;

    while (true) {
        if (uart_read_bytes(UPLOAD_UART, &byte, 1, portMAX_DELAY) != 1) {
            continue;
        }

        if (!upload_line_buffer_push(&line_buffer, byte)) {
            continue;
        }

        upload_command_t command;

        if (!upload_parse_command(line_buffer.text, &command)) {
            continue;
        }

        switch (command.type) {
            case UPLOAD_COMMAND_PING:
                reply("IRIS PONG %d %u", UPLOAD_PROTOCOL_VERSION, format_version);
                break;

            case UPLOAD_COMMAND_PUT:
                receive_file(&command);
                break;

            default:
                reply("IRIS ERROR unknown command");
                break;
        }
    }
}

esp_err_t upload_start(uint8_t config_format_version, upload_validate_fn_t validate, upload_store_fn_t store)
{
    format_version    = config_format_version;
    validate_callback = validate;
    store_callback    = store;

    // The console already owns UART0's pins and baud rate; installing the
    // driver only adds a receive buffer so this task can read from it. Log
    // output keeps flowing through the same UART.
    esp_err_t error = uart_driver_install(UPLOAD_UART, UPLOAD_RX_BUFFER_SIZE, 0, 0, NULL, 0);

    if (error != ESP_OK) {
        return error;
    }

    BaseType_t created = xTaskCreate(upload_task, "upload", UPLOAD_TASK_STACK_SIZE, NULL, UPLOAD_TASK_PRIORITY, NULL);

    return created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
