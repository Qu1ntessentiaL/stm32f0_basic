#include "ds18x20.h"

#define DS_SHORT_PULSE_MAX 0x0Au
#define DS_ONE_PULSE 1u
#define DS_ZERO_PULSE 60u
#define DS_BIT_SLOT (DS_ONE_PULSE + DS_ZERO_PULSE + 1u)
#define DS_WAIT_TICK_US 62500u
#define DS_CONVERT_POLL_MAX 12u
#define DS_PAUSE_REPEATS 3u
#define DS_SKIP_BITS 16u
#define DS_MATCH_BITS 80u

static const uint8_t k_convert_cmd[17] = {
        60, 60, 1, 1, 60, 60, 1, 1,
        60, 60, 1, 60, 60, 60, 1, 60,
        0
};

static const uint8_t k_skip_read_cmd[17] = {
        60, 60, 1, 1, 60, 60, 1, 1,
        60, 1, 1, 1, 1, 1, 60, 1,
        0
};

static uint8_t match_cmd[DS18X20_SENSOR_COUNT][81];

static bool rom_specified(uint8_t slot) {
    uint8_t i;
    if (slot >= DS18X20_SENSOR_COUNT) return false;
    for (i = 0; i < 8; i++) {
        if (DS18X20_SENSORS[slot][i] != 0) return true;
    }
    return false;
}

static uint8_t bit_to_pulse(uint8_t byte, uint8_t bit) {
    return (byte & (1u << bit)) ? DS_ONE_PULSE : DS_ZERO_PULSE;
}

static void build_cmd(const uint8_t *bytes, uint8_t n, uint8_t *out) {
    uint8_t i, bit;
    for (i = 0; i < n; i++) {
        for (bit = 0; bit < 8; bit++) {
            out[i * 8u + bit] = bit_to_pulse(bytes[i], bit);
        }
    }
    out[n * 8u] = 0;
}

static void build_match_table(void) {
    uint8_t slot;
    for (slot = 0; slot < DS18X20_SENSOR_COUNT; slot++) {
        uint8_t bytes[10];
        uint8_t i;
        bytes[0] = 0x55;
        for (i = 0; i < 8; i++) bytes[1u + i] = DS18X20_SENSORS[slot][i];
        bytes[9] = 0xBE;
        build_cmd(bytes, 10, match_cmd[slot]);
    }
}

static void reset_on_bad_rom(void) {
    NVIC_SystemReset();
    while (1) {}
}

static void check_rom_table(void) {
    uint8_t slot;
    bool unspecified = false;
    for (slot = 0; slot < DS18X20_SENSOR_COUNT; slot++) {
        if (!rom_specified(slot)) {
            unspecified = true;
            continue;
        }
        if (dallas_crc8(DS18X20_SENSORS[slot], 7) != DS18X20_SENSORS[slot][7]) {
            reset_on_bad_rom();
        }
    }
    if (DS18X20_SENSOR_COUNT != 1 && unspecified) {
        reset_on_bad_rom();
    }
}

static void configure_pin(void) {
    GPIOA->MODER = (GPIOA->MODER & ~(3u << (DS_OW_PIN * 2))) | (2u << (DS_OW_PIN * 2));
    GPIOA->OTYPER |= DS_OW_PIN_MASK;
    GPIOA->OSPEEDR |= (3u << (DS_OW_PIN * 2));
    GPIOA->PUPDR &= ~(3u << (DS_OW_PIN * 2));
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~0xFu) | 0x2u;
}

static void force_update(void) {
    TIM1->EGR = TIM_EGR_UG;
    ds_clear_uif();
}

static void start_timer(uint16_t arr, uint8_t rcr) {
    DMA1_Channel3->CCR = 0;
    DMA1_Channel4->CCR = 0;
    TIM1->DIER = 0;
    TIM1->CCER = 0;
    TIM1->ARR = arr;
    TIM1->RCR = rcr;
    force_update();
    TIM1->CR1 = TIM_CR1_URS | TIM_CR1_OPM | TIM_CR1_CEN;
}

static void reset_bus(Ds18x20 *dev) {
    TIM1->ARR = (uint16_t)(DS_RESET_MIN_US * 2u);
    TIM1->CCR1 = (uint16_t)DS_RESET_MIN_US;
    TIM1->CCMR1 = (TIM_CCMR1_OC1M_0 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE) |
                  (TIM_CCMR1_CC2S_1 | TIM_CCMR1_IC2F_0 | TIM_CCMR1_IC2F_1 | TIM_CCMR1_IC2F_2);
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E;
    TIM1->RCR = 0;
    DMA1_Channel3->CCR = 0;
    DMA1_Channel3->CPAR = (uint32_t)&TIM1->CCR2;
    DMA1_Channel3->CMAR = (uint32_t)dev->buf.edge;
    DMA1_Channel3->CNDTR = 2;
    DMA1_Channel3->CCR = DMA_CCR_MINC | DMA_CCR_PSIZE_0 | DMA_CCR_MSIZE_0 | DMA_CCR_EN;
    force_update();
    TIM1->CCR1 = 0;
    TIM1->DIER = TIM_DIER_CC2DE;
    TIM1->CR1 = TIM_CR1_URS | TIM_CR1_OPM | TIM_CR1_CEN;
}

static void send_command(const uint8_t *cmd, uint16_t bit_count) {
    TIM1->RCR = (uint8_t)(bit_count - 1u);
    TIM1->ARR = DS_BIT_SLOT;
    TIM1->CCR1 = cmd[0];
    TIM1->CCR4 = DS_ONE_PULSE + DS_ZERO_PULSE;
    TIM1->CCMR1 = TIM_CCMR1_OC1M_0 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2;
    TIM1->CCER = TIM_CCER_CC1E;
    TIM1->DIER = TIM_DIER_CC4DE;
    force_update();
    DMA1_Channel4->CCR = 0;
    DMA1_Channel4->CPAR = (uint32_t)&TIM1->CCR1;
    DMA1_Channel4->CMAR = (uint32_t)&cmd[1];
    DMA1_Channel4->CNDTR = bit_count;
    DMA1_Channel4->CCR = DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PSIZE_0 | DMA_CCR_EN;
    TIM1->CR1 = TIM_CR1_URS | TIM_CR1_OPM | TIM_CR1_CEN;
}

static void read_data(Ds18x20 *dev) {
    TIM1->RCR = 72 - 1;
    TIM1->ARR = DS_BIT_SLOT;
    TIM1->CCR1 = DS_ONE_PULSE;
    TIM1->CCMR1 = (TIM_CCMR1_OC1M_0 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE) |
                  (TIM_CCMR1_CC2S_1 | TIM_CCMR1_IC2F_0 | TIM_CCMR1_IC2F_1 | TIM_CCMR1_IC2F_2);
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E;
    TIM1->DIER = TIM_DIER_CC2DE;
    force_update();
    TIM1->CCR1 = 0;
    DMA1_Channel3->CCR = 0;
    DMA1_Channel3->CPAR = (uint32_t)&TIM1->CCR2;
    DMA1_Channel3->CMAR = (uint32_t)dev->buf.pulse;
    DMA1_Channel3->CNDTR = 72;
    DMA1_Channel3->CCR = DMA_CCR_MINC | DMA_CCR_EN;
    TIM1->CR1 = TIM_CR1_URS | TIM_CR1_OPM | TIM_CR1_CEN;
}

static void read_ready_bit(Ds18x20 *dev) {
    dev->buf.pulse[0] = 0xFF;
    TIM1->RCR = 0;
    TIM1->ARR = DS_BIT_SLOT;
    TIM1->CCR1 = DS_ONE_PULSE;
    TIM1->CCMR1 = (TIM_CCMR1_OC1M_0 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1PE) |
                  (TIM_CCMR1_CC2S_1 | TIM_CCMR1_IC2F_0 | TIM_CCMR1_IC2F_1 | TIM_CCMR1_IC2F_2);
    TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E;
    TIM1->DIER = TIM_DIER_CC2DE;
    force_update();
    TIM1->CCR1 = 0;
    DMA1_Channel3->CCR = 0;
    DMA1_Channel3->CPAR = (uint32_t)&TIM1->CCR2;
    DMA1_Channel3->CMAR = (uint32_t)dev->buf.pulse;
    DMA1_Channel3->CNDTR = 1;
    DMA1_Channel3->CCR = DMA_CCR_MINC | DMA_CCR_EN;
    TIM1->CR1 = TIM_CR1_URS | TIM_CR1_OPM | TIM_CR1_CEN;
}

static bool conversion_ready(const Ds18x20 *dev) {
    return dev->buf.pulse[0] <= DS_SHORT_PULSE_MAX;
}

static bool check_presence(const Ds18x20 *dev) {
    return (dev->buf.edge[0] >= DS_RESET_MIN_US) && (dev->buf.edge[0] <= DS_RESET_MAX_US) &&
           (dev->buf.edge[1] >= DS_PRESENCE_MIN_US) && (dev->buf.edge[1] <= DS_PRESENCE_MAX_US);
}

static void emit(Ds18x20 *dev, int16_t temp) {
    if (dev->slot < DS18X20_SENSOR_COUNT) {
        dev->last_temp[dev->slot] = temp;
    }
    if (!dev->on_sample) return;
    if (ds18x20_is_error(temp) && dev->slot < DS18X20_SENSOR_COUNT &&
        dev->last_notified[dev->slot] == temp) {
        return;
    }
    if (dev->slot < DS18X20_SENSOR_COUNT) {
        dev->last_notified[dev->slot] = temp;
    }
    dev->on_sample(dev->slot, temp);
}

static int16_t decode_temperature(const Ds18x20 *dev, const uint8_t pad[9]) {
    int16_t raw = (int16_t)((pad[1] << 8) | pad[0]);
    if (dev->family == DS_FAMILY_S20) {
        int16_t cnt_rem = pad[6];
        int16_t cnt_per_c = pad[7];
        int32_t coarse;
        int32_t fine;
        if (cnt_per_c == 0) return DS_TEMP_ERROR_GENERIC;
        coarse = (raw >> 1) * 10;
        fine = ((cnt_per_c - cnt_rem) * 10) / cnt_per_c;
        return (int16_t)(coarse - 2 + fine);
    }
    return (int16_t)((raw * 10) >> 4);
}

static void pause_or_idle(Ds18x20 *dev) {
    start_timer(DS_WAIT_TICK_US, DS_PAUSE_REPEATS);
    dev->state = DS_IDLE;
}

static void next_slot_or_idle(Ds18x20 *dev) {
    dev->attempts = 0;
    if ((uint8_t)(dev->slot + 1u) < DS18X20_SENSOR_COUNT) {
        dev->slot++;
        reset_bus(dev);
        dev->state = DS_SLOT_SELECT;
    } else {
        pause_or_idle(dev);
    }
}

static void emit_bus_absent(Ds18x20 *dev) {
    uint8_t i;
    for (i = 0; i < DS18X20_SENSOR_COUNT; ++i) {
        dev->slot = i;
        emit(dev, DS_TEMP_ERROR_NO_SENSOR);
    }
    dev->attempts = 0;
    pause_or_idle(dev);
}

static void send_slot_read(Ds18x20 *dev) {
    if (rom_specified(dev->slot)) {
        send_command(match_cmd[dev->slot], DS_MATCH_BITS);
        return;
    }
    send_command(k_skip_read_cmd, DS_SKIP_BITS);
}

static void decode_and_report(Ds18x20 *dev) {
    uint8_t pad[9] = {0};
    unsigned byte;
    bool vacant = true;
    bool crc_ok;

    for (byte = 0; byte < 9; ++byte) {
        unsigned bit;
        unsigned bit_start = byte * 8u;
        for (bit = 0; bit < 8; ++bit) {
            if (dev->buf.pulse[bit_start + bit] <= DS_SHORT_PULSE_MAX) {
                pad[byte] = (uint8_t)(pad[byte] | (1u << bit));
            }
        }
    }

    for (byte = 0; byte < 9; byte++) {
        if (pad[byte] != 0xFF) {
            vacant = false;
            break;
        }
    }

    if (rom_specified(dev->slot)) {
        dev->family = DS18X20_SENSORS[dev->slot][0];
    } else {
        dev->family = DS_FAMILY_B20;
    }

    crc_ok = !vacant && (pad[8] == dallas_crc8(pad, 8));
    if (crc_ok) {
        if (!rom_specified(dev->slot) && pad[4] == 0xFF) {
            dev->family = DS_FAMILY_S20;
        }
        dev->attempts = 0;
        emit(dev, decode_temperature(dev, pad));
        next_slot_or_idle(dev);
        return;
    }

    dev->attempts++;
    if (dev->attempts < SENSOR_MAX_RETRIES) {
        reset_bus(dev);
        dev->state = DS_SLOT_SELECT;
        return;
    }

    dev->attempts = 0;
    emit(dev, DS_TEMP_ERROR_CRC_FAIL);
    next_slot_or_idle(dev);
}

void ds18x20_init(Ds18x20 *dev) {
    check_rom_table();
    build_match_table();
    dev->family = DS_FAMILY_B20;
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;
    RCC->AHBENR |= RCC_AHBENR_GPIOAEN | RCC_AHBENR_DMA1EN;
    TIM1->PSC = DS_TIM_PRESCALER;
    TIM1->CR1 = TIM_CR1_URS;
    TIM1->BDTR = TIM_BDTR_MOE;
    configure_pin();
    ds18x20_rearm(dev);
}

void ds18x20_rearm(Ds18x20 *dev) {
    uint8_t i;
    configure_pin();
    TIM1->CR1 = 0;
    TIM1->CCER = 0;
    TIM1->DIER = 0;
    DMA1_Channel3->CCR = 0;
    DMA1_Channel4->CCR = 0;
    TIM1->PSC = DS_TIM_PRESCALER;
    TIM1->CR1 = TIM_CR1_URS;
    dev->slot = 0;
    dev->attempts = 0;
    dev->convert_polls = 0;
    for (i = 0; i < DS18X20_SENSOR_COUNT; ++i) {
        dev->last_temp[i] = DS_TEMP_ERROR_NO_SENSOR;
        dev->last_notified[i] = INT16_MAX;
    }
    reset_bus(dev);
    dev->state = DS_CONVERT;
}

void ds18x20_set_callback(Ds18x20 *dev, DsSampleFn cb) {
    dev->on_sample = cb;
}

int16_t ds18x20_temperature(const Ds18x20 *dev, uint8_t slot) {
    if (slot < DS18X20_SENSOR_COUNT) return dev->last_temp[slot];
    return DS_TEMP_ERROR_NO_SENSOR;
}

void ds18x20_poll(Ds18x20 *dev) {
    if (!(TIM1->SR & TIM_SR_UIF)) return;
    ds_clear_uif();

    switch (dev->state) {
    case DS_IDLE:
        dev->slot = 0;
        dev->attempts = 0;
        reset_bus(dev);
        dev->state = DS_CONVERT;
        break;
    case DS_CONVERT:
        if (!check_presence(dev)) {
            emit_bus_absent(dev);
            break;
        }
        send_command(k_convert_cmd, DS_SKIP_BITS);
        dev->state = DS_WAIT;
        break;
    case DS_WAIT:
        dev->convert_polls = 0;
        start_timer(DS_WAIT_TICK_US, 0);
        dev->state = DS_WAIT_POLL;
        break;
    case DS_WAIT_POLL:
        read_ready_bit(dev);
        dev->state = DS_WAIT_CHECK;
        break;
    case DS_WAIT_CHECK:
        dev->convert_polls++;
        if (conversion_ready(dev) || dev->convert_polls >= DS_CONVERT_POLL_MAX) {
            dev->convert_polls = 0;
            reset_bus(dev);
            dev->state = DS_SLOT_SELECT;
        } else {
            start_timer(DS_WAIT_TICK_US, 0);
            dev->state = DS_WAIT_POLL;
        }
        break;
    case DS_SLOT_SELECT:
        if (!check_presence(dev)) {
            emit_bus_absent(dev);
            break;
        }
        send_slot_read(dev);
        dev->state = DS_SLOT_READ;
        break;
    case DS_SLOT_READ:
        read_data(dev);
        dev->state = DS_SLOT_DECODE;
        break;
    case DS_SLOT_DECODE:
        decode_and_report(dev);
        break;
    }
}
