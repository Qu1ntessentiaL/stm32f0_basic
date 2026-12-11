#pragma once

#include "beep.h"
#include "buttons.h"
#include "controller.h"
#include "ds18x20.h"
#include "event.h"
#include "gpio.h"
#include "ht1621.h"
#include "melody.h"
#include "tim.h"
#include "twi.h"
#include "usart.h"

typedef struct App {
    Usart *uart;
    Twi *twi;
    Tim *tim17;
    Ds18x20 *sensor;
    Ht1621 *display;
    Gpio *red_led;
    Gpio *green_led;
    Gpio *blue_led;
    Gpio *light;
    Gpio *charger;
    Pwm *heater;
    Pwm *piezo;
    Buttons *buttons;
    EventQueue *queue;
    Beep *beep;
    Melody *melody;
    Controller *ctrl;
} App;
