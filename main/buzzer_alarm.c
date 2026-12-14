#include "buzzer_alarm.h"
#include "app_config.h"
#include "output_pattern.h"
void buzzer_alarm_task(void *arg) {
    (void)arg;
    output_pattern_run(BUZZER_GPIO, BUZZER_TAMPER_HALF_MS, g_settings.buzzer_enabled);
}
