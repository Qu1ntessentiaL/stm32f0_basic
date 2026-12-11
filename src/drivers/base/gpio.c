#include "gpio.h"

static void gpio_clock(const Gpio *g) {
    if (g->port == GPIOA) RCC->AHBENR |= RCC_AHBENR_GPIOAEN;
    else if (g->port == GPIOB) RCC->AHBENR |= RCC_AHBENR_GPIOBEN;
    else if (g->port == GPIOC) RCC->AHBENR |= RCC_AHBENR_GPIOCEN;
    else if (g->port == GPIOD) RCC->AHBENR |= RCC_AHBENR_GPIODEN;
    else if (g->port == GPIOF) RCC->AHBENR |= RCC_AHBENR_GPIOFEN;
    __DSB();
}

void gpio_bind(Gpio *g, GPIO_TypeDef *port, uint8_t pin) {
    g->port = port;
    g->pin = pin;
    g->pin_mask = 1u << pin;
    g->pin_pos = (uint32_t)pin * 2u;
}

void gpio_init(Gpio *g, GpioMode mode, GpioOutType type, GpioPull pull, GpioSpeed speed) {
    gpio_clock(g);
    g->port->MODER = (g->port->MODER & ~(3u << g->pin_pos)) | ((uint32_t)mode << g->pin_pos);
    g->port->OTYPER = (g->port->OTYPER & ~g->pin_mask) | ((uint32_t)type << g->pin);
    g->port->PUPDR = (g->port->PUPDR & ~(3u << g->pin_pos)) | ((uint32_t)pull << g->pin_pos);
    g->port->OSPEEDR = (g->port->OSPEEDR & ~(3u << g->pin_pos)) | ((uint32_t)speed << g->pin_pos);
}

void gpio_set(const Gpio *g) { g->port->BSRR = g->pin_mask; }

void gpio_reset(const Gpio *g) { g->port->BRR = g->pin_mask; }

void gpio_toggle(const Gpio *g) {
    if (gpio_read(g)) gpio_reset(g);
    else gpio_set(g);
}

bool gpio_read(const Gpio *g) {
    return (g->port->IDR & g->pin_mask) != 0;
}

void gpio_set_af(const Gpio *g, uint8_t af) {
    gpio_clock(g);
    g->port->MODER = (g->port->MODER & ~(3u << g->pin_pos)) | (2u << g->pin_pos);
    if (g->pin <= 7) {
        g->port->AFR[0] = (g->port->AFR[0] & ~(0xFu << (g->pin * 4u))) |
                          ((uint32_t)(af & 0xFu) << (g->pin * 4u));
    } else {
        uint8_t offset = (uint8_t)(g->pin - 8u);
        g->port->AFR[1] = (g->port->AFR[1] & ~(0xFu << (offset * 4u))) |
                          ((uint32_t)(af & 0xFu) << (offset * 4u));
    }
}
