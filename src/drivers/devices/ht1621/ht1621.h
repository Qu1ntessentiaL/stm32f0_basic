#pragma once

#include "gpio.h"
#include <stdbool.h>
#include <stdint.h>

#define HT_VRAM_SIZE 32u
#define HT_DIGIT_COUNT 6u
#define HT_SEGS_PER_DIGIT 4u

typedef enum {
    HT_SPECIAL_ARROW = 0,
    HT_SPECIAL_NET,
    HT_SPECIAL_K,
    HT_SPECIAL_G
} HtSpecial;

typedef struct {
    uint8_t vram[HT_VRAM_SIZE];
    uint32_t dirty;
    Gpio cs;
    Gpio wr;
    Gpio data;
} Ht1621;

void ht1621_bind(Ht1621 *lcd);
void ht1621_init(Ht1621 *lcd);
void ht1621_flush(Ht1621 *lcd);
void ht1621_full_clear(Ht1621 *lcd);
void ht1621_clear_seg(Ht1621 *lcd);
void ht1621_show_dot(Ht1621 *lcd, uint8_t position, bool enable);
void ht1621_show_special(Ht1621 *lcd, HtSpecial type, bool enable);
void ht1621_show_full(Ht1621 *lcd);
void ht1621_show_letter(Ht1621 *lcd, uint8_t position, char c);
void ht1621_show_string(Ht1621 *lcd, const char *str);
void ht1621_show_int(Ht1621 *lcd, int value);
void ht1621_show_digit(Ht1621 *lcd, uint8_t position, uint8_t digit, bool with_dot);
void ht1621_show_charge(Ht1621 *lcd, uint8_t level);
void ht1621_show_date(Ht1621 *lcd, uint8_t day, uint8_t month, uint8_t year);
