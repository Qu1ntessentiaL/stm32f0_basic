#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int32_t kp;
    int32_t ki;
    int32_t kd;
    int32_t out_min;
    int32_t out_max;
    int32_t integr_min;
    int32_t integr_max;
    int32_t integral;
    int32_t prev_error;
    bool has_prev;
    uint32_t sample_time_ms;
    int32_t deadband;
} Pid;

void pid_init(Pid *p, int32_t kp, int32_t ki, int32_t kd,
              int32_t out_min, int32_t out_max,
              int32_t integr_min, int32_t integr_max,
              uint32_t sample_time_ms, int32_t deadband);
void pid_reset(Pid *p);
int32_t pid_update(Pid *p, int32_t setpoint_x10, int32_t measured_x10, uint32_t dt_ms);
