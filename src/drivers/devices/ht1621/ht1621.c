#include "ht1621.h"
#include "config.h"
#include "stm32f0xx.h"

#define HT_BIT_DELAY_US 1u
#define HT_INIT_DELAY_US 1000u
#define HT_SHARED_NIBBLE 0x17u
#define HT_SHARED_SEG_MASK 0x01u
#define HT_DOT_MASK 0x02u
#define HT_GLYPH_DASH 18u

enum {
    HT_CMD_SYSEN = 0x01,
    HT_CMD_LCDON = 0x03,
    HT_CMD_RC256K = 0x18,
    HT_CMD_BIAS12 = 0x28
};

static const uint8_t k_digits[10][4] = {
        {3, 2, 1, 3}, {0, 0, 1, 2}, {2, 3, 0, 3}, {0, 3, 1, 3}, {1, 1, 1, 2},
        {1, 3, 1, 1}, {3, 3, 1, 1}, {0, 0, 1, 3}, {3, 3, 1, 3}, {1, 3, 1, 3},
};

static const uint8_t k_letters[21][4] = {
        {3, 1, 1, 3}, {3, 3, 1, 0}, {3, 2, 0, 1}, {2, 3, 1, 2}, {3, 3, 0, 1},
        {3, 1, 0, 1}, {3, 2, 1, 1}, {3, 1, 1, 0}, {3, 0, 0, 0}, {0, 2, 1, 2},
        {3, 2, 0, 0}, {2, 1, 1, 0}, {2, 3, 1, 0}, {3, 1, 0, 3}, {2, 1, 0, 0},
        {3, 3, 0, 0}, {3, 2, 1, 2}, {3, 1, 1, 2}, {0, 1, 0, 0}, {0, 2, 0, 0},
        {0, 0, 0, 0},
};

static const uint8_t k_dot_addrs[5] = {0x03, 0x07, 0x0B, 0x0F, 0x13};

static const struct {
    uint8_t addr;
    uint8_t mask;
} k_charge[4] = {
        {0x1A, 1}, {0x1B, 2}, {0x1B, 1}, {0x1A, 2},
};

static const struct {
    uint8_t addr;
    uint8_t mask;
} k_specials[4] = {
        {0x00, 0x01}, {0x00, 0x02}, {0x17, 0x02}, {0x19, 0x02},
};

static void init_us_timer(void) {
    RCC->APB2ENR |= RCC_APB2ENR_TIM16EN;
    TIM16->CR1 = 0;
    TIM16->PSC = (uint16_t)(SYSTEM_CLOCK_HZ / 1000000u - 1u);
    TIM16->ARR = 0xFFFFu;
    TIM16->EGR = TIM_EGR_UG;
    TIM16->CNT = 0;
    TIM16->CR1 = TIM_CR1_CEN;
}

static void delay_us(uint32_t us) {
    uint16_t start = (uint16_t)TIM16->CNT;
    while ((uint16_t)((uint16_t)TIM16->CNT - start) < us) {}
}

static void write_bit(Ht1621 *lcd, bool bit) {
    if (bit) gpio_set(&lcd->data);
    else gpio_reset(&lcd->data);
    delay_us(HT_BIT_DELAY_US);
    gpio_reset(&lcd->wr);
    delay_us(HT_BIT_DELAY_US);
    gpio_set(&lcd->wr);
    delay_us(HT_BIT_DELAY_US);
}

static void begin_transfer(Ht1621 *lcd, bool is_data) {
    gpio_set(&lcd->cs);
    delay_us(HT_BIT_DELAY_US);
    gpio_reset(&lcd->cs);
    delay_us(HT_BIT_DELAY_US);
    write_bit(lcd, true);
    write_bit(lcd, false);
    write_bit(lcd, is_data);
}

static void end_transfer(Ht1621 *lcd) {
    delay_us(HT_BIT_DELAY_US);
    gpio_set(&lcd->cs);
    delay_us(HT_BIT_DELAY_US);
}

static void write_command(Ht1621 *lcd, uint8_t cmd) {
    uint8_t i;
    begin_transfer(lcd, false);
    for (i = 0; i < 8; ++i) {
        write_bit(lcd, (cmd & 0x80) != 0);
        cmd <<= 1;
    }
    write_bit(lcd, false);
    end_transfer(lcd);
}

static void write_burst(Ht1621 *lcd, uint8_t start, uint8_t end) {
    uint8_t addr;
    uint8_t i;
    uint8_t a;
    if (start >= HT_VRAM_SIZE || end >= HT_VRAM_SIZE || start > end) return;
    begin_transfer(lcd, true);
    addr = (uint8_t)(start << 2);
    for (i = 0; i < 6; ++i) {
        write_bit(lcd, (addr & 0x80) != 0);
        addr <<= 1;
    }
    for (a = start; a <= end; ++a) {
        uint8_t data = lcd->vram[a];
        uint8_t b;
        for (b = 0; b < 4; ++b) {
            write_bit(lcd, (data & 0x01) != 0);
            data >>= 1;
        }
    }
    end_transfer(lcd);
}

static void flush_all(Ht1621 *lcd) {
    write_burst(lcd, 0, HT_VRAM_SIZE - 1);
}

static void flush_dirty(Ht1621 *lcd) {
    uint32_t dirty = lcd->dirty;
    if (!dirty) return;
    if (dirty == 0xFFFFFFFFu || __builtin_popcount(dirty) > HT_VRAM_SIZE / 2) {
        flush_all(lcd);
        lcd->dirty = 0;
        return;
    }
    while (dirty) {
        uint8_t start = (uint8_t)__builtin_ctz(dirty);
        uint8_t end = start;
        uint32_t run = 1u << start;
        uint32_t through_end;
        uint32_t before_start;
        while (end + 1u < HT_VRAM_SIZE && (dirty & (run << 1))) {
            ++end;
            run <<= 1;
        }
        write_burst(lcd, start, end);
        through_end = (end == 31) ? UINT32_MAX : ((1u << (end + 1)) - 1u);
        before_start = (start == 0) ? 0u : ((1u << start) - 1u);
        dirty &= ~(through_end & ~before_start);
    }
    lcd->dirty = 0;
}

static void touch(Ht1621 *lcd, uint8_t addr, uint8_t value) {
    if (addr >= HT_VRAM_SIZE) return;
    value &= 0x0Fu;
    if (lcd->vram[addr] == value) return;
    lcd->vram[addr] = value;
    lcd->dirty |= (1u << addr);
}

static void set_bits(Ht1621 *lcd, uint8_t addr, uint8_t mask) {
    if (addr >= HT_VRAM_SIZE) return;
    touch(lcd, addr, (uint8_t)(lcd->vram[addr] | mask));
}

static void clear_bits(Ht1621 *lcd, uint8_t addr, uint8_t mask) {
    if (addr >= HT_VRAM_SIZE) return;
    touch(lcd, addr, (uint8_t)(lcd->vram[addr] & (uint8_t)~mask));
}

static uint8_t glyph_mask(uint8_t rel) {
    return (rel == 3) ? 0x01u : 0x03u;
}

static uint8_t digit_base(uint8_t position) {
    return (uint8_t)((HT_DIGIT_COUNT - 1u - position) * HT_SEGS_PER_DIGIT);
}

static void write_glyph(Ht1621 *lcd, uint8_t base, const uint8_t segs[4]) {
    uint8_t i;
    for (i = 0; i < HT_SEGS_PER_DIGIT; ++i) {
        uint8_t addr = (uint8_t)(base + i + 1u);
        uint8_t mask = glyph_mask((uint8_t)(i + 1u));
        uint8_t value = (uint8_t)((lcd->vram[addr] & (uint8_t)~mask) | (segs[i] & mask));
        touch(lcd, addr, value);
    }
}

static int letter_index(char c) {
    switch (c) {
    case 'A': return 0;
    case 'b': return 1;
    case 'C': return 2;
    case 'd': return 3;
    case 'E': return 4;
    case 'F': return 5;
    case 'G': return 6;
    case 'h': return 7;
    case 'I': return 8;
    case 'J': return 9;
    case 'L': return 10;
    case 'n': return 11;
    case 'o': return 12;
    case 'P': return 13;
    case 'r': return 14;
    case 't': return 15;
    case 'U': return 16;
    case 'X': return 17;
    case '-': return 18;
    case '_': return 19;
    case ' ': return 20;
    default: return -1;
    }
}

static void show_char(Ht1621 *lcd, uint8_t position, char c) {
    int idx;
    if (position >= HT_DIGIT_COUNT) return;
    if (c >= '0' && c <= '9') {
        write_glyph(lcd, digit_base(position), k_digits[c - '0']);
        return;
    }
    if (c == 'S' || c == 's') {
        write_glyph(lcd, digit_base(position), k_digits[5]);
        return;
    }
    idx = letter_index(c);
    if (idx >= 0) write_glyph(lcd, digit_base(position), k_letters[idx]);
}

void ht1621_bind(Ht1621 *lcd) {
    uint8_t i;
    gpio_bind(&lcd->cs, GPIOB, 5);
    gpio_bind(&lcd->wr, GPIOB, 4);
    gpio_bind(&lcd->data, GPIOB, 3);
    gpio_init(&lcd->cs, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_HIGH);
    gpio_init(&lcd->wr, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_HIGH);
    gpio_init(&lcd->data, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_HIGH);
    gpio_set(&lcd->cs);
    gpio_set(&lcd->wr);
    gpio_reset(&lcd->data);
    for (i = 0; i < HT_VRAM_SIZE; i++) lcd->vram[i] = 0;
    lcd->dirty = 0;
}

void ht1621_flush(Ht1621 *lcd) { flush_dirty(lcd); }

void ht1621_full_clear(Ht1621 *lcd) {
    uint8_t i;
    for (i = 0; i < HT_VRAM_SIZE; ++i) lcd->vram[i] = 0;
    lcd->dirty = 0xFFFFFFFFu;
}

void ht1621_clear_seg(Ht1621 *lcd) {
    uint8_t i;
    for (i = 1; i <= HT_DIGIT_COUNT * HT_SEGS_PER_DIGIT; ++i) {
        if (i == HT_SHARED_NIBBLE) clear_bits(lcd, i, HT_SHARED_SEG_MASK);
        else touch(lcd, i, 0);
    }
}

void ht1621_init(Ht1621 *lcd) {
    init_us_timer();
    write_command(lcd, HT_CMD_RC256K);
    delay_us(HT_INIT_DELAY_US);
    write_command(lcd, HT_CMD_BIAS12);
    delay_us(HT_INIT_DELAY_US);
    write_command(lcd, HT_CMD_SYSEN);
    delay_us(HT_INIT_DELAY_US);
    write_command(lcd, HT_CMD_LCDON);
    delay_us(HT_INIT_DELAY_US);
    ht1621_full_clear(lcd);
    ht1621_flush(lcd);
}

void ht1621_show_dot(Ht1621 *lcd, uint8_t position, bool enable) {
    uint8_t addr;
    if (position == 0 || position >= HT_DIGIT_COUNT) return;
    addr = k_dot_addrs[5 - position];
    if (enable) set_bits(lcd, addr, HT_DOT_MASK);
    else clear_bits(lcd, addr, HT_DOT_MASK);
}

void ht1621_show_special(Ht1621 *lcd, HtSpecial type, bool enable) {
    if ((uint8_t)type >= 4) return;
    if (enable) set_bits(lcd, k_specials[type].addr, k_specials[type].mask);
    else clear_bits(lcd, k_specials[type].addr, k_specials[type].mask);
}

void ht1621_show_digit(Ht1621 *lcd, uint8_t position, uint8_t digit, bool with_dot) {
    if (position >= HT_DIGIT_COUNT || digit > 9) return;
    write_glyph(lcd, digit_base(position), k_digits[digit]);
    if (with_dot && position > 0) set_bits(lcd, k_dot_addrs[5 - position], HT_DOT_MASK);
}

void ht1621_show_full(Ht1621 *lcd) {
    uint8_t i;
    for (i = 0; i < HT_VRAM_SIZE; ++i) touch(lcd, i, 0x0F);
}

void ht1621_show_letter(Ht1621 *lcd, uint8_t position, char c) {
    show_char(lcd, position, c);
}

void ht1621_show_string(Ht1621 *lcd, const char *str) {
    uint8_t len = 0;
    uint8_t i;
    if (!str) return;
    ht1621_clear_seg(lcd);
    while (len < HT_DIGIT_COUNT && str[len]) ++len;
    for (i = 0; i < len; ++i) show_char(lcd, i, str[len - 1 - i]);
}

void ht1621_show_int(Ht1621 *lcd, int value) {
    bool negative = value < 0;
    unsigned mag = negative ? (unsigned)(-(value + 1)) + 1u : (unsigned)value;
    unsigned tmp = mag;
    uint8_t digits = 0;
    uint8_t max_digits = negative ? 5u : 6u;
    uint8_t pos = 0;

    ht1621_clear_seg(lcd);
    do {
        ++digits;
        tmp /= 10u;
    } while (tmp);

    if (digits > max_digits) {
        uint8_t i;
        for (i = 0; i < HT_DIGIT_COUNT; ++i) {
            write_glyph(lcd, digit_base(i), k_letters[HT_GLYPH_DASH]);
        }
        return;
    }

    do {
        write_glyph(lcd, digit_base(pos), k_digits[mag % 10u]);
        mag /= 10u;
        ++pos;
    } while (mag && pos < HT_DIGIT_COUNT);

    if (negative && pos < HT_DIGIT_COUNT) {
        write_glyph(lcd, digit_base(pos), k_letters[HT_GLYPH_DASH]);
    }
}

void ht1621_show_charge(Ht1621 *lcd, uint8_t level) {
    uint8_t i;
    if (level > 3) level = 3;
    for (i = 0; i < 4; ++i) {
        if (i <= level) set_bits(lcd, k_charge[i].addr, k_charge[i].mask);
        else clear_bits(lcd, k_charge[i].addr, k_charge[i].mask);
    }
}

void ht1621_show_date(Ht1621 *lcd, uint8_t day, uint8_t month, uint8_t year) {
    uint8_t digits[6];
    uint8_t pos;
    day %= 100;
    month %= 100;
    year %= 100;
    if (day == 0 || day > 31 || month == 0 || month > 12) return;
    ht1621_clear_seg(lcd);
    digits[0] = (uint8_t)(year % 10);
    digits[1] = (uint8_t)(year / 10);
    digits[2] = (uint8_t)(month % 10);
    digits[3] = (uint8_t)(month / 10);
    digits[4] = (uint8_t)(day % 10);
    digits[5] = (uint8_t)(day / 10);
    for (pos = 0; pos < HT_DIGIT_COUNT; ++pos) {
        write_glyph(lcd, digit_base(pos), k_digits[digits[pos]]);
        if (pos == 2 || pos == 4) set_bits(lcd, k_dot_addrs[5 - pos], HT_DOT_MASK);
    }
}
