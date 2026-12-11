#include "twi.h"
#include "gpio.h"
#include "stm32f0xx.h"

static Twi *twi_dev;

static bool queue_full(const Twi *t) { return t->q_count >= TWI_QUEUE_SIZE; }
static bool queue_empty(const Twi *t) { return t->q_count == 0; }

static void queue_push(Twi *t, const TwiRequest *req) {
    t->queue[t->q_head] = *req;
    t->q_head = (uint8_t)((t->q_head + 1u) % TWI_QUEUE_SIZE);
    t->q_count++;
}

static TwiRequest queue_pop(Twi *t) {
    TwiRequest req = t->queue[t->q_tail];
    t->q_tail = (uint8_t)((t->q_tail + 1u) % TWI_QUEUE_SIZE);
    t->q_count--;
    return req;
}

static void start_next(Twi *t) {
    uint8_t nbytes;
    if (queue_empty(t)) return;

    t->req = queue_pop(t);
    t->tx_pos = 0;
    t->rx_pos = 0;
    t->timeout = TWI_TIMEOUT_MS;
    t->state = TWI_START;

    nbytes = t->req.tx_len ? t->req.tx_len : t->req.rx_len;
    I2C1->CR1 |= I2C_CR1_TXIE | I2C_CR1_RXIE | I2C_CR1_TCIE;
    I2C1->CR2 =
            ((uint32_t)t->req.address << 1) |
            ((uint32_t)nbytes << I2C_CR2_NBYTES_Pos) |
            (t->req.rx_len ? I2C_CR2_RD_WRN : 0) |
            I2C_CR2_START;
}

static void finish(Twi *t, bool ok) {
    if (t->req.callback) t->req.callback(ok);
    t->state = TWI_IDLE;
    I2C1->CR1 &= ~(I2C_CR1_TXIE | I2C_CR1_RXIE | I2C_CR1_TCIE);
    start_next(t);
}

void twi_init(Twi *t, uint32_t pclk1, uint32_t speed_hz) {
    Gpio scl;
    Gpio sda;
    uint32_t timing = 0;

    twi_dev = t;
    gpio_bind(&scl, GPIOB, 6);
    gpio_bind(&sda, GPIOB, 7);
    gpio_init(&scl, GPIO_MODE_ALT, GPIO_OUT_OD, GPIO_PULL_NONE, GPIO_SPEED_LOW);
    gpio_set_af(&scl, 1);
    gpio_init(&sda, GPIO_MODE_ALT, GPIO_OUT_OD, GPIO_PULL_NONE, GPIO_SPEED_LOW);
    gpio_set_af(&sda, 1);

    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    I2C1->CR1 &= ~I2C_CR1_PE;

    if (speed_hz <= 100000u) {
        if (pclk1 == 8000000u) {
            timing =
                    (1u << I2C_TIMINGR_PRESC_Pos) |
                    (4u << I2C_TIMINGR_SCLDEL_Pos) |
                    (2u << I2C_TIMINGR_SDADEL_Pos) |
                    (15u << I2C_TIMINGR_SCLH_Pos) |
                    (19u << I2C_TIMINGR_SCLL_Pos);
        } else if (pclk1 == 48000000u) {
            timing =
                    (5u << I2C_TIMINGR_PRESC_Pos) |
                    (9u << I2C_TIMINGR_SCLDEL_Pos) |
                    (4u << I2C_TIMINGR_SDADEL_Pos) |
                    (33u << I2C_TIMINGR_SCLH_Pos) |
                    (39u << I2C_TIMINGR_SCLL_Pos);
        } else {
            return;
        }
    } else {
        if (pclk1 == 8000000u) {
            timing =
                    (0u << I2C_TIMINGR_PRESC_Pos) |
                    (3u << I2C_TIMINGR_SCLDEL_Pos) |
                    (1u << I2C_TIMINGR_SDADEL_Pos) |
                    (6u << I2C_TIMINGR_SCLH_Pos) |
                    (9u << I2C_TIMINGR_SCLL_Pos);
        } else if (pclk1 == 48000000u) {
            timing =
                    (2u << I2C_TIMINGR_PRESC_Pos) |
                    (9u << I2C_TIMINGR_SCLDEL_Pos) |
                    (3u << I2C_TIMINGR_SDADEL_Pos) |
                    (16u << I2C_TIMINGR_SCLH_Pos) |
                    (21u << I2C_TIMINGR_SCLL_Pos);
        } else {
            return;
        }
    }

    I2C1->TIMINGR = timing;
    I2C1->ICR = I2C_ICR_NACKCF | I2C_ICR_STOPCF | I2C_ICR_BERRCF |
                I2C_ICR_ARLOCF | I2C_ICR_OVRCF;
    I2C1->CR1 = I2C_CR1_ERRIE | I2C_CR1_PE;
    NVIC_EnableIRQ(I2C1_IRQn);
}

bool twi_submit(Twi *t, const TwiRequest *req) {
    uint32_t primask = __get_PRIMASK();
    bool ok;
    __disable_irq();
    if (queue_full(t)) {
        ok = false;
    } else {
        queue_push(t, req);
        if (t->state == TWI_IDLE) start_next(t);
        ok = true;
    }
    if (primask == 0) __enable_irq();
    return ok;
}

void twi_irq(Twi *t) {
    uint32_t isr = I2C1->ISR;

    if (isr & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR)) {
        I2C1->ICR = I2C_ICR_NACKCF | I2C_ICR_BERRCF |
                    I2C_ICR_ARLOCF | I2C_ICR_OVRCF | I2C_ICR_STOPCF;
        if (t->state != TWI_IDLE) {
            I2C1->CR2 |= I2C_CR2_STOP;
            finish(t, false);
        }
        return;
    }

    switch (t->state) {
    case TWI_TX:
        if (isr & I2C_ISR_TXIS) {
            I2C1->TXDR = t->req.tx[t->tx_pos++];
            if (t->tx_pos >= t->req.tx_len) {
                if (t->req.rx_len) {
                    t->state = TWI_START;
                    t->timeout = TWI_TIMEOUT_MS;
                    I2C1->CR2 =
                            ((uint32_t)t->req.address << 1) |
                            ((uint32_t)t->req.rx_len << I2C_CR2_NBYTES_Pos) |
                            I2C_CR2_RD_WRN |
                            I2C_CR2_START;
                } else {
                    t->state = TWI_STOP;
                }
            }
        }
        break;

    case TWI_RX:
        if (isr & I2C_ISR_RXNE) {
            t->req.rx[t->rx_pos++] = (uint8_t)I2C1->RXDR;
            if (t->rx_pos >= t->req.rx_len) t->state = TWI_STOP;
        }
        break;

    case TWI_STOP:
        I2C1->CR2 |= I2C_CR2_STOP;
        finish(t, true);
        break;

    case TWI_ERROR:
        I2C1->CR2 |= I2C_CR2_STOP;
        finish(t, false);
        break;

    default:
        if (isr & I2C_ISR_TXIS) t->state = TWI_TX;
        else if (isr & I2C_ISR_RXNE) t->state = TWI_RX;
        break;
    }
}

void twi_tick_1ms(Twi *t) {
    if (!t || t->state == TWI_IDLE) return;
    if (t->timeout > 0) {
        t->timeout--;
        if (t->timeout == 0) {
            I2C1->CR2 |= I2C_CR2_STOP;
            I2C1->ICR = I2C_ICR_NACKCF | I2C_ICR_STOPCF |
                        I2C_ICR_BERRCF | I2C_ICR_ARLOCF | I2C_ICR_OVRCF;
            finish(t, false);
        }
    }
}

void I2C1_IRQHandler(void) {
    if (twi_dev) twi_irq(twi_dev);
}
