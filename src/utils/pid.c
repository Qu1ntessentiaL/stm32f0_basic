#include "pid.h"
#include "config.h"

static void clamp32(int32_t *v, int32_t lo, int32_t hi) {
    if (*v < lo) *v = lo;
    if (*v > hi) *v = hi;
}

static void clamp64(int64_t *v, int64_t lo, int64_t hi) {
    if (*v < lo) *v = lo;
    if (*v > hi) *v = hi;
}

static int32_t abs32(int32_t v) {
    return v < 0 ? -v : v;
}

void pid_init(Pid *p, int32_t kp, int32_t ki, int32_t kd,
              int32_t out_min, int32_t out_max,
              int32_t integr_min, int32_t integr_max,
              uint32_t sample_time_ms, int32_t deadband) {
    p->kp = kp;
    p->ki = ki;
    p->kd = kd;
    p->out_min = out_min;
    p->out_max = out_max;
    p->integr_min = integr_min;
    p->integr_max = integr_max;
    p->integral = 0;
    p->prev_error = 0;
    p->has_prev = false;
    p->sample_time_ms = sample_time_ms ? sample_time_ms : 1u;
    p->deadband = deadband >= 0 ? deadband : 0;
}

void pid_reset(Pid *p) {
    p->integral = 0;
    p->prev_error = 0;
    p->has_prev = false;
}

int32_t pid_update(Pid *p, int32_t setpoint_x10, int32_t measured_x10, uint32_t dt_ms) {
    int32_t error;
    int32_t base_dt;
    int64_t integral_inc;
    int32_t derivative = 0;
    int64_t p_term, i_term, d_term, sum, out;

    if (dt_ms == 0) dt_ms = p->sample_time_ms;
    if (dt_ms == 0) dt_ms = 1;

    error = setpoint_x10 - measured_x10;
    if (p->deadband > 0 && abs32(error) <= p->deadband) error = 0;

    base_dt = (int32_t)(p->sample_time_ms ? p->sample_time_ms : 1u);
    integral_inc = (int64_t)error * (int64_t)dt_ms;
    integral_inc /= base_dt;
    p->integral += (int32_t)integral_inc;
    clamp32(&p->integral, p->integr_min, p->integr_max);

    if (p->has_prev) {
        int64_t delta = (int64_t)(error - p->prev_error) * base_dt;
        derivative = (int32_t)(delta / (int64_t)dt_ms);
    } else {
        p->has_prev = true;
    }
    p->prev_error = error;

    p_term = (int64_t)p->kp * error;
    i_term = (int64_t)p->ki * p->integral;
    d_term = (int64_t)p->kd * derivative;
    sum = p_term + i_term + d_term;
    out = sum / CONTROLLER_PID_SCALE;
    clamp64(&out, p->out_min, p->out_max);
    return (int32_t)out;
}
