#include "rcc.h"
#include "config.h"

volatile uint32_t g_ms_ticks;
Sysclk g_sysclk = SYSCLK_HSI8;

uint32_t rcc_ms(void) { return g_ms_ticks; }

Sysclk rcc_clock_source(void) { return g_sysclk; }

#define RCC_OSC_SPINS 200000u

static bool wait_mask(volatile uint32_t *reg, uint32_t mask, uint32_t spins) {
    while (spins--) {
        if ((*reg & mask) == mask) return true;
    }
    return false;
}

static bool wait_eq(volatile uint32_t *reg, uint32_t mask, uint32_t value, uint32_t spins) {
    while (spins--) {
        if ((*reg & mask) == value) return true;
    }
    return false;
}

static void disable_pll(void) {
    RCC->CR &= ~RCC_CR_PLLON;
    wait_eq(&RCC->CR, RCC_CR_PLLRDY, 0, RCC_OSC_SPINS);
}

static bool switch_to_pll(void) {
    FLASH->ACR |= FLASH_ACR_LATENCY | FLASH_ACR_PRFTBE;
    RCC->CR |= RCC_CR_PLLON;
    if (!wait_mask(&RCC->CR, RCC_CR_PLLRDY, RCC_OSC_SPINS)) {
        disable_pll();
        return false;
    }
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    return wait_eq(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL, RCC_OSC_SPINS);
}

void rcc_init_48mhz(void) {
    g_sysclk = SYSCLK_HSI8;

    RCC->CR &= ~RCC_CR_HSEBYP;
    RCC->CR |= RCC_CR_HSEON;
    const bool hse_ok = wait_mask(&RCC->CR, RCC_CR_HSERDY, RCC_OSC_SPINS);

    if (hse_ok) {
        RCC->CFGR2 = (RCC->CFGR2 & ~RCC_CFGR2_PREDIV) | RCC_CFGR2_PREDIV_DIV1;
        RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL)) |
                    RCC_CFGR_PLLSRC_HSE_PREDIV | RCC_CFGR_PLLMUL6;
        if (switch_to_pll()) {
            RCC->CR &= ~RCC_CR_HSION;
            g_sysclk = SYSCLK_HSE_PLL48;
            SystemCoreClockUpdate();
            return;
        }
    }

    disable_pll();
    RCC->CR &= ~RCC_CR_HSEON;
    RCC->CR |= RCC_CR_HSION;
    wait_mask(&RCC->CR, RCC_CR_HSIRDY, RCC_OSC_SPINS);

    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_PLLSRC | RCC_CFGR_PLLMUL)) |
                RCC_CFGR_PLLSRC_HSI_DIV2 | RCC_CFGR_PLLMUL12;
    if (switch_to_pll()) {
        g_sysclk = SYSCLK_HSI_PLL48;
    }

    SystemCoreClockUpdate();
}

void rcc_freeze_debug(void) {
    RCC->APB2ENR |= RCC_APB2ENR_DBGMCUEN;
    DBGMCU->CR |= DBGMCU_CR_DBG_STOP | DBGMCU_CR_DBG_STANDBY;
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP | DBGMCU_APB1_FZ_DBG_WWDG_STOP |
                      DBGMCU_APB1_FZ_DBG_TIM3_STOP | DBGMCU_APB1_FZ_DBG_TIM14_STOP;
    DBGMCU->APB2FZ |= DBGMCU_APB2_FZ_DBG_TIM1_STOP | DBGMCU_APB2_FZ_DBG_TIM16_STOP |
                      DBGMCU_APB2_FZ_DBG_TIM17_STOP;
}

void rcc_iwdg_init(void) {
    RCC->CSR |= RCC_CSR_LSION;
    while ((RCC->CSR & RCC_CSR_LSIRDY) == 0) {
    }

    IWDG->KR = 0x5555;
    IWDG->PR = IWDG_PRESCALER;
    IWDG->RLR = IWDG_RELOAD_VALUE;
    IWDG->KR = 0xAAAA;
    IWDG->KR = 0xCCCC;
}

void rcc_iwdg_reload(void) {
    IWDG->KR = 0xAAAA;
}
