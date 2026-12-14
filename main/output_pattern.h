#pragma once
#include "driver/gpio.h"
#include <stdbool.h>
void output_pattern_run(gpio_num_t pin, unsigned half_period_ms, bool enabled);
