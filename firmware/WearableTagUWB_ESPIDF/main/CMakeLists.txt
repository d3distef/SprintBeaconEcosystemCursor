set(srcs "app_main.c"
    "wifi_manager.c"
    "web_server.c"
    "ota_module.c"
    "touch_cst816t.c"
    "imu_qmi8658.c"
    "uwb_uart.c"
    "ui_state.c"
    "prefs.c"
    )

idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS "."
    REQUIRES st7789
    PRIV_REQUIRES 
        driver
        nvs_flash
        esp_http_server
        mbedtls
        esp_wifi
        esp_netif
        app_update
        spiffs
)
