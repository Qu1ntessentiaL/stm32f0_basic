#pragma once

#include "button.h"
#include "event.h"
#include "stm32f0xx.h"

typedef struct {
    Button btn[4];
    bool release_seen[4];
    uint32_t last_release[4];
    bool combo_armed;
    bool long_combo_sent;
    uint32_t combo_start;
} Buttons;

void buttons_init(Buttons *b,
                  GPIO_TypeDef *port_s1, uint8_t pin_s1,
                  GPIO_TypeDef *port_s2, uint8_t pin_s2,
                  GPIO_TypeDef *port_s3, uint8_t pin_s3,
                  GPIO_TypeDef *port_s4, uint8_t pin_s4);
void buttons_poll(Buttons *b, EventQueue *queue);
