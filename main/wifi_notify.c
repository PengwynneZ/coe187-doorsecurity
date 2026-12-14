#include "wifi_notify.h"
#include "app_config.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/event_groups.h"
#include "cJSON.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <inttypes.h>

static const char *TAG = "NETWORK";
static EventGroupHandle_t wifi_bits;
#define HAVE_IP BIT0
#define NEED_CONNECT BIT1

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg; (void)data;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        xEventGroupSetBits(wifi_bits,NEED_CONNECT);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(wifi_bits,HAVE_IP);
        xEventGroupSetBits(wifi_bits,NEED_CONNECT);
        ESP_LOGW(TAG,"Wi-Fi disconnected; local alarms remain active");
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupClearBits(wifi_bits,NEED_CONNECT);
        xEventGroupSetBits(wifi_bits,HAVE_IP);
        ESP_LOGI(TAG,"Wi-Fi IP acquired");
    }
}

#define CHECK_NETWORK(expr) do { esp_err_t err_ = (expr); if (err_ != ESP_OK) { \
    ESP_LOGE(TAG,"Network init failed: %s (%s)",#expr,esp_err_to_name(err_)); return false; } } while(0)

static bool start_wifi(void) {
    wifi_bits = xEventGroupCreate();
    if (!wifi_bits) return false;
    CHECK_NETWORK(esp_netif_init());
    CHECK_NETWORK(esp_event_loop_create_default());
    if (!esp_netif_create_default_wifi_sta()) return false;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    CHECK_NETWORK(esp_wifi_init(&init));
    CHECK_NETWORK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL));
    CHECK_NETWORK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL));
    CHECK_NETWORK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    wifi_config_t config = {0};
    size_t ssid_len = strlen(g_settings.ssid), pwd_len = strlen(g_settings.password);
    if (!ssid_len || ssid_len > sizeof(config.sta.ssid) || pwd_len > sizeof(config.sta.password)) {
        ESP_LOGE(TAG,"Invalid Wi-Fi settings"); return false;
    }
    memcpy(config.sta.ssid,g_settings.ssid,ssid_len);
    memcpy(config.sta.password,g_settings.password,pwd_len);
    CHECK_NETWORK(esp_wifi_set_mode(WIFI_MODE_STA));
    CHECK_NETWORK(esp_wifi_set_config(WIFI_IF_STA,&config));
    CHECK_NETWORK(esp_wifi_start());
    return true;
}

typedef struct { char text[2048]; size_t size; bool overflow; } response_t;
static esp_err_t response_handler(esp_http_client_event_t *evt) {
    if (evt->event_id == HTTP_EVENT_ON_DATA && evt->user_data && evt->data_len > 0) {
        response_t *r = evt->user_data;
        size_t n = (size_t)evt->data_len;
        if (n >= sizeof(r->text) - r->size) { r->overflow = true; return ESP_OK; }
        memcpy(r->text + r->size,evt->data,n);
        r->size += n;
        r->text[r->size] = '\0';
    }
    return ESP_OK;
}

static bool deliver(const alert_t *alert, const char *url, bool tls) {
    char event_id[32];
    snprintf(event_id,sizeof(event_id),"%08" PRIx32 "-%" PRIu32,alert->boot_id,alert->sequence);
    cJSON *json = cJSON_CreateObject();
    if (!json) return false;
    if (g_settings.telegram) {
        char message[240];
        snprintf(message,sizeof(message),"ESP32-S3 SECURITY ALARM\n%s\nADC: %d mV (raw %d)\nUptime: %" PRId64 " ms\nEvent: %s",
                 event_name(alert->state),alert->mv,alert->raw,alert->uptime_ms,event_id);
        cJSON_AddStringToObject(json,"chat_id",g_settings.chat_id);
        cJSON_AddStringToObject(json,"text",message);
    } else {
        cJSON_AddStringToObject(json,"device","ESP32-S3 Security Alarm");
        cJSON_AddStringToObject(json,"event_id",event_id);
        cJSON_AddStringToObject(json,"event_type",event_name(alert->state));
        cJSON_AddNumberToObject(json,"measured_mv",alert->mv);
        cJSON_AddNumberToObject(json,"adc_raw",alert->raw);
        cJSON_AddNumberToObject(json,"uptime_ms",(double)alert->uptime_ms);
    }
    char *payload = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (!payload) return false;
    response_t response = {0};
    esp_http_client_config_t config = {
        .url = url, .timeout_ms = 5000, .method = HTTP_METHOD_POST,
        .disable_auto_redirect = true, .event_handler = response_handler,
        .user_data = &response, .crt_bundle_attach = tls ? esp_crt_bundle_attach : NULL
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) { cJSON_free(payload); return false; }
    esp_err_t err = esp_http_client_set_header(client,"Content-Type","application/json");
    if (err == ESP_OK) err = esp_http_client_set_post_field(client,payload,(int)strlen(payload));
    if (err == ESP_OK) err = esp_http_client_perform(client);
    int status = (err == ESP_OK) ? esp_http_client_get_status_code(client) : 0;
    bool accepted = err == ESP_OK && status == 200;
    if (accepted && g_settings.telegram) {
        cJSON *result = response.overflow ? NULL : cJSON_Parse(response.text);
        accepted = result && cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(result,"ok"));
        cJSON_Delete(result);
    }
    esp_http_client_cleanup(client);
    cJSON_free(payload);
    if (accepted) ESP_LOGI(TAG,"ACK HTTP 200 event=%s core=%d",event_id,(int)xPortGetCoreID());
    else ESP_LOGW(TAG,"Delivery failed event=%s HTTP=%d err=%s; retained for retry",event_id,status,esp_err_to_name(err));
    return accepted;
}

void wifi_notify_task(void *arg) {
    (void)arg;
    char url[384];
    if (!g_settings.network_enabled) {
        ESP_LOGI(TAG,"Notifications disabled"); vTaskDelete(NULL); return;
    }
    if (g_settings.telegram) {
        if (!g_settings.token[0] || !g_settings.chat_id[0]) {
            ESP_LOGE(TAG,"Telegram settings missing; notification task stopped"); vTaskDelete(NULL); return;
        }
        snprintf(url,sizeof(url),"https://api.telegram.org/bot%s/sendMessage",g_settings.token);
    } else snprintf(url,sizeof(url),"%s",g_settings.webhook);
    bool tls = strncmp(url,"https://",8) == 0;
    if (!tls && strncmp(url,"http://",7) != 0) {
        ESP_LOGE(TAG,"Webhook must use http:// or https://"); vTaskDelete(NULL); return;
    }
    if (!start_wifi()) { ESP_LOGE(TAG,"Wi-Fi unavailable; local alarms still operate"); vTaskDelete(NULL); return; }
    bool sntp_started = false;
    int64_t next_connect = 0, next_send = 0, next_sntp = 0;
    ESP_LOGI(TAG,"Notification task core=%d; FIFO length=%d",(int)xPortGetCoreID(),ALERT_QUEUE_LENGTH);
    for (;;) {
        int64_t now = esp_timer_get_time()/1000;
        EventBits_t bits = xEventGroupGetBits(wifi_bits);
        if ((bits & NEED_CONNECT) && now >= next_connect) {
            xEventGroupClearBits(wifi_bits,NEED_CONNECT);
            esp_err_t e = esp_wifi_connect();
            if (e != ESP_OK) xEventGroupSetBits(wifi_bits,NEED_CONNECT);
            next_connect = now + RETRY_MS;
        }
        if ((bits & HAVE_IP) && tls && !sntp_started && now >= next_sntp) {
            esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
            esp_err_t e = esp_netif_sntp_init(&config);
            sntp_started = e == ESP_OK;
            if (!sntp_started) ESP_LOGW(TAG,"SNTP initialization failed: %s",esp_err_to_name(e));
            next_sntp = now + RETRY_MS;
        }
        alert_t event;
        if ((bits & HAVE_IP) && now >= next_send && xQueuePeek(g_alerts,&event,0) == pdTRUE) {
            if (tls && time(NULL) < (time_t)1704067200) { // TLS requires a plausible UTC clock
                ESP_LOGW(TAG,"Waiting for SNTP time before HTTPS");
                next_send = now + RETRY_MS;
            } else if (deliver(&event,url,tls)) {
                // Single consumer: remove the same FIFO head only after acknowledgement.
                xQueueReceive(g_alerts,&event,0);
                next_send = esp_timer_get_time()/1000;
            } else next_send = esp_timer_get_time()/1000 + RETRY_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
