#pragma once

#include "ds18x20_hw.h"
#include <stdbool.h>
#include <stdint.h>

#define DS_TEMP_ERROR_GENERIC ((int16_t)INT16_MIN)
#define DS_TEMP_ERROR_NO_SENSOR ((int16_t)(INT16_MIN + 1))
#define DS_TEMP_ERROR_CRC_FAIL ((int16_t)(INT16_MIN + 2))

#define DS_FAMILY_S20 0x10u
#define DS_FAMILY_B20 0x28u

typedef enum {
    DS_IDLE = 0,
    DS_CONVERT,
    DS_WAIT,
    DS_WAIT_POLL,
    DS_WAIT_CHECK,
    DS_SLOT_SELECT,
    DS_SLOT_READ,
    DS_SLOT_DECODE
} DsState;

typedef void (*DsSampleFn)(uint8_t slot, int16_t temp);

typedef struct {
    union {
        volatile uint16_t edge[2];
        volatile uint8_t pulse[72];
    } buf;
    DsState state;
    uint8_t family;
    uint8_t slot;
    uint8_t attempts;
    uint8_t convert_polls;
    int16_t last_temp[DS18X20_SENSOR_COUNT];
    int16_t last_notified[DS18X20_SENSOR_COUNT];
    DsSampleFn on_sample;
} Ds18x20;

static inline bool ds18x20_is_error(int16_t value) {
    return value <= DS_TEMP_ERROR_CRC_FAIL;
}

void ds18x20_init(Ds18x20 *dev);
void ds18x20_poll(Ds18x20 *dev);
void ds18x20_rearm(Ds18x20 *dev);
void ds18x20_set_callback(Ds18x20 *dev, DsSampleFn cb);
int16_t ds18x20_temperature(const Ds18x20 *dev, uint8_t slot);
