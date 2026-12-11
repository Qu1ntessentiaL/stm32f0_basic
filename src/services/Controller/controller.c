#include "controller.h"
#include "config.h"
#include "ds18x20.h"
#include "rcc.h"

#define SETPOINT_STEP 5
#define MENU_ITEM_COUNT 2u

typedef struct {
    EventType signal;
    CtrlState source;
    CtrlGuard guard;
    CtrlAction action;
    CtrlState to;
} Transition;

static bool time_reached(uint32_t now, uint32_t deadline) {
    return (int32_t)(now - deadline) >= 0;
}

static bool menu_locked(const Controller *c) {
    return !time_reached(rcc_ms(), c->menu_lock_until);
}

static bool guard_held(const Controller *c, const Event *e) {
    return !c->in_menu && e->value == 1;
}

static bool guard_not_menu(const Controller *c, const Event *e) {
    (void)e;
    return !c->in_menu;
}

static bool guard_click_s1(const Controller *c, const Event *e) {
    return guard_not_menu(c, e) && e->value == 2 && !c->s1_held;
}

static bool guard_click_s2(const Controller *c, const Event *e) {
    return guard_not_menu(c, e) && e->value == 2 && !c->s2_held;
}

static bool guard_menu_s4(const Controller *c, const Event *e) {
    return e->value == 0 && !menu_locked(c);
}

static bool guard_menu_s1(const Controller *c, const Event *e) {
    return c->in_menu && e->value == 0 && !menu_locked(c);
}

static bool guard_menu_s2(const Controller *c, const Event *e) {
    return c->in_menu && e->value == 0 && !menu_locked(c);
}

static bool guard_menu_s3(const Controller *c, const Event *e) {
    return c->in_menu && e->value == 0 && !menu_locked(c);
}

static bool guard_menu_combo(const Controller *c, const Event *e) {
    return c->in_menu && e->value == 9 && !menu_locked(c);
}

static void arm_menu_lock(Controller *c) {
    c->menu_lock_until = rcc_ms() + MENU_INPUT_LOCK_MS;
}

static void maybe_beep(Controller *c) {
    if (c->key_sound && c->beep) beep_request(c->beep, BEEP_FREQUENCY_HZ, BEEP_DURATION_MS);
}

static void apply_light(Controller *c) {
    if (!c->light) return;
    if (c->backlight) gpio_set(c->light);
    else gpio_reset(c->light);
}

static void touch_menu(Controller *c) {
    c->menu_deadline = rcc_ms() + MENU_IDLE_TIMEOUT_MS;
}

static void display_sensor_error(Controller *c) {
    if (!c->display) return;
    ht1621_show_string(c->display, "t1 Err");
    ht1621_show_dot(c->display, 1, false);
    ht1621_flush(c->display);
}

static void display_temperature(Controller *c, char label, int value) {
    int clamped;
    bool negative;
    int magnitude;
    int whole;
    int frac;
    char text[7] = {'t', label, ' ', ' ', ' ', '0', '\0'};

    if (!c->display) return;
    ht1621_clear_seg(c->display);

    clamped = value;
    if (clamped < -99) clamped = -99;
    else if (clamped > 999) clamped = 999;

    negative = clamped < 0;
    magnitude = negative ? -clamped : clamped;
    whole = magnitude / 10;
    frac = magnitude % 10;

    if (negative) {
        text[3] = '-';
        if (whole < 10) text[4] = (char)('0' + whole);
        else {
            if (whole > 99) whole = 99;
            text[4] = (char)('0' + (whole / 10));
        }
    } else {
        if (whole > 99) whole = 99;
        text[3] = (char)('0' + (whole / 10));
        text[4] = (char)('0' + (whole % 10));
    }
    text[5] = (char)('0' + frac);
    ht1621_show_string(c->display, text);
    ht1621_show_dot(c->display, 1, true);
    ht1621_flush(c->display);
}

static void display_current(Controller *c) {
    c->showing_setpoint = false;
    if (c->sensor_fault) {
        display_sensor_error(c);
        return;
    }
    if (!c->have_sample) {
        if (c->display) {
            ht1621_show_string(c->display, "t1 --");
            ht1621_show_dot(c->display, 1, false);
            ht1621_flush(c->display);
        }
        return;
    }
    display_temperature(c, '1', c->current);
}

static void display_setpoint(Controller *c) {
    display_temperature(c, 't', c->setpoint);
}

static void display_menu(Controller *c) {
    const char *name;
    if (!c->display) return;
    name = (c->menu_item == 0) ? "LIGht" : "SoUnd";
    ht1621_show_string(c->display, name);
    ht1621_show_dot(c->display, 1, c->menu_item == 0 ? c->backlight : c->key_sound);
    ht1621_flush(c->display);
}

static void leave_menu(Controller *c) {
    c->in_menu = false;
    maybe_beep(c);
    display_current(c);
}

static void enter_menu(Controller *c) {
    c->in_menu = true;
    c->menu_item = 0;
    c->showing_setpoint = false;
    maybe_beep(c);
    touch_menu(c);
    display_menu(c);
}

static CtrlState evaluate_state(Controller *c) {
    if (c->sensor_fault) return CTRL_ERROR;
    if (!c->have_sample) return CTRL_IDLE;
    if (c->current > (c->setpoint + CONTROLLER_ERROR_DELTA)) c->overtemp = true;
    else if (c->overtemp && c->current <= (c->setpoint + CONTROLLER_ERROR_CLEAR_DELTA)) {
        c->overtemp = false;
    }
    if (c->overtemp) return CTRL_ERROR;
    if (c->current < c->setpoint) return CTRL_HEATING;
    return CTRL_IDLE;
}

static int heating_power(Controller *c, uint32_t dt_ms) {
#if !HEATER_CONTROL_ENABLED
    (void)c;
    (void)dt_ms;
    return 0;
#else
    return pid_update(&c->pid, c->setpoint, c->current, dt_ms);
#endif
}

static void update_outputs(Controller *c, CtrlState state) {
    bool error = state == CTRL_ERROR;
    int power = error ? 0 : c->heater_power;
    if (power < 0) power = 0;
    if (power > 1000) power = 1000;

    if (c->heater) {
        pwm_set_power(c->heater, power);
    } else if (c->green_led) {
        if (state == CTRL_HEATING) gpio_set(c->green_led);
        else gpio_reset(c->green_led);
    }

    if (c->red_led && !error) gpio_reset(c->red_led);
}

static void apply_state(Controller *c, CtrlState next) {
    CtrlState previous = c->state;
    c->state = next;

    if (next == CTRL_ERROR) {
        c->heater_power = 0;
        pid_reset(&c->pid);
        if (previous != CTRL_ERROR) {
            c->error_blink = 0;
            if (c->red_led) gpio_set(c->red_led);
        }
    } else if (previous == CTRL_ERROR) {
        c->last_pid_ms = rcc_ms();
        c->error_blink = 0;
    }
    update_outputs(c, next);
}

static CtrlState action_temp(Controller *c, const Event *e) {
    CtrlState next;
    if (e->slot != DS18X20_CONTROL_SLOT) return c->state;

    if (ds18x20_is_error((int16_t)e->value)) {
        c->heater_power = 0;
        c->have_sample = false;
        c->sensor_fault = true;
        c->overtemp = false;
        if (!c->in_menu && !c->showing_setpoint) display_sensor_error(c);
        return CTRL_ERROR;
    }

    c->have_sample = true;
    c->sensor_fault = false;
    c->current = e->value;
    if (!c->in_menu && !c->showing_setpoint) display_current(c);

    next = evaluate_state(c);
    if (next != CTRL_ERROR) {
        uint32_t now = rcc_ms();
        uint32_t dt;
        if (c->state == CTRL_ERROR) {
            pid_reset(&c->pid);
            c->heater_power = 0;
            c->last_pid_ms = now;
        }
        dt = now - c->last_pid_ms;
        if (dt == 0) dt = 1;
        c->last_pid_ms = now;
        c->heater_power = heating_power(c, dt);
    } else {
        c->heater_power = 0;
    }
    return next;
}

static CtrlState action_decrease(Controller *c, const Event *e) {
    (void)e;
    c->setpoint -= SETPOINT_STEP;
    if (c->setpoint < CONTROLLER_SETPOINT_MIN) c->setpoint = CONTROLLER_SETPOINT_MIN;
    c->showing_setpoint = true;
    c->setpoint_deadline = rcc_ms() + CONTROLLER_SETPOINT_DISPLAY_DURATION_MS;
    display_setpoint(c);
    pid_reset(&c->pid);
    c->heater_power = 0;
    c->last_pid_ms = rcc_ms();
    return evaluate_state(c);
}

static CtrlState action_increase(Controller *c, const Event *e) {
    (void)e;
    c->setpoint += SETPOINT_STEP;
    if (c->setpoint > CONTROLLER_SETPOINT_MAX) c->setpoint = CONTROLLER_SETPOINT_MAX;
    c->showing_setpoint = true;
    c->setpoint_deadline = rcc_ms() + CONTROLLER_SETPOINT_DISPLAY_DURATION_MS;
    display_setpoint(c);
    pid_reset(&c->pid);
    c->heater_power = 0;
    c->last_pid_ms = rcc_ms();
    return evaluate_state(c);
}

static CtrlState action_pid_tick(Controller *c, const Event *e) {
    (void)e;
    update_outputs(c, c->state);
    return c->state;
}

static CtrlState action_error_tick(Controller *c, const Event *e) {
    (void)e;
    if (c->red_led) {
        if (++c->error_blink >= 5) {
            c->error_blink = 0;
            gpio_toggle(c->red_led);
        }
    }
    return c->state;
}

static CtrlState action_beep(Controller *c, const Event *e) {
    if (c->key_sound && c->beep && e->value == 0) {
        beep_request(c->beep, BEEP_FREQUENCY_HZ, BEEP_DURATION_MS);
    }
    return c->state;
}

static CtrlState action_menu_toggle(Controller *c, const Event *e) {
    (void)e;
    arm_menu_lock(c);
    if (c->in_menu) leave_menu(c);
    else enter_menu(c);
    return c->state;
}

static CtrlState action_menu_prev(Controller *c, const Event *e) {
    (void)e;
    if (c->menu_item == 0) c->menu_item = (uint8_t)(MENU_ITEM_COUNT - 1u);
    else c->menu_item--;
    arm_menu_lock(c);
    maybe_beep(c);
    touch_menu(c);
    display_menu(c);
    return c->state;
}

static CtrlState action_menu_next(Controller *c, const Event *e) {
    (void)e;
    c->menu_item++;
    if (c->menu_item >= MENU_ITEM_COUNT) c->menu_item = 0;
    arm_menu_lock(c);
    maybe_beep(c);
    touch_menu(c);
    display_menu(c);
    return c->state;
}

static CtrlState action_menu_apply(Controller *c, const Event *e) {
    (void)e;
    if (c->menu_item == 0) {
        c->backlight = !c->backlight;
        apply_light(c);
    } else {
        c->key_sound = !c->key_sound;
    }
    arm_menu_lock(c);
    maybe_beep(c);
    touch_menu(c);
    display_menu(c);
    return c->state;
}

static const Transition transitions[] = {
        {EVT_TICK_100MS, CTRL_IDLE, 0, action_pid_tick, CTRL_IDLE},
        {EVT_TICK_100MS, CTRL_HEATING, 0, action_pid_tick, CTRL_HEATING},
        {EVT_TICK_100MS, CTRL_ERROR, 0, action_error_tick, CTRL_ERROR},

        {EVT_BUTTON_S4, CTRL_ANY, guard_menu_s4, action_menu_toggle, CTRL_COMPUTE},
        {EVT_BUTTON_S1, CTRL_ANY, guard_menu_combo, action_menu_toggle, CTRL_COMPUTE},
        {EVT_BUTTON_S1, CTRL_ANY, guard_menu_s1, action_menu_prev, CTRL_COMPUTE},
        {EVT_BUTTON_S2, CTRL_ANY, guard_menu_s2, action_menu_next, CTRL_COMPUTE},
        {EVT_BUTTON_S3, CTRL_ANY, guard_menu_s3, action_menu_apply, CTRL_COMPUTE},

        {EVT_TEMP_READY, CTRL_ANY, 0, action_temp, CTRL_COMPUTE},
        {EVT_BUTTON_S1, CTRL_ANY, guard_click_s1, action_decrease, CTRL_COMPUTE},
        {EVT_BUTTON_S1, CTRL_ANY, guard_held, action_decrease, CTRL_COMPUTE},
        {EVT_BUTTON_S2, CTRL_ANY, guard_click_s2, action_increase, CTRL_COMPUTE},
        {EVT_BUTTON_S2, CTRL_ANY, guard_held, action_increase, CTRL_COMPUTE},

        {EVT_BUTTON_S1, CTRL_ANY, 0, action_beep, CTRL_COMPUTE},
        {EVT_BUTTON_S2, CTRL_ANY, 0, action_beep, CTRL_COMPUTE},
        {EVT_BUTTON_S3, CTRL_ANY, 0, action_beep, CTRL_COMPUTE},
        {EVT_BUTTON_S4, CTRL_ANY, 0, action_beep, CTRL_COMPUTE},
};

void controller_bind(Controller *c, Ht1621 *display, Beep *beep, Pwm *heater,
                     Gpio *red_led, Gpio *light, Gpio *green_led) {
    c->setpoint = CONTROLLER_SETPOINT_DEFAULT;
    c->current = 0;
    c->have_sample = false;
    c->sensor_fault = false;
    c->overtemp = false;
    c->state = CTRL_IDLE;
    c->showing_setpoint = false;
    c->setpoint_deadline = 0;
    c->heater_power = 0;
    c->last_pid_ms = 0;
    c->s1_held = false;
    c->s2_held = false;
    c->s3_held = false;
    c->s4_held = false;
    c->error_blink = 0;
    c->in_menu = false;
    c->menu_item = 0;
    c->menu_deadline = 0;
    c->menu_lock_until = 0;
    c->backlight = MENU_LIGHT_DEFAULT;
    c->key_sound = MENU_SOUND_DEFAULT;
    pid_init(&c->pid,
             CONTROLLER_PID_KP, CONTROLLER_PID_KI, CONTROLLER_PID_KD,
             CONTROLLER_PID_OUT_MIN, CONTROLLER_PID_OUT_MAX,
             CONTROLLER_PID_INTEGR_MIN, CONTROLLER_PID_INTEGR_MAX,
             CONTROLLER_PID_SAMPLE_PERIOD_MS, 1);
    c->display = display;
    c->beep = beep;
    c->heater = heater;
    c->red_led = red_led;
    c->light = light;
    c->green_led = green_led;
}

void controller_init(Controller *c) {
    c->have_sample = false;
    c->sensor_fault = false;
    c->overtemp = false;
    c->current = 0;
    c->showing_setpoint = false;
    c->setpoint_deadline = 0;
    pid_reset(&c->pid);
    c->heater_power = 0;
    c->last_pid_ms = rcc_ms();
    c->in_menu = false;
    c->menu_item = 0;
    apply_light(c);
    apply_state(c, CTRL_IDLE);
    display_current(c);
}

void controller_process(Controller *c, const Event *e) {
    uint32_t i;
    if (e->type == EVT_BUTTON_S1) {
        if (e->value == 0) c->s1_held = false;
        else if (e->value == 1) c->s1_held = true;
    }
    if (e->type == EVT_BUTTON_S2) {
        if (e->value == 0) c->s2_held = false;
        else if (e->value == 1) c->s2_held = true;
    }
    if (e->type == EVT_BUTTON_S3) {
        if (e->value == 0) c->s3_held = false;
        else if (e->value == 1) c->s3_held = true;
    }
    if (e->type == EVT_BUTTON_S4) {
        if (e->value == 0) c->s4_held = false;
        else if (e->value == 1) c->s4_held = true;
    }

    for (i = 0; i < sizeof(transitions) / sizeof(transitions[0]); i++) {
        const Transition *t = &transitions[i];
        CtrlState next;
        if (t->signal != e->type && t->signal != EVT_ANY) continue;
        if (t->source != c->state && t->source != CTRL_ANY) continue;
        if (t->guard && !t->guard(c, e)) continue;
        if (t->to == CTRL_COMPUTE) {
            next = t->action(c, e);
        } else {
            next = t->to;
            if (t->action) t->action(c, e);
        }
        apply_state(c, next);
        return;
    }
}

void controller_poll(Controller *c) {
    if (c->in_menu && time_reached(rcc_ms(), c->menu_deadline)) leave_menu(c);
    if (c->in_menu || !c->showing_setpoint) return;
    if (time_reached(rcc_ms(), c->setpoint_deadline)) {
        display_current(c);
        apply_state(c, evaluate_state(c));
    }
}
