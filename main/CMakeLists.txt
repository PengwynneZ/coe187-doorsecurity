idf_component_register(SRCS "main.c" "alarm_logic.c" "sensor_adc.c" "led_indicator.c" "buzzer_alarm.c" "output_pattern.c" "wifi_notify.c" "nvs_storage.c"
    INCLUDE_DIRS "."
    REQUIRES esp_adc esp_driver_gpio esp_timer esp_event esp_netif esp_wifi esp_http_client nvs_flash mbedtls esp_hw_support esp_system freertos espressif__cjson)
