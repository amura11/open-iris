idf_component_register(
    SRCS "display.c"
    INCLUDE_DIRS "include"
    REQUIRES board driver esp_lcd log
    PRIV_REQUIRES espressif__esp_lvgl_port espressif__esp_lcd_ili9341 lvgl__lvgl
)
