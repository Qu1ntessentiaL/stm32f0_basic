#include "button.h"
#include "config.h"
#include "rcc.h"

static bool time_reached(uint32_t now, uint32_t deadline) {
    return (int32_t)(now - deadline) >= 0;
}

static bool has_elapsed(uint32_t now, uint32_t since, uint32_t duration) {
    return (uint32_t)(now - since) >= duration;
}

void button_init(Button *b, GPIO_TypeDef *port, uint8_t pin) {
    gpio_bind(&b->gpio, port, pin);
    gpio_init(&b->gpio, GPIO_MODE_INPUT, GPIO_OUT_OD, GPIO_PULL_UP, GPIO_SPEED_LOW);
    b->raw_state = false;
    b->stable_state = false;
    b->last_change = 0;
    b->hold_deadline = 0;
}

ButtonEvent button_tick(Button *b) {
    uint32_t now = rcc_ms();
    bool raw = !gpio_read(&b->gpio);
    ButtonEvent e = BTN_NONE;

    if (raw != b->raw_state) {
        b->raw_state = raw;
        b->last_change = now;
    }

    if (b->raw_state != b->stable_state) {
        if (has_elapsed(now, b->last_change, BUTTONS_DEBOUNCE_MS)) {
            b->stable_state = b->raw_state;
            if (b->stable_state) {
                b->hold_deadline = now + BUTTONS_HOLD_MS;
                e = BTN_PRESSED;
            } else {
                b->hold_deadline = 0;
                e = BTN_RELEASED;
            }
        }
    } else if (b->stable_state && BUTTONS_HOLD_MS > 0 && b->hold_deadline != 0 &&
               time_reached(now, b->hold_deadline)) {
        b->hold_deadline = now + BUTTONS_HOLD_MS;
        e = BTN_HELD;
    }

    return e;
}

bool button_stable_pressed(const Button *b) {
    return b->stable_state;
}
