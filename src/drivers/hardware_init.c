#include "hardware_init.h"
#include "app.h"
#include "config.h"
#include "rcc.h"

void hardware_init(App *app) {
    static Usart uart1;
    static Twi i2c1;
    static Tim tim17;
    static Gpio red_led;
    static Gpio green_led;
    static Gpio blue_led;
    static Gpio light;
    static Gpio charger;
    static Gpio buzzer;
    static Ht1621 display;
    static Ds18x20 sensor;
    static Pwm piezo;
    static Buttons btns;
    static EventQueue queue;

    rcc_init_48mhz();
    rcc_freeze_debug();
    SysTick_Config(SYSTEM_CLOCK_HZ / 1000u);

#if UART_DIAGNOSTIC_ENABLED
    usart_init(&uart1, SYSTEM_CLOCK_HZ);
    app->uart = &uart1;
#else
    (void)uart1;
    app->uart = 0;
#endif

    twi_init(&i2c1, PCLK1_HZ, I2C_SPEED_HZ);
    app->twi = &i2c1;

    tim_bind(&tim17, TIM17);
    tim_init(&tim17, TIM17_PRESCALER, TIM17_ARR);
    tim_start(&tim17);
    app->tim17 = &tim17;

    gpio_bind(&red_led, GPIOA, GPIO_PIN_RED_LED);
    gpio_bind(&green_led, GPIOA, GPIO_PIN_GREEN_LED);
    gpio_bind(&blue_led, GPIOA, GPIO_PIN_BLUE_LED);
    gpio_bind(&light, GPIOB, GPIO_PIN_LIGHT);
    gpio_bind(&charger, GPIOA, GPIO_PIN_CHARGER);
    gpio_bind(&buzzer, GPIOB, GPIO_PIN_BUZZER);

    gpio_init(&red_led, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_MED);
    gpio_reset(&red_led);

#if HEATER_CONTROL_ENABLED
    gpio_init(&green_led, GPIO_MODE_ALT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_HIGH);
    gpio_set_af(&green_led, 1);
#else
    gpio_init(&green_led, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_MED);
    gpio_reset(&green_led);
#endif

    gpio_init(&blue_led, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_MED);
    gpio_reset(&blue_led);

    gpio_init(&light, GPIO_MODE_OUTPUT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_MED);
    gpio_reset(&light);

    gpio_init(&charger, GPIO_MODE_INPUT, GPIO_OUT_OD, GPIO_PULL_NONE, GPIO_SPEED_LOW);

    gpio_init(&buzzer, GPIO_MODE_ALT, GPIO_OUT_PP, GPIO_PULL_NONE, GPIO_SPEED_HIGH);
    gpio_set_af(&buzzer, 0);

    app->red_led = &red_led;
    app->green_led = &green_led;
    app->blue_led = &blue_led;
    app->light = &light;
    app->charger = &charger;

    ht1621_bind(&display);
    ht1621_init(&display);
    app->display = &display;

    ds18x20_init(&sensor);
    app->sensor = &sensor;

#if HEATER_CONTROL_ENABLED
    {
        static Pwm heater;
        pwm_bind(&heater, TIM3, 1);
        pwm_init(&heater, HEATER_PRESCALER, HEATER_ARR);
        app->heater = &heater;
    }
#else
    app->heater = 0;
#endif

    pwm_bind(&piezo, TIM14, 1);
    pwm_init(&piezo, PIEZO_PRESCALER, PIEZO_ARR);
    app->piezo = &piezo;

    buttons_init(&btns, GPIOA, 1, GPIOA, 2, GPIOA, 3, GPIOA, 4);
    app->buttons = &btns;
    app->queue = &queue;
}

void watchdog_start(void) {
    rcc_iwdg_init();
}
