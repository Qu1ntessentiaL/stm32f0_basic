#pragma once

#include "stm32f0xx.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    GPIO_MODE_INPUT = 0,
    GPIO_MODE_OUTPUT = 1,
    GPIO_MODE_ALT = 2,
    GPIO_MODE_ANALOG = 3
} GpioMode;

typedef enum {
    GPIO_OUT_PP = 0,
    GPIO_OUT_OD = 1
} GpioOutType;

typedef enum {
    GPIO_PULL_NONE = 0,
    GPIO_PULL_UP = 1,
    GPIO_PULL_DOWN = 2
} GpioPull;

typedef enum {
    GPIO_SPEED_LOW = 0,
    GPIO_SPEED_MED = 1,
    GPIO_SPEED_HIGH = 2
} GpioSpeed;

typedef struct {
    GPIO_TypeDef *port;
    uint8_t pin;
    uint32_t pin_mask;
    uint32_t pin_pos;
} Gpio;

void gpio_bind(Gpio *g, GPIO_TypeDef *port, uint8_t pin);
void gpio_init(Gpio *g, GpioMode mode, GpioOutType type, GpioPull pull, GpioSpeed speed);
void gpio_set(const Gpio *g);
void gpio_reset(const Gpio *g);
void gpio_toggle(const Gpio *g);
bool gpio_read(const Gpio *g);
void gpio_set_af(const Gpio *g, uint8_t af);
