#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/**
 * Глобальные константы прошивки. Флаги 0/1 режутся препроцессором,
 * выключенный код в прошивку не попадает.
 */

#define HEATER_CONTROL_ENABLED 0

#define SYSTEM_CLOCK_HZ 48000000u
#define PCLK1_HZ 48000000u
#define I2C_SPEED_HZ 100000u

#define UART_DIAGNOSTIC_ENABLED 1

#define GPIO_PIN_USART_TX 9
#define GPIO_PIN_USART_RX 10
#define GPIO_PIN_RED_LED 5
#define GPIO_PIN_GREEN_LED 6
#define GPIO_PIN_BLUE_LED 11
#define GPIO_PIN_LIGHT 0
#define GPIO_PIN_CHARGER 15
#define GPIO_PIN_BUZZER 1
#define GPIO_PIN_OW_DATA 8

#define TIM17_PRESCALER 47u
#define TIM17_ARR 999u
#define PIEZO_PRESCALER 47u
#define PIEZO_ARR 499u
#define HEATER_PRESCALER 47u
#define HEATER_ARR 999u

#define PWM_MAX 1000u
#define BEEP_POWER_PERCENT 500u
#define BEEP_FREQUENCY_HZ 3000u
#define BEEP_DURATION_MS 50u

#define UART_BUTTON_PRESS_DURATION_MS 50u
#define EVENT_QUEUE_MAX_SIZE 16u
#define I2C_TIMEOUT_MS 100u

#define APP_LOOP_TICKS_PER_100MS 100u
#define APP_LOOP_MAX_EVENTS_PER_ITER EVENT_QUEUE_MAX_SIZE

#define CONTROLLER_SETPOINT_DEFAULT 400
#define CONTROLLER_SETPOINT_MIN (-95)
#define CONTROLLER_SETPOINT_MAX 995
#define CONTROLLER_SETPOINT_DISPLAY_DURATION_MS 3000u
#define MENU_IDLE_TIMEOUT_MS 5000u
#define MENU_LIGHT_DEFAULT 0
#define MENU_SOUND_DEFAULT 1
#define CONTROLLER_ERROR_DELTA 30
#define CONTROLLER_ERROR_CLEAR_DELTA 10

_Static_assert(CONTROLLER_ERROR_CLEAR_DELTA < CONTROLLER_ERROR_DELTA,
               "гистерезис Error: порог выхода должен быть ниже порога входа");

#define CONTROLLER_PID_SAMPLE_PERIOD_MS 1000u
#define CONTROLLER_PID_OUT_MIN 0
#define CONTROLLER_PID_OUT_MAX 1000
#define CONTROLLER_PID_INTEGR_MIN (-2000)
#define CONTROLLER_PID_INTEGR_MAX 2000
#define CONTROLLER_PID_KP 40000
#define CONTROLLER_PID_KI 500
#define CONTROLLER_PID_KD 300
#define CONTROLLER_PID_SCALE 1000

#define TEMPERATURE_DISPLAY_MIN (-99)
#define TEMPERATURE_DISPLAY_MAX 999
#define TEMPERATURE_DISPLAY_SCALE 10

#define BUTTONS_DOUBLE_CLICK_GAP_MS 250u
#define BUTTONS_COMBO_LONG_THRESHOLD_MS 400u
#define BUTTONS_DEBOUNCE_MS 50u
#define MENU_INPUT_LOCK_MS 220u
#define BUTTONS_HOLD_MS 100u

#define DISPLAY_TEXT_BUFFER_SIZE 5u
#define DISPLAY_TWO_DIGIT_MIN 10
#define DISPLAY_TWO_DIGIT_MAX 99

#define SENSOR_MAX_RETRIES 3u

/**
 * Датчики на одной 1-Wire шине. Индекс — номер датчика.
 * Нулевой ROM допустим только при одном слоте (Skip ROM).
 * Для двух и более у каждой записи должен быть настоящий ROM.
 */
static const uint8_t DS18X20_SENSORS[][8] = {
        {0, 0, 0, 0, 0, 0, 0, 0},
};

#define DS18X20_SENSOR_COUNT (sizeof(DS18X20_SENSORS) / sizeof(DS18X20_SENSORS[0]))
#define DS18X20_CONTROL_SLOT 0

_Static_assert(DS18X20_CONTROL_SLOT < DS18X20_SENSOR_COUNT,
               "DS18X20_CONTROL_SLOT вне таблицы датчиков");
_Static_assert(SENSOR_MAX_RETRIES >= 1, "SENSOR_MAX_RETRIES: хотя бы одна попытка чтения");

#define DS18X20_BUS_SCAN_ENABLED 0

#define WATCHDOG_TIMEOUT_MS 1000u
#define IWDG_PRESCALER 6u
#define IWDG_RELOAD_VALUE 145u
