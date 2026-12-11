#include "buttons.h"
#include "config.h"
#include "rcc.h"

static void handle_button(Button *b, EventType type, bool *seen, uint32_t *last_r, EventQueue *queue) {
    uint32_t now = rcc_ms();
    ButtonEvent e = button_tick(b);
    Event ev;

    if (e == BTN_PRESSED) {
        ev.type = type;
        ev.value = 0;
        ev.slot = 0;
        event_push(queue, ev);
    } else if (e == BTN_HELD) {
        ev.type = type;
        ev.value = 1;
        ev.slot = 0;
        event_push(queue, ev);
    } else if (e == BTN_RELEASED) {
        ev.type = type;
        ev.value = 2;
        ev.slot = 0;
        event_push(queue, ev);
        if (*seen && (uint32_t)(now - *last_r) <= BUTTONS_DOUBLE_CLICK_GAP_MS) {
            ev.value = 3;
            event_push(queue, ev);
            *seen = false;
        } else {
            *seen = true;
            *last_r = now;
        }
    }
}

static void check_combination(Buttons *b, EventQueue *queue) {
    bool both = button_stable_pressed(&b->btn[0]) && button_stable_pressed(&b->btn[1]);
    uint32_t now = rcc_ms();
    Event ev;

    ev.type = EVT_BUTTON_S1;
    ev.slot = 0;

    if (both) {
        if (!b->combo_armed) {
            b->combo_armed = true;
            b->combo_start = now;
            b->long_combo_sent = false;
        } else if (!b->long_combo_sent &&
                   (uint32_t)(now - b->combo_start) > BUTTONS_COMBO_LONG_THRESHOLD_MS) {
            ev.value = 10;
            event_push(queue, ev);
            b->long_combo_sent = true;
        }
    } else if (b->combo_armed) {
        if (!b->long_combo_sent &&
            (uint32_t)(now - b->combo_start) < BUTTONS_COMBO_LONG_THRESHOLD_MS) {
            ev.value = 9;
            event_push(queue, ev);
        }
        b->combo_armed = false;
        b->long_combo_sent = false;
    }
}

void buttons_init(Buttons *b,
                  GPIO_TypeDef *port_s1, uint8_t pin_s1,
                  GPIO_TypeDef *port_s2, uint8_t pin_s2,
                  GPIO_TypeDef *port_s3, uint8_t pin_s3,
                  GPIO_TypeDef *port_s4, uint8_t pin_s4) {
    uint8_t i;
    button_init(&b->btn[0], port_s1, pin_s1);
    button_init(&b->btn[1], port_s2, pin_s2);
    button_init(&b->btn[2], port_s3, pin_s3);
    button_init(&b->btn[3], port_s4, pin_s4);
    for (i = 0; i < 4; i++) {
        b->release_seen[i] = false;
        b->last_release[i] = 0;
    }
    b->combo_armed = false;
    b->long_combo_sent = false;
    b->combo_start = 0;
}

void buttons_poll(Buttons *b, EventQueue *queue) {
    static const EventType types[4] = {
            EVT_BUTTON_S1, EVT_BUTTON_S2, EVT_BUTTON_S3, EVT_BUTTON_S4
    };
    uint8_t i;
    for (i = 0; i < 4; i++) {
        handle_button(&b->btn[i], types[i], &b->release_seen[i], &b->last_release[i], queue);
    }
    check_combination(b, queue);
}
