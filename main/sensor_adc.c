#include "sensor_adc.h"
#include "app_config.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include <inttypes.h>

static const char *TAG = "SENSOR";

void sensor_adc_task(void *arg) {
    (void)arg;
    adc_oneshot_unit_handle_t adc = NULL;
    adc_cali_handle_t cal = NULL;
    adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1, .ulp_mode = ADC_ULP_MODE_DISABLE};
    adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    adc_cali_curve_fitting_config_t calibration = {.unit_id = ADC_UNIT_1, .chan = ADC_CHANNEL_3,
        .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
    bool adc_ok = adc_oneshot_new_unit(&unit, &adc) == ESP_OK;
    if (adc_ok) adc_ok = adc_oneshot_config_channel(adc, ADC_CHANNEL_3, &channel) == ESP_OK;
    bool cal_ok = adc_ok && adc_cali_create_scheme_curve_fitting(&calibration, &cal) == ESP_OK;
    if (!adc_ok || !cal_ok) ESP_LOGE(TAG,"ADC init/calibration failed; raw-only logs when disarmed; tamper when armed");
    ESP_LOGI(TAG,"Core %d; GPIO4/ADC1_CH3; %s",(int)xPortGetCoreID(),g_settings.armed ? "ARMED" : "CALIBRATION MODE");
    debounce_t debounce = {0};
    TickType_t wake = xTaskGetTickCount();
    uint32_t sequence = 0, dropped = 0;
    unsigned poll_count = 0;
    for (;;) {
        int raw = -1, mv = -1;
        if (adc_ok && adc_oneshot_read(adc, ADC_CHANNEL_3, &raw) == ESP_OK) {
            if (cal_ok && adc_cali_raw_to_voltage(cal, raw, &mv) != ESP_OK) mv = -1;
        } else raw = -1;
        int64_t sampled_us = esp_timer_get_time();
        ++poll_count;
        if (g_settings.armed) {
            alarm_state_t next = classify_voltage(&g_settings.bands, mv);
            if (debounce_update(&debounce, next)) {
                alert_t event = {.boot_id=g_boot_id,.sequence=++sequence,.state=next,.mv=mv,.raw=raw,.uptime_ms=sampled_us/1000};
                // Each output receives the latest state independently. No network wait.
                xTaskNotify(g_led_task, (uint32_t)next, eSetValueWithOverwrite);
                xTaskNotify(g_buzzer_task, (uint32_t)next, eSetValueWithOverwrite);
                xQueueOverwrite(g_status,&next);
                if (state_is_alarm(next) && g_settings.network_enabled) {
                    if (xQueueSend(g_alerts,&event,0) != pdTRUE) {
                        ++dropped;
                        ESP_LOGW(TAG,"Alert queue full: newest event dropped; total=%" PRIu32,dropped);
                    }
                }
                ESP_LOGI(TAG,"%s raw=%d mv=%d t_us=%" PRId64 " queued=%u dropped=%" PRIu32,
                         state_name(next),raw,mv,sampled_us,(unsigned)uxQueueMessagesWaiting(g_alerts),dropped);
                if (next == STATE_TAMPER_WIRE_CUT && mv < g_settings.bands.cut_min)
                    ESP_LOGW(TAG,"Cut/tamper category includes ADC failure and guard-band readings");
            }
#ifdef CONFIG_ALARM_DIAGNOSTICS
            if (poll_count % 50 == 0) ESP_LOGI(TAG,"raw=%d mv=%d state=%s heap=%" PRIu32 " core=%d",raw,mv,state_name(debounce.confirmed),esp_get_free_heap_size(),(int)xPortGetCoreID());
#endif
        } else if (poll_count % 25 == 0) {
            ESP_LOGI(TAG,"CAL raw=%d mv=%d (no alarm)",raw,mv);
        }
        vTaskDelayUntil(&wake,pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
