#pragma once

#include "tim.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t freq_hz;
    uint16_t duration_ms;
} Note;

typedef struct {
    Pwm *driver;
    const Note *notes;
    uint16_t count;
    uint16_t index;
    uint32_t note_end;
    bool active;
} Melody;

void melody_bind(Melody *m, Pwm *driver);
void melody_play(Melody *m, const Note *notes, uint16_t count);
void melody_stop(Melody *m);
bool melody_is_playing(const Melody *m);
void melody_poll(Melody *m, uint32_t now);
