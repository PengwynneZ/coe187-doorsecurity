#include "alarm_logic.h"

bool bands_valid(const adc_bands_t *b) {
    return b->short_max >= 0 && b->cut_min <= 3300 &&
           b->closed_min > b->short_max && b->open_min > b->short_max &&
           b->closed_min <= b->closed_max && b->open_min <= b->open_max &&
           b->closed_max < b->cut_min && b->open_max < b->cut_min &&
           (b->closed_max < b->open_min || b->open_max < b->closed_min);
}

alarm_state_t classify_voltage(const adc_bands_t *b, int mv) {
    if (mv < 0) return STATE_TAMPER_WIRE_CUT; // ADC failure is fail-safe tamper
    if (mv <= b->short_max) return STATE_TAMPER_SHORT_CIRCUIT;
    if (mv >= b->closed_min && mv <= b->closed_max) return STATE_NORMAL_CLOSED;
    if (mv >= b->open_min && mv <= b->open_max) return STATE_INTRUDER_OPEN;
    // High/open-cable and guard bands both use the documented tamper response.
    return STATE_TAMPER_WIRE_CUT;
}

bool debounce_update(debounce_t *d, alarm_state_t next) {
    if (d->candidate != next) { d->candidate = next; d->count = 1; }
    else if (d->count < 3) { ++d->count; }
    if (d->count >= 3 && next != d->confirmed) {
        d->confirmed = next;
        return true;
    }
    return false;
}

const char *state_name(alarm_state_t s) {
    switch(s) {
        case STATE_NORMAL_CLOSED: return "STATE_NORMAL_CLOSED";
        case STATE_INTRUDER_OPEN: return "STATE_INTRUDER_OPEN";
        case STATE_TAMPER_WIRE_CUT: return "STATE_TAMPER_WIRE_CUT";
        case STATE_TAMPER_SHORT_CIRCUIT: return "STATE_TAMPER_SHORT_CIRCUIT";
        default: return "STATE_UNKNOWN";
    }
}
const char *event_name(alarm_state_t s) {
    switch(s) {
        case STATE_INTRUDER_OPEN: return "INTRUDER_DOOR_OPEN";
        case STATE_TAMPER_WIRE_CUT: return "TAMPER_WIRE_CUT";
        case STATE_TAMPER_SHORT_CIRCUIT: return "TAMPER_SHORT_CIRCUIT";
        case STATE_NORMAL_CLOSED: return "NORMAL_CLOSED";
        default: return "UNKNOWN";
    }
}
bool state_is_alarm(alarm_state_t s) {
    return s == STATE_INTRUDER_OPEN || s == STATE_TAMPER_WIRE_CUT || s == STATE_TAMPER_SHORT_CIRCUIT;
}
