#pragma once

#include <stdbool.h>
#include <stdint.h>

#define TWI_QUEUE_SIZE 4u
#define TWI_TIMEOUT_MS 100u

typedef struct {
    uint8_t address;
    const uint8_t *tx;
    uint8_t tx_len;
    uint8_t *rx;
    uint8_t rx_len;
    void (*callback)(bool ok);
} TwiRequest;

typedef enum {
    TWI_IDLE = 0,
    TWI_START,
    TWI_TX,
    TWI_RX,
    TWI_STOP,
    TWI_ERROR
} TwiState;

typedef struct {
    TwiState state;
    TwiRequest req;
    uint8_t tx_pos;
    uint8_t rx_pos;
    uint16_t timeout;
    TwiRequest queue[TWI_QUEUE_SIZE];
    uint8_t q_head;
    uint8_t q_tail;
    uint8_t q_count;
} Twi;

void twi_init(Twi *t, uint32_t pclk1, uint32_t speed_hz);
bool twi_submit(Twi *t, const TwiRequest *req);
void twi_irq(Twi *t);
void twi_tick_1ms(Twi *t);
