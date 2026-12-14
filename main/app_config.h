#pragma once
#include "sdkconfig.h"
#include "alarm_logic.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <stdint.h>

#define SENSOR_GPIO 4
#define LED_GPIO 17
#define BUZZER_GPIO 16
#define SENSOR_PERIOD_MS 20
#define LED_TAMPER_HALF_MS 100
#define BUZZER_TAMPER_HALF_MS 150
#define ALERT_QUEUE_LENGTH 16
#define RETRY_MS 3000
#define SENSOR_PRIORITY 5
#define OUTPUT_PRIORITY 4
#define NETWORK_PRIORITY 2
#define STORAGE_PRIORITY 2
#define LOCAL_CORE 0
#define NETWORK_CORE 1

typedef struct {
    uint32_t boot_id, sequence;
    alarm_state_t state;
    int mv, raw;
    int64_t uptime_ms;
} alert_t;

typedef struct {
    uint32_t version;
    adc_bands_t bands;
    bool armed, buzzer_enabled, network_enabled, telegram;
    char ssid[33], password[65], webhook[256], token[128], chat_id[64];
} alarm_settings_t;

extern alarm_settings_t g_settings;
extern QueueHandle_t g_alerts, g_status;
extern TaskHandle_t g_led_task, g_buzzer_task;
extern uint32_t g_boot_id;
