#include "led_indicator.h"
#include "app_config.h"
#include "output_pattern.h"
void led_indicator_task(void *arg) {
    (void)arg;
    output_pattern_run(LED_GPIO, LED_TAMPER_HALF_MS, true);
}
