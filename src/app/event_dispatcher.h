#pragma once

#include "event.h"

struct App;

void dispatch_event(struct App *app, const Event *e);
