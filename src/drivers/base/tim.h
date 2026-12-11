#pragma once

#include "stm32f0xx.h"
#include <stdbool.h>
#include <stdint.h>

typedef void (*TimCallback)(void);

typedef struct {
    TIM_TypeDef *tim;
    TimCallback callback;
    volatile uint16_t irq_count;
} Tim;

typedef struct {
    TIM_TypeDef *tim;
    uint8_t channel;
} Pwm;

void tim_bind(Tim *t, TIM_TypeDef *tim);
void tim_init(Tim *t, uint16_t prescaler, uint16_t auto_reload);
void tim_set_callback(Tim *t, TimCallback cb);
void tim_handle_irq(Tim *t);
void tim_start(Tim *t);
void tim_stop(Tim *t);
uint16_t tim_take_irq_count(Tim *t);

void pwm_bind(Pwm *p, TIM_TypeDef *tim, uint8_t channel);
void pwm_init(Pwm *p, uint16_t prescaler, uint16_t auto_reload);
void pwm_set_power(Pwm *p, int value);
void pwm_set_inverted(Pwm *p, bool inverted);
void pwm_set_frequency(Pwm *p, uint32_t frequency);
void pwm_start(Pwm *p);
void pwm_stop(Pwm *p);
