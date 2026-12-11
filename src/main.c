#include "stm32f0xx.h"
#include "app.h"
#include "app_loop.h"
#include "hardware_init.h"
#include "services_init.h"

App app;

int main(void) {
    __disable_irq();
    hardware_init(&app);
    __enable_irq();
    services_init(&app);
    watchdog_start();

    while (1) {
        app_loop(&app);
    }
}
