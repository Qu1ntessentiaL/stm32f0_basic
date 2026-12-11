#include "beep.h"
#include "config.h"
#include "rcc.h"

void beep_bind(Beep *b, Pwm *driver) {
    b->driver = driver;
    b->end_time = 0;
    b->active = false;
    b->freq = 0;
}

void beep_request(Beep *b, uint16_t freq, uint16_t duration_ms) {
    b->freq = freq;
    b->active = true;
    pwm_set_power(b->driver, BEEP_POWER_PERCENT);
    pwm_set_frequency(b->driver, freq);
    b->end_time = rcc_ms() + duration_ms;
}

void beep_poll(Beep *b, uint32_t now) {
    if (!b->active) return;
    if ((int32_t)(now - b->end_time) < 0) return;
    pwm_set_power(b->driver, 0);
    b->active = false;
}
