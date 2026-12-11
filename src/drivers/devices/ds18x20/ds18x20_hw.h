#pragma once

#include "config.h"
#include "stm32f0xx.h"
#include <stdint.h>

#define DS_OW_PIN GPIO_PIN_OW_DATA
#define DS_OW_PIN_MASK (1u << DS_OW_PIN)
#define DS_TIM_PRESCALER ((uint16_t)(SYSTEM_CLOCK_HZ / 1000000u - 1u))
#define DS_CRC_POLY 0x8Cu
#define DS_RESET_MIN_US 480u
#define DS_RESET_MAX_US 540u
#define DS_PRESENCE_MIN_US (DS_RESET_MIN_US + 15u + 60u)
#define DS_PRESENCE_MAX_US (DS_RESET_MAX_US + 60u + 240u)

static inline void ds_clear_uif(void) {
    TIM1->SR = ~TIM_SR_UIF;
}

static inline uint8_t dallas_crc8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0;
    uint8_t i;
    for (i = 0; i < len; ++i) {
        uint8_t in = data[i];
        uint8_t b;
        for (b = 0; b < 8; ++b) {
            uint8_t mix = (crc ^ in) & 1u;
            crc >>= 1;
            if (mix) crc ^= DS_CRC_POLY;
            in >>= 1;
        }
    }
    return crc;
}
