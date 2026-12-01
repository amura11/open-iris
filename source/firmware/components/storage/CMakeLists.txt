idf_component_register(
    SRCS "storage.c"
    INCLUDE_DIRS "include"
    REQUIRES board driver fatfs sdmmc log
    PRIV_REQUIRES joltwallet__littlefs
)
