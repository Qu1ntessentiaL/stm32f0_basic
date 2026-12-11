#include "tim.h"

static void tim_clock(TIM_TypeDef *tim) {
    if (tim == TIM1) RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    else if (tim == TIM3) RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    else if (tim == TIM14) RCC->APB1ENR |= RCC_APB1ENR_TIM14EN;
    else if (tim == TIM16) RCC->APB2ENR |= RCC_APB2ENR_TIM16EN;
    else if (tim == TIM17) RCC->APB2ENR |= RCC_APB2ENR_TIM17EN;
}

static void tim_nvic(TIM_TypeDef *tim) {
    if (tim == TIM1) NVIC_EnableIRQ(TIM1_BRK_UP_TRG_COM_IRQn);
    else if (tim == TIM3) NVIC_EnableIRQ(TIM3_IRQn);
    else if (tim == TIM14) NVIC_EnableIRQ(TIM14_IRQn);
    else if (tim == TIM16) NVIC_EnableIRQ(TIM16_IRQn);
    else if (tim == TIM17) NVIC_EnableIRQ(TIM17_IRQn);
}

static void pwm_clock(TIM_TypeDef *tim) {
    if (tim == TIM1) RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    if (tim == TIM3) RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;
    if (tim == TIM14) RCC->APB1ENR |= RCC_APB1ENR_TIM14EN;
    if (tim == TIM16) RCC->APB2ENR |= RCC_APB2ENR_TIM16EN;
    if (tim == TIM17) RCC->APB2ENR |= RCC_APB2ENR_TIM17EN;
}

void tim_bind(Tim *t, TIM_TypeDef *tim) {
    t->tim = tim;
    t->callback = 0;
    t->irq_count = 0;
}

void tim_init(Tim *t, uint16_t prescaler, uint16_t auto_reload) {
    tim_clock(t->tim);
    t->tim->PSC = prescaler;
    t->tim->ARR = auto_reload;
    t->tim->CNT = 0;
    t->tim->DIER |= TIM_DIER_UIE;
    tim_nvic(t->tim);
}

void tim_set_callback(Tim *t, TimCallback cb) { t->callback = cb; }

void tim_handle_irq(Tim *t) {
    if (t->tim->SR & TIM_SR_UIF) {
        t->tim->SR &= ~TIM_SR_UIF;
        t->irq_count++;
        if (t->callback) t->callback();
    }
}

void tim_start(Tim *t) { t->tim->CR1 |= TIM_CR1_CEN; }

void tim_stop(Tim *t) { t->tim->CR1 &= ~TIM_CR1_CEN; }

uint16_t tim_take_irq_count(Tim *t) {
    uint32_t primask = __get_PRIMASK();
    uint16_t n;

    __disable_irq();
    n = t->irq_count;
    t->irq_count = 0;
    __set_PRIMASK(primask);
    return n;
}

void pwm_bind(Pwm *p, TIM_TypeDef *tim, uint8_t channel) {
    p->tim = tim;
    p->channel = channel;
}

void pwm_start(Pwm *p) { p->tim->CR1 |= TIM_CR1_CEN; }

void pwm_stop(Pwm *p) { p->tim->CR1 &= ~TIM_CR1_CEN; }

void pwm_set_inverted(Pwm *p, bool inverted) {
    if (p->channel == 1) {
        if (inverted) p->tim->CCER |= TIM_CCER_CC1P;
        else p->tim->CCER &= ~TIM_CCER_CC1P;
    }
}

void pwm_init(Pwm *p, uint16_t prescaler, uint16_t auto_reload) {
    pwm_clock(p->tim);
    p->tim->PSC = prescaler;
    p->tim->ARR = auto_reload;

    if (p->channel == 1) {
        p->tim->CCMR1 |= (6u << TIM_CCMR1_OC1M_Pos);
        p->tim->CCMR1 |= TIM_CCMR1_OC1PE;
        p->tim->CCER |= TIM_CCER_CC1E;
    }

    p->tim->CR1 |= TIM_CR1_ARPE;
    p->tim->EGR |= TIM_EGR_UG;
    pwm_set_inverted(p, true);
    pwm_start(p);
}

void pwm_set_power(Pwm *p, int value) {
    if (value < 0) value = 0;
    if (value > 1000) value = 1000;
    uint32_t ccr = (p->tim->ARR * (uint32_t)value) / 1000u;
    if (p->channel == 1) p->tim->CCR1 = ccr;
}

void pwm_set_frequency(Pwm *p, uint32_t frequency) {
    if (frequency == 0) {
        p->tim->CCR1 = 0;
        return;
    }

    uint32_t period = 48000000u / frequency;
    uint16_t psc = (uint16_t)(period / 65535u + 1u);
    uint16_t arr = (uint16_t)(period / psc);

    p->tim->PSC = (uint16_t)(psc - 1u);
    p->tim->ARR = (uint16_t)(arr - 1u);
    p->tim->CCR1 = arr / 2u;
}
