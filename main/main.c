#include "app_config.h"
#include "nvs_storage.h"
#include "sensor_adc.h"
#include "led_indicator.h"
#include "buzzer_alarm.h"
#include "wifi_notify.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_err.h"
#include <stdlib.h>

QueueHandle_t g_alerts, g_status;
TaskHandle_t g_led_task, g_buzzer_task;
uint32_t g_boot_id;

static void create_task(TaskFunction_t fn, const char *name, uint32_t stack,
                        UBaseType_t priority, TaskHandle_t *handle, BaseType_t core) {
    if (xTaskCreatePinnedToCore(fn,name,stack,NULL,priority,handle,core) != pdPASS) {
        gpio_set_level(LED_GPIO,0);
        gpio_set_level(BUZZER_GPIO,0);
        ESP_LOGE("MAIN","Failed to create %s; restarting",name);
        abort();
    }
}

void app_main(void) {
    // GPIO16 is a control signal to a low-side driver, not a buzzer power source.
    gpio_config_t outputs = {.pin_bit_mask=(1ULL<<LED_GPIO)|(1ULL<<BUZZER_GPIO),
        .mode=GPIO_MODE_OUTPUT,.pull_up_en=GPIO_PULLUP_DISABLE,
        .pull_down_en=GPIO_PULLDOWN_DISABLE,.intr_type=GPIO_INTR_DISABLE};
    ESP_ERROR_CHECK(gpio_config(&outputs));
    ESP_ERROR_CHECK(gpio_set_level(LED_GPIO,0));
    ESP_ERROR_CHECK(gpio_set_level(BUZZER_GPIO,0));
    settings_init();
    g_boot_id = esp_random();
    ESP_LOGI("MAIN","Door/Window Security Alarm | ESP-IDF + FreeRTOS | ADC4 LED17 BUZZER16");
    ESP_LOGI("MAIN","Armed=%d buzzer=%d network=%d",g_settings.armed,g_settings.buzzer_enabled,g_settings.network_enabled);
#ifdef CONFIG_ALARM_SELF_TEST
    gpio_set_level(LED_GPIO,1);
    if (g_settings.buzzer_enabled) gpio_set_level(BUZZER_GPIO,1);
    vTaskDelay(pdMS_TO_TICKS(300));
    gpio_set_level(LED_GPIO,0);
    gpio_set_level(BUZZER_GPIO,0);
#endif
    g_alerts = xQueueCreate(ALERT_QUEUE_LENGTH,sizeof(alert_t));
    g_status = xQueueCreate(1,sizeof(alarm_state_t));
    if (!g_alerts || !g_status) abort();
    create_task(led_indicator_task,"led",3072,OUTPUT_PRIORITY,&g_led_task,LOCAL_CORE);
    create_task(buzzer_alarm_task,"buzzer",3072,OUTPUT_PRIORITY,&g_buzzer_task,LOCAL_CORE);
    create_task(storage_task,"storage",4096,STORAGE_PRIORITY,NULL,NETWORK_CORE);
    create_task(sensor_adc_task,"sensor",4096,SENSOR_PRIORITY,NULL,LOCAL_CORE);
    create_task(wifi_notify_task,"notify",12288,NETWORK_PRIORITY,NULL,NETWORK_CORE);
}
