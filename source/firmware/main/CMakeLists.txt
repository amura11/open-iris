idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES board config display input ir nvs_flash runtime storage ui upload
)
