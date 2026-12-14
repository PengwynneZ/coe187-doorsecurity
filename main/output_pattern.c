#include "output_pattern.h"
#include "app_config.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <inttypes.h>

void output_pattern_run(gpio_num_t pin, unsigned half_period_ms, bool enabled) {
    alarm_state_t state = STATE_UNKNOWN;
    bool level = false;
    uint32_t value;
    gpio_set_level(pin, 0);
    for (;;) {
        bool pulsed = enabled && (state == STATE_TAMPER_WIRE_CUT || state == STATE_TAMPER_SHORT_CIRCUIT);
        TickType_t wait = pulsed ? pdMS_TO_TICKS(half_period_ms) : portMAX_DELAY;
        if (xTaskNotifyWait(0, UINT32_MAX, &value, wait) == pdTRUE) {
            state = (alarm_state_t)value;
            level = enabled && state_is_alarm(state);
            gpio_set_level(pin, level);
            ESP_LOGI("OUTPUT", "GPIO%d=%d state=%s t_us=%" PRId64, (int)pin, level, state_name(state), esp_timer_get_time());
        } else if (pulsed) {
            level = !level;
            gpio_set_level(pin, level);
        }
    }
}
