idf_component_register(
    SRCS "input.c" "debounce.c"
    INCLUDE_DIRS "include"
    REQUIRES board driver esp_rom freertos log types
)
