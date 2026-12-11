#include "event.h"

bool event_push(EventQueue *q, Event ev) {
    if (q->count >= EVENT_QUEUE_MAX_SIZE) {
        q->dropped++;
        return false;
    }
    q->items[q->head] = ev;
    q->head = (uint8_t)((q->head + 1u) % EVENT_QUEUE_MAX_SIZE);
    q->count++;
    return true;
}

bool event_pop(EventQueue *q, Event *out) {
    if (q->count == 0) {
        return false;
    }
    *out = q->items[q->tail];
    q->tail = (uint8_t)((q->tail + 1u) % EVENT_QUEUE_MAX_SIZE);
    q->count--;
    return true;
}

uint32_t event_dropped(const EventQueue *q) {
    return q->dropped;
}
