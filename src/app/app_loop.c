#include "app_loop.h"
#include "app.h"
#include "config.h"
#include "event_dispatcher.h"
#include "rcc.h"

void app_loop(App *app) {
    if (!app->sensor || !app->buttons || !app->queue || !app->ctrl ||
        !app->beep || !app->melody || !app->tim17) {
        rcc_iwdg_reload();
        return;
    }

    ds18x20_poll(app->sensor);
    buttons_poll(app->buttons, app->queue);
    controller_poll(app->ctrl);
    beep_poll(app->beep);
    melody_poll(app->melody);

    {
        enum { MAX_PENDING = 8 };
        static struct {
            Event event;
            uint32_t deadline;
        } pending[MAX_PENDING];
        static uint8_t pending_count = 0;
        uint32_t now = rcc_ms();
        uint8_t i = 0;

        while (i < pending_count) {
            if ((int32_t)(now - pending[i].deadline) >= 0) {
                event_push(app->queue, pending[i].event);
                pending[i] = pending[pending_count - 1];
                pending_count--;
            } else {
                i++;
            }
        }

        if (app->uart && usart_has_data(app->uart)) {
            uint8_t processed = 0;
            while (usart_has_data(app->uart) && processed++ < 8) {
                int byte = usart_read_byte(app->uart);
                Event press;
                Event release;
                if (byte < 0) break;

                press.type = EVT_NONE;
                press.value = 0;
                press.slot = 0;
                release.type = EVT_NONE;
                release.value = 2;
                release.slot = 0;

                switch (byte) {
                case '1':
                    press.type = EVT_BUTTON_S1;
                    release.type = EVT_BUTTON_S1;
                    break;
                case '2':
                    press.type = EVT_BUTTON_S2;
                    release.type = EVT_BUTTON_S2;
                    break;
                case '3':
                    press.type = EVT_BUTTON_S3;
                    release.type = EVT_BUTTON_S3;
                    break;
                case '4':
                    press.type = EVT_BUTTON_S4;
                    release.type = EVT_BUTTON_S4;
                    break;
                default:
                    continue;
                }

                event_push(app->queue, press);
                if (pending_count < MAX_PENDING) {
                    pending[pending_count].event = release;
                    pending[pending_count].deadline = now + UART_BUTTON_PRESS_DURATION_MS;
                    pending_count++;
                } else {
                    event_push(app->queue, release);
                }
            }
        }
    }

    {
        static uint16_t tick100 = 0;
        static uint8_t heartbeat = 0;
        tick100 = (uint16_t)(tick100 + tim_take_irq_count(app->tim17));
        while (tick100 >= APP_LOOP_TICKS_PER_100MS) {
            Event tick;
            tick100 = (uint16_t)(tick100 - APP_LOOP_TICKS_PER_100MS);
            tick.type = EVT_TICK_100MS;
            tick.value = 0;
            tick.slot = 0;
            event_push(app->queue, tick);
            if (app->blue_led && ++heartbeat >= 5) {
                heartbeat = 0;
                gpio_toggle(app->blue_led);
            }
        }
    }

    {
        uint8_t i;
        for (i = 0; i < APP_LOOP_MAX_EVENTS_PER_ITER; ++i) {
            Event e;
            if (!event_pop(app->queue, &e)) break;
            dispatch_event(app, &e);
        }
    }

    rcc_iwdg_reload();
}
