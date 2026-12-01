#include "storage.h"
#include "board.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "driver/sdspi_host.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

static const char *TAG = "storage";

#define SD_CONFIG_PATH    STORAGE_SD_MOUNT_POINT "/" STORAGE_CONFIG_FILE_NAME
#define FLASH_CONFIG_PATH STORAGE_FLASH_MOUNT_POINT "/" STORAGE_CONFIG_FILE_NAME

static sdmmc_card_t *sd_card = NULL;

static void mount_sd_card(void)
{
    if (BOARD_SD_CS_GPIO < 0) {
        return;
    }

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = BOARD_SPI_HOST;

    sdspi_device_config_t device_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    device_config.gpio_cs = BOARD_SD_CS_GPIO;
    device_config.host_id = BOARD_SPI_HOST;

    esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files              = 2,
        .allocation_unit_size   = 16 * 1024,
    };

    esp_err_t error = esp_vfs_fat_sdspi_mount(STORAGE_SD_MOUNT_POINT, &host, &device_config, &mount_config, &sd_card);

    if (error != ESP_OK) {
        ESP_LOGI(TAG, "no SD card (%s); using internal flash", esp_err_to_name(error));
        sd_card = NULL;
        return;
    }

    ESP_LOGI(TAG, "SD card mounted: %s", sd_card->cid.name);
}

esp_err_t storage_init(void)
{
    esp_vfs_littlefs_conf_t littlefs_config = {
        .base_path              = STORAGE_FLASH_MOUNT_POINT,
        .partition_label        = "storage",
        .format_if_mount_failed = true,
    };

    esp_err_t error = esp_vfs_littlefs_register(&littlefs_config);

    if (error != ESP_OK) {
        ESP_LOGE(TAG, "flash filesystem mount failed: %s", esp_err_to_name(error));
        return error;
    }

    mount_sd_card();

    return ESP_OK;
}

bool storage_sd_mounted(void)
{
    return sd_card != NULL;
}

static bool file_exists(const char *path)
{
    struct stat file_status;

    return stat(path, &file_status) == 0;
}

static esp_err_t read_file(const char *path, uint8_t **buffer_output, size_t *length_output)
{
    FILE *file = fopen(path, "rb");

    if (!file) {
        return ESP_ERR_NOT_FOUND;
    }

    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size <= 0 || file_size > STORAGE_MAX_CONFIG_SIZE) {
        fclose(file);
        ESP_LOGE(TAG, "%s has unusable size %ld", path, file_size);
        return ESP_ERR_INVALID_SIZE;
    }

    uint8_t *buffer = malloc((size_t)file_size);

    if (!buffer) {
        fclose(file);
        return ESP_ERR_NO_MEM;
    }

    size_t bytes_read = fread(buffer, 1, (size_t)file_size, file);
    fclose(file);

    if (bytes_read != (size_t)file_size) {
        free(buffer);
        return ESP_FAIL;
    }

    *buffer_output = buffer;
    *length_output = bytes_read;

    return ESP_OK;
}

esp_err_t storage_read_config(uint8_t **buffer_output, size_t *length_output, const char **source_output)
{
    if (storage_sd_mounted() && file_exists(SD_CONFIG_PATH)) {
        *source_output = "SD card";
        return read_file(SD_CONFIG_PATH, buffer_output, length_output);
    }

    *source_output = "flash";
    return read_file(FLASH_CONFIG_PATH, buffer_output, length_output);
}

esp_err_t storage_write_config(const uint8_t *data, size_t length, const char **destination_output)
{
    bool use_sd_card        = storage_sd_mounted();
    const char *final_path  = use_sd_card ? SD_CONFIG_PATH : FLASH_CONFIG_PATH;
    const char *temporary_path = use_sd_card ? STORAGE_SD_MOUNT_POINT "/remote.tmp" : STORAGE_FLASH_MOUNT_POINT "/remote.tmp";

    *destination_output = use_sd_card ? "SD card" : "flash";

    FILE *file = fopen(temporary_path, "wb");

    if (!file) {
        ESP_LOGE(TAG, "cannot create %s", temporary_path);
        return ESP_FAIL;
    }

    size_t bytes_written = fwrite(data, 1, length, file);
    bool flushed = fflush(file) == 0 && fsync(fileno(file)) == 0;
    fclose(file);

    if (bytes_written != length || !flushed) {
        unlink(temporary_path);
        return ESP_FAIL;
    }

    // FAT's rename() will not replace an existing file, so remove the old one
    // first. The window where neither exists is tiny, and a failed boot simply
    // shows the "no configuration" screen, from which a new upload recovers.
    unlink(final_path);

    if (rename(temporary_path, final_path) != 0) {
        ESP_LOGE(TAG, "cannot rename %s to %s", temporary_path, final_path);
        return ESP_FAIL;
    }

    return ESP_OK;
}
