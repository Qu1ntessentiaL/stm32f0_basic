#include "usart.h"
#include "gpio.h"
#include "rcc.h"
#include "config.h"
#include "stm32f0xx.h"

static void irq_lock(uint32_t *primask) {
    *primask = __get_PRIMASK();
    __disable_irq();
}

static void irq_unlock(uint32_t primask) {
    if (primask == 0) __enable_irq();
}

static bool tx_push(Usart *u, uint8_t byte) {
    uint32_t primask;
    bool ok = false;
    irq_lock(&primask);
    if (u->tx_count < USART_TX_CAP) {
        u->tx[u->tx_head] = byte;
        u->tx_head = (uint16_t)((u->tx_head + 1u) % USART_TX_CAP);
        u->tx_count++;
        USART1->CR1 |= USART_CR1_TXEIE;
        ok = true;
    }
    irq_unlock(primask);
    return ok;
}

static bool tx_pop(Usart *u, uint8_t *byte) {
    if (u->tx_count == 0) return false;
    *byte = u->tx[u->tx_tail];
    u->tx_tail = (uint16_t)((u->tx_tail + 1u) % USART_TX_CAP);
    u->tx_count--;
    return true;
}

static bool rx_push(Usart *u, uint8_t byte) {
    if (u->rx_count >= USART_RX_CAP) return false;
    u->rx[u->rx_head] = byte;
    u->rx_head = (uint16_t)((u->rx_head + 1u) % USART_RX_CAP);
    u->rx_count++;
    return true;
}

static int rx_pop(Usart *u) {
    uint32_t primask;
    int value = -1;
    irq_lock(&primask);
    if (u->rx_count != 0) {
        value = u->rx[u->rx_tail];
        u->rx_tail = (uint16_t)((u->rx_tail + 1u) % USART_RX_CAP);
        u->rx_count--;
    }
    irq_unlock(primask);
    return value;
}

void usart_init(Usart *u, uint32_t apb_clk_hz) {
    Gpio rx;
    Gpio tx;
    (void)u;

    gpio_bind(&rx, GPIOA, GPIO_PIN_USART_RX);
    gpio_bind(&tx, GPIOA, GPIO_PIN_USART_TX);
    gpio_init(&rx, GPIO_MODE_ALT, GPIO_OUT_PP, GPIO_PULL_UP, GPIO_SPEED_LOW);
    gpio_set_af(&rx, 1);
    gpio_init(&tx, GPIO_MODE_ALT, GPIO_OUT_OD, GPIO_PULL_NONE, GPIO_SPEED_LOW);
    gpio_set_af(&tx, 1);

    if (!(RCC->APB2ENR & RCC_APB2ENR_USART1EN)) {
        RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
        __DSB();
    }

    RCC->CFGR3 &= ~RCC_CFGR3_USART1SW;
    RCC->CFGR3 |= RCC_CFGR3_USART1SW_0;

    USART1->CR1 = 0;
    USART1->ICR = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NCF |
                  USART_ICR_ORECF | USART_ICR_IDLECF;
    (void)USART1->RDR;
    USART1->BRR = (apb_clk_hz + USART_BAUD / 2u) / USART_BAUD;
    USART1->CR1 = USART_CR1_RE | USART_CR1_TE;
    USART1->CR2 = 0;
    USART1->CR1 |= USART_CR1_UE;
    USART1->CR1 |= USART_CR1_RXNEIE;
    NVIC_EnableIRQ(USART1_IRQn);
}

int usart_write_str(Usart *u, const char *s) {
    int count = 0;
    while (*s && tx_push(u, (uint8_t)*s)) {
        s++;
        count++;
    }
    return count;
}

void usart_write_int(Usart *u, int value) {
    char buf[12];
    char tmp[12];
    int n = 0;
    int i;
    unsigned int uvalue;

    if (value == 0) {
        usart_write_str(u, "0");
        return;
    }

    if (value < 0) {
        uvalue = (unsigned int)(-(value + 1)) + 1u;
    } else {
        uvalue = (unsigned int)value;
    }

    while (uvalue) {
        tmp[n++] = (char)('0' + (uvalue % 10u));
        uvalue /= 10u;
    }
    i = 0;
    if (value < 0) buf[i++] = '-';
    while (n--) buf[i++] = tmp[n];
    buf[i] = '\0';
    usart_write_str(u, buf);
}

void usart_handle_irq(Usart *u) {
    if ((USART1->CR1 & USART_CR1_TXEIE) && (USART1->ISR & USART_ISR_TXE)) {
        uint8_t byte;
        if (tx_pop(u, &byte)) {
            USART1->TDR = byte;
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE;
        }
    }

    {
        uint32_t isr = USART1->ISR;
        uint32_t framing = isr & (USART_ISR_FE | USART_ISR_NE | USART_ISR_PE);
        uint32_t overrun = isr & USART_ISR_ORE;

        if (framing | overrun) {
            USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF |
                          USART_ICR_NCF | USART_ICR_PECF;
            if (isr & USART_ISR_RXNE) {
                uint8_t byte = (uint8_t)USART1->RDR;
                if (overrun && !framing && u->rx_count < USART_RX_CAP) {
                    rx_push(u, byte);
                }
            }
            if (overrun) u->rx_overrun++;
        } else if (isr & USART_ISR_RXNE) {
            uint8_t byte = (uint8_t)USART1->RDR;
            if (!rx_push(u, byte)) u->rx_overrun++;
        }
    }
}

bool usart_has_data(const Usart *u) {
    return u->rx_count != 0;
}

int usart_read_byte(Usart *u) {
    return rx_pop(u);
}

bool usart_flush(Usart *u) {
    uint32_t deadline = rcc_ms() + 100u;
    while ((u->tx_count != 0 || !(USART1->ISR & USART_ISR_TC)) &&
           (int32_t)(rcc_ms() - deadline) < 0) {
    }
    return u->tx_count == 0 && (USART1->ISR & USART_ISR_TC) != 0u;
}
