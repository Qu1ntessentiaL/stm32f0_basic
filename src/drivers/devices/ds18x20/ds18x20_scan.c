#include "ds18x20_scan.h"

#if DS18X20_BUS_SCAN_ENABLED

#include "ds18x20_hw.h"
#include "config.h"

#define DS_SEARCH_MAX 8u

static void delay_us(uint16_t us) {
    if (us == 0) return;
    TIM1->CR1 = 0;
    TIM1->DIER = 0;
    TIM1->CCER = 0;
    TIM1->ARR = us;
    TIM1->RCR = 0;
    TIM1->CNT = 0;
    TIM1->EGR = TIM_EGR_UG;
    ds_clear_uif();
    TIM1->CR1 = TIM_CR1_OPM | TIM_CR1_CEN;
    while (!(TIM1->SR & TIM_SR_UIF)) {}
    ds_clear_uif();
}

static void ow_low(void) { GPIOA->BRR = DS_OW_PIN_MASK; }
static void ow_release(void) { GPIOA->BSRR = DS_OW_PIN_MASK; }
static bool ow_level(void) { return (GPIOA->IDR & DS_OW_PIN_MASK) != 0; }

static bool ow_reset(void) {
    bool presence;
    ow_low();
    delay_us(480);
    ow_release();
    delay_us(70);
    presence = !ow_level();
    delay_us(410);
    return presence;
}

static void ow_write_bit(bool bit) {
    ow_low();
    if (bit) {
        delay_us(6);
        ow_release();
        delay_us(64);
    } else {
        delay_us(60);
        ow_release();
        delay_us(10);
    }
}

static bool ow_read_bit(void) {
    bool bit;
    ow_low();
    delay_us(6);
    ow_release();
    delay_us(9);
    bit = ow_level();
    delay_us(55);
    return bit;
}

static void ow_write_byte(uint8_t byte) {
    uint8_t i;
    for (i = 0; i < 8; ++i) ow_write_bit((byte & (1u << i)) != 0);
}

static bool search_next(uint8_t rom[8], int *last_discrepancy, bool *last_device) {
    int id_bit_number;
    int last_zero;
    uint8_t rom_byte;
    uint8_t rom_mask;

    if (*last_device || !ow_reset()) {
        *last_discrepancy = 0;
        *last_device = true;
        return false;
    }

    ow_write_byte(0xF0);
    id_bit_number = 1;
    last_zero = 0;
    rom_byte = 0;
    rom_mask = 1;

    do {
        bool id_bit = ow_read_bit();
        bool cmp_bit = ow_read_bit();
        bool direction;

        if (id_bit && cmp_bit) {
            *last_discrepancy = 0;
            *last_device = true;
            return false;
        }

        if (id_bit != cmp_bit) {
            direction = id_bit;
        } else {
            direction = (id_bit_number < *last_discrepancy)
                                ? ((rom[rom_byte] & rom_mask) != 0)
                                : (id_bit_number == *last_discrepancy);
            if (!direction) last_zero = id_bit_number;
        }

        if (direction) rom[rom_byte] |= rom_mask;
        else rom[rom_byte] = (uint8_t)(rom[rom_byte] & (uint8_t)~rom_mask);

        ow_write_bit(direction);
        ++id_bit_number;
        rom_mask = (uint8_t)(rom_mask << 1);
        if (rom_mask == 0) {
            ++rom_byte;
            rom_mask = 1;
        }
    } while (rom_byte < 8);

    *last_discrepancy = last_zero;
    *last_device = (*last_discrepancy == 0);
    return true;
}

static void uart_hex_byte(Usart *uart, uint8_t value) {
    static const char hex[] = "0123456789ABCDEF";
    char buf[3];
    buf[0] = hex[value >> 4];
    buf[1] = hex[value & 0x0F];
    buf[2] = '\0';
    usart_write_str(uart, buf);
}

static const char *family_name(uint8_t family) {
    if (family == 0x28) return "DS18B20";
    if (family == 0x10) return "DS18S20";
    return "unknown";
}

static void begin_bitbang(void) {
    TIM1->CR1 = 0;
    TIM1->CCER = 0;
    TIM1->DIER = 0;
    GPIOA->MODER = (GPIOA->MODER & ~(3u << (DS_OW_PIN * 2))) | (1u << (DS_OW_PIN * 2));
    GPIOA->OTYPER |= DS_OW_PIN_MASK;
    GPIOA->OSPEEDR |= (3u << (DS_OW_PIN * 2));
    GPIOA->PUPDR &= ~(3u << (DS_OW_PIN * 2));
    ow_release();
}

void ds18x20_scan_bus(Usart *uart) {
    uint8_t rom[8] = {0};
    int last_discrepancy = 0;
    bool last_device = false;
    uint8_t found = 0;

    if (!uart) return;

    begin_bitbang();
    usart_write_str(uart, "DS18x20 bus scan:\r\n");

    while (found < DS_SEARCH_MAX && search_next(rom, &last_discrepancy, &last_device)) {
        uint8_t i;
        usart_write_str(uart, "  [");
        usart_write_int(uart, found);
        usart_write_str(uart, "] ");
        usart_write_str(uart, family_name(rom[0]));
        usart_write_str(uart, "  {{");
        for (i = 0; i < 8; ++i) {
            usart_write_str(uart, "0x");
            uart_hex_byte(uart, rom[i]);
            if (i + 1 < 8) usart_write_str(uart, ", ");
        }
        usart_write_str(uart, "}}");
        if (dallas_crc8(rom, 7) != rom[7]) usart_write_str(uart, "  CRC error");
        usart_write_str(uart, "\r\n");
        usart_flush(uart);
        ++found;
    }

    if (found == 0) {
        usart_write_str(uart, "  no devices\r\n");
    } else if (!last_device && found == DS_SEARCH_MAX) {
        usart_write_str(uart, "  (scan truncated)\r\n");
    }
    usart_write_str(uart, "Found: ");
    usart_write_int(uart, found);
    usart_write_str(uart, "\r\n");
    usart_flush(uart);
}

#else

void ds18x20_scan_bus(Usart *uart) {
    (void)uart;
}

#endif
