idf_component_register(
    SRCS "upload.c" "upload_protocol.c"
    INCLUDE_DIRS "include"
    REQUIRES driver esp_system freertos log
)
