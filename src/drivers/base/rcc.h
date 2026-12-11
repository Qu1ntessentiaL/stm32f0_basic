#pragma once

#include "stm32f0xx.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SYSCLK_HSE_PLL48 = 0,
    SYSCLK_HSI_PLL48,
    SYSCLK_HSI8
} Sysclk;

extern volatile uint32_t g_ms_ticks;
extern Sysclk g_sysclk;

uint32_t rcc_ms(void);
Sysclk rcc_clock_source(void);
void rcc_init_48mhz(void);
void rcc_freeze_debug(void);
void rcc_iwdg_init(void);
void rcc_iwdg_reload(void);
