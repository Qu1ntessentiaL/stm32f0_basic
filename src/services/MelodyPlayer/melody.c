#include "melody.h"
#include "config.h"
#include "rcc.h"

static void start_note(Melody *m, uint32_t now) {
    const Note *n = &m->notes[m->index];
    if (n->freq_hz == 0) {
        pwm_set_power(m->driver, 0);
    } else {
        pwm_set_frequency(m->driver, n->freq_hz);
        pwm_set_power(m->driver, BEEP_POWER_PERCENT);
    }
    m->note_end = now + n->duration_ms;
}

void melody_bind(Melody *m, Pwm *driver) {
    m->driver = driver;
    m->notes = 0;
    m->count = 0;
    m->index = 0;
    m->note_end = 0;
    m->active = false;
}

void melody_play(Melody *m, const Note *notes, uint16_t count) {
    m->notes = notes;
    m->count = count;
    m->index = 0;
    m->active = notes != 0 && count > 0;
    if (m->active) start_note(m, rcc_ms());
}

void melody_stop(Melody *m) {
    m->active = false;
    pwm_set_power(m->driver, 0);
}

bool melody_is_playing(const Melody *m) { return m->active; }

void melody_poll(Melody *m, uint32_t now) {
    if (!m->active) return;
    if ((int32_t)(now - m->note_end) < 0) return;
    if (++m->index >= m->count) {
        melody_stop(m);
        return;
    }
    start_note(m, now);
}
