idf_component_register(
    SRCS "app_main.c" "uart_protocol.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES esp_driver_uart esp_timer freertos
)
