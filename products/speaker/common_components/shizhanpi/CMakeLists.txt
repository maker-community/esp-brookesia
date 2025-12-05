idf_component_register(
    SRCS "shizhanpi.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "priv_include"
    REQUIRES driver esp_lcd fatfs spiffs esp_codec_dev esp_lvgl_port
)
