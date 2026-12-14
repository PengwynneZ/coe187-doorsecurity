#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    STATE_UNKNOWN = 0, STATE_NORMAL_CLOSED, STATE_INTRUDER_OPEN,
    STATE_TAMPER_WIRE_CUT, STATE_TAMPER_SHORT_CIRCUIT
} alarm_state_t;

typedef struct {
    int short_max, closed_min, closed_max, open_min, open_max, cut_min;
} adc_bands_t;

typedef struct {
    alarm_state_t candidate, confirmed;
    unsigned count;
} debounce_t;

bool bands_valid(const adc_bands_t *b);
alarm_state_t classify_voltage(const adc_bands_t *b, int mv);
bool debounce_update(debounce_t *d, alarm_state_t next);
const char *state_name(alarm_state_t state);
const char *event_name(alarm_state_t state);
bool state_is_alarm(alarm_state_t state);
