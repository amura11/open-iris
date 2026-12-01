idf_component_register(
    SRCS "ui.c"
    INCLUDE_DIRS "include"
    REQUIRES types
    PRIV_REQUIRES display lvgl__lvgl
)
