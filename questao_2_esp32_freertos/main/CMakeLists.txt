idf_component_register(
    SRCS "app_main.c" "button_fsm.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_gpio esp_timer freertos
)
