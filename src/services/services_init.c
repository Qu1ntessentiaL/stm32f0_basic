#include "services_init.h"
#include "app.h"
#include "ds18x20_scan.h"
#include "fw_info.h"
#include "rcc.h"

extern App app;

static void on_ds18x20_sample(uint8_t slot, int16_t temp) {
    if (ds18x20_is_error(temp) && app.uart) {
        const char *msg = "error";
        char line[28] = "DS18x20[";
        char *p = line + 8;
        if (temp == DS_TEMP_ERROR_NO_SENSOR) msg = "no sensor";
        else if (temp == DS_TEMP_ERROR_CRC_FAIL) msg = "CRC fail";
        if (slot >= 10) *p++ = (char)('0' + (slot / 10));
        *p++ = (char)('0' + (slot % 10));
        *p++ = ']';
        *p++ = ' ';
        while (*msg && (p < line + sizeof(line) - 3)) *p++ = *msg++;
        *p++ = '\r';
        *p++ = '\n';
        *p = '\0';
        usart_write_str(app.uart, line);
    }
    if (app.queue) {
        Event ev;
        ev.type = EVT_TEMP_READY;
        ev.value = temp;
        ev.slot = slot;
        event_push(app.queue, ev);
    }
}

static void print_fw_info(Usart *uart) {
    if (!uart) return;
    if (fw_info.magic != FW_INFO_MAGIC) {
        usart_write_str(uart, "\r\nFW info not valid\r\n");
        return;
    }

    usart_write_str(uart, "\r\n=== Firmware Info ===\r\n");
    usart_write_str(uart, "Tag: ");
    usart_write_str(uart, fw_info.tag);
    usart_write_str(uart, "\r\n");
    usart_write_str(uart, "Commit: ");
    usart_write_str(uart, fw_info.commit);
    usart_write_str(uart, "\r\n");
    usart_write_str(uart, "Clock: ");
    switch (rcc_clock_source()) {
    case SYSCLK_HSE_PLL48:
        usart_write_str(uart, "HSE PLL 48MHz\r\n");
        break;
    case SYSCLK_HSI_PLL48:
        usart_write_str(uart, "HSI PLL 48MHz (HSE fail)\r\n");
        break;
    default:
        usart_write_str(uart, "HSI 8MHz (PLL fail)\r\n");
        break;
    }
    usart_write_str(uart, "=====================\r\n");
}

void services_init(App *app_ctx) {
    static Beep beep;
    static Melody melody;
    static Controller ctrl;

    beep_bind(&beep, app_ctx->piezo);
    app_ctx->beep = &beep;

    melody_bind(&melody, app_ctx->piezo);
    app_ctx->melody = &melody;

    controller_bind(&ctrl, app_ctx->display, app_ctx->beep, app_ctx->heater,
                    app_ctx->red_led, app_ctx->light, app_ctx->green_led);
    app_ctx->ctrl = &ctrl;
    controller_init(&ctrl);

    if (app_ctx->sensor) {
        ds18x20_set_callback(app_ctx->sensor, on_ds18x20_sample);
#if DS18X20_BUS_SCAN_ENABLED
        ds18x20_scan_bus(app_ctx->uart);
        ds18x20_rearm(app_ctx->sensor);
#endif
    }

    if (app_ctx->uart) {
        print_fw_info(app_ctx->uart);
        usart_flush(app_ctx->uart);
        usart_write_str(app_ctx->uart, "System ready.\r\n");
        usart_flush(app_ctx->uart);
    }
}
