#include "alarm_logic.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    adc_bands_t b = {399,800,1300,1700,2200,2900};
    assert(bands_valid(&b));
    assert(classify_voltage(&b,0)==STATE_TAMPER_SHORT_CIRCUIT);
    assert(classify_voltage(&b,399)==STATE_TAMPER_SHORT_CIRCUIT);
    assert(classify_voltage(&b,1055)==STATE_NORMAL_CLOSED);
    assert(classify_voltage(&b,800)==STATE_NORMAL_CLOSED);
    assert(classify_voltage(&b,1300)==STATE_NORMAL_CLOSED);
    assert(classify_voltage(&b,1964)==STATE_INTRUDER_OPEN);
    assert(classify_voltage(&b,1700)==STATE_INTRUDER_OPEN);
    assert(classify_voltage(&b,2200)==STATE_INTRUDER_OPEN);
    assert(classify_voltage(&b,3100)==STATE_TAMPER_WIRE_CUT);
    assert(classify_voltage(&b,3300)==STATE_TAMPER_WIRE_CUT);
    assert(classify_voltage(&b,600)==STATE_TAMPER_WIRE_CUT);
    assert(classify_voltage(&b,1500)==STATE_TAMPER_WIRE_CUT);
    assert(classify_voltage(&b,2500)==STATE_TAMPER_WIRE_CUT);
    assert(classify_voltage(&b,-1)==STATE_TAMPER_WIRE_CUT);
    adc_bands_t reverse = {399,1700,2200,800,1300,2900};
    assert(bands_valid(&reverse));
    assert(classify_voltage(&reverse,1964)==STATE_NORMAL_CLOSED);
    adc_bands_t bad = {399,800,1800,1700,2200,2900};
    assert(!bands_valid(&bad));
    debounce_t d = {0};
    assert(!debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(!debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(!debounce_update(&d,STATE_INTRUDER_OPEN));
    assert(!debounce_update(&d,STATE_INTRUDER_OPEN));
    assert(!debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(!debounce_update(&d,STATE_INTRUDER_OPEN));
    assert(!debounce_update(&d,STATE_INTRUDER_OPEN));
    assert(debounce_update(&d,STATE_INTRUDER_OPEN));
    assert(!debounce_update(&d,STATE_INTRUDER_OPEN));
    assert(!debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(!debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(debounce_update(&d,STATE_NORMAL_CLOSED));
    assert(!state_is_alarm(STATE_NORMAL_CLOSED));
    assert(state_is_alarm(STATE_TAMPER_WIRE_CUT));
    puts("PASS: classification, guard bands, reversed contact, overlap rejection, debounce, recovery");
    return 0;
}
