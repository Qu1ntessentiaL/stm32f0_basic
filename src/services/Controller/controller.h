#pragma once

#include "beep.h"
#include "event.h"
#include "gpio.h"
#include "ht1621.h"
#include "pid.h"
#include "tim.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    CTRL_IDLE = 0,
    CTRL_HEATING = 1,
    CTRL_ERROR = 2,
    CTRL_ANY = 3,
    CTRL_COMPUTE = 0xFF
} CtrlState;

typedef struct Controller Controller;

typedef bool (*CtrlGuard)(const Controller *c, const Event *e);
typedef CtrlState (*CtrlAction)(Controller *c, const Event *e);

struct Controller {
    int setpoint;
    int current;
    bool have_sample;
    bool sensor_fault;
    bool overtemp;
    CtrlState state;
    bool showing_setpoint;
    uint32_t setpoint_deadline;
    int heater_power;
    uint32_t last_pid_ms;
    bool s1_held;
    bool s2_held;
    bool s3_held;
    bool s4_held;
    uint8_t error_blink;
    bool in_menu;
    uint8_t menu_item;
    uint32_t menu_deadline;
    uint32_t menu_lock_until;
    bool backlight;
    bool key_sound;
    Pid pid;
    Ht1621 *display;
    Beep *beep;
    Pwm *heater;
    Gpio *red_led;
    Gpio *light;
    Gpio *green_led;
};

void controller_bind(Controller *c, Ht1621 *display, Beep *beep, Pwm *heater,
                     Gpio *red_led, Gpio *light, Gpio *green_led);
void controller_init(Controller *c);
void controller_process(Controller *c, const Event *e);
void controller_poll(Controller *c);
