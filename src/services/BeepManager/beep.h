#pragma once

#include "tim.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    Pwm *driver;
    uint32_t end_time;
    bool active;
    uint16_t freq;
} Beep;

void beep_bind(Beep *b, Pwm *driver);
void beep_request(Beep *b, uint16_t freq, uint16_t duration_ms);
void beep_poll(Beep *b, uint32_t now);
