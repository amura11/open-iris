idf_component_register(
    SRCS "runtime.c" "power.c"
    INCLUDE_DIRS "include"
    REQUIRES config log types
)
