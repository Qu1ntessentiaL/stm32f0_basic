#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define USART_BAUD 115200u
#define USART_TX_CAP 128u
#define USART_RX_CAP 32u

typedef struct {
    uint8_t tx[USART_TX_CAP];
    uint8_t rx[USART_RX_CAP];
    volatile uint16_t tx_head;
    volatile uint16_t tx_tail;
    volatile uint16_t tx_count;
    volatile uint16_t rx_head;
    volatile uint16_t rx_tail;
    volatile uint16_t rx_count;
    volatile uint32_t rx_overrun;
} Usart;

void usart_init(Usart *u, uint32_t apb_clk_hz);
int usart_write_str(Usart *u, const char *s);
void usart_write_int(Usart *u, int value);
void usart_handle_irq(Usart *u);
bool usart_has_data(const Usart *u);
int usart_read_byte(Usart *u);
bool usart_flush(Usart *u);
