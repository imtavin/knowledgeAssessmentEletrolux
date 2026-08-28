idf_component_register(
    SRCS "app_main.c" "power_ramp.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_ledc esp_timer freertos
)
