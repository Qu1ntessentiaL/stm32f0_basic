#pragma once

#include "gpio.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BTN_NONE = 0,
    BTN_PRESSED,
    BTN_RELEASED,
    BTN_HELD
} ButtonEvent;

typedef struct {
    Gpio gpio;
    bool raw_state;
    bool stable_state;
    uint32_t last_change;
    uint32_t hold_deadline;
} Button;

void button_init(Button *b, GPIO_TypeDef *port, uint8_t pin);
ButtonEvent button_tick(Button *b, uint32_t now);
bool button_stable_pressed(const Button *b);
