#pragma once

#include "config.h"

typedef enum {
    EVT_NONE = 0,
    EVT_BUTTON_S1,
    EVT_BUTTON_S2,
    EVT_BUTTON_S3,
    EVT_BUTTON_S4,
    EVT_TEMP_READY,
    EVT_TICK_100MS,
    EVT_DISPLAY_TIMEOUT,
    EVT_ANY
} EventType;

typedef struct {
    EventType type;
    int value;
    uint8_t slot;
} Event;

typedef struct {
    Event items[EVENT_QUEUE_MAX_SIZE];
    uint8_t head;
    uint8_t tail;
    uint8_t count;
    uint32_t dropped;
} EventQueue;

bool event_push(EventQueue *q, Event ev);
bool event_pop(EventQueue *q, Event *out);
uint32_t event_dropped(const EventQueue *q);
