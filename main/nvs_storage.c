#include "nvs_storage.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include <string.h>
#include <stdio.h>
#include <inttypes.h>

static const char *TAG = "NVS";
alarm_settings_t g_settings;
static nvs_handle_t handle;
static bool storage_ok;
static uint32_t previous = STATE_UNKNOWN;

void settings_init(void) {
    // menuconfig is authoritative: mirror changed settings into NVS at boot.
    // Do not erase unrelated NVS data automatically if initialization fails.
    memset(&g_settings, 0, sizeof(g_settings));
    g_settings.version = 1;
    g_settings.bands = (adc_bands_t){CONFIG_ALARM_SHORT_MAX, CONFIG_ALARM_CLOSED_MIN,
        CONFIG_ALARM_CLOSED_MAX, CONFIG_ALARM_OPEN_MIN, CONFIG_ALARM_OPEN_MAX, CONFIG_ALARM_CUT_MIN};
#ifdef CONFIG_ALARM_ARMED
    g_settings.armed = true;
#endif
#ifdef CONFIG_ALARM_BUZZER_ENABLE
    g_settings.buzzer_enabled = true;
#endif
#ifdef CONFIG_ALARM_NETWORK_ENABLE
    g_settings.network_enabled = true;
#endif
#ifdef CONFIG_ALARM_NOTIFY_TELEGRAM
    g_settings.telegram = true;
#endif
    snprintf(g_settings.ssid, sizeof(g_settings.ssid), "%s", CONFIG_ALARM_WIFI_SSID);
    snprintf(g_settings.password, sizeof(g_settings.password), "%s", CONFIG_ALARM_WIFI_PASSWORD);
    snprintf(g_settings.webhook, sizeof(g_settings.webhook), "%s", CONFIG_ALARM_WEBHOOK_URL);
    snprintf(g_settings.token, sizeof(g_settings.token), "%s", CONFIG_ALARM_TELEGRAM_TOKEN);
    snprintf(g_settings.chat_id, sizeof(g_settings.chat_id), "%s", CONFIG_ALARM_TELEGRAM_CHAT_ID);
    if (!bands_valid(&g_settings.bands)) {
        ESP_LOGE(TAG, "Invalid/overlapping voltage bands: calibration mode enforced");
        g_settings.armed = false;
    }
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed (%s); local monitoring can continue; Wi-Fi disabled", esp_err_to_name(err));
        g_settings.network_enabled = false;
        return;
    }
    err = nvs_open("alarm", NVS_READWRITE, &handle);
    if (err != ESP_OK) { ESP_LOGE(TAG,"nvs_open: %s",esp_err_to_name(err)); return; }
    storage_ok = true;
    alarm_settings_t old = {0};
    size_t len = sizeof(old);
    err = nvs_get_blob(handle, "settings", &old, &len);
    if (err != ESP_OK || len != sizeof(old) || memcmp(&old, &g_settings, sizeof(old)) != 0) {
        err = nvs_set_blob(handle, "settings", &g_settings, sizeof(g_settings));
        if (err == ESP_OK) err = nvs_commit(handle);
        if (err != ESP_OK) ESP_LOGE(TAG,"Settings save failed: %s",esp_err_to_name(err));
        else ESP_LOGI(TAG,"Changed settings saved");
    } else {
        g_settings = old;
        ESP_LOGI(TAG,"Saved settings match current configuration");
    }
    if (nvs_get_u32(handle,"last_state",&previous) == ESP_OK)
        ESP_LOGI(TAG,"Last recorded state before restart: %s (not used to arm)",state_name((alarm_state_t)previous));
}

void storage_task(void *arg) {
    (void)arg;
    alarm_state_t state;
    for (;;) {
        if (xQueueReceive(g_status, &state, portMAX_DELAY) != pdTRUE) continue;
        // Coalesce rapid changes; only the latest state is required for history.
        vTaskDelay(pdMS_TO_TICKS(1000));
        alarm_state_t latest;
        while (xQueueReceive(g_status,&latest,0) == pdTRUE) state = latest;
        if (!storage_ok || (uint32_t)state == previous) continue;
        esp_err_t err = nvs_set_u32(handle,"last_state",(uint32_t)state);
        if (err == ESP_OK) err = nvs_commit(handle);
        if (err == ESP_OK) previous = (uint32_t)state;
        else ESP_LOGE(TAG,"Last-state save failed: %s",esp_err_to_name(err));
    }
}
