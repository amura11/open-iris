idf_component_register(
    SRCS "ir_encode.c" "ir_tx.c"
    INCLUDE_DIRS "include"
    REQUIRES driver freertos log
)
