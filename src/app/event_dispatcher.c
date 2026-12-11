#include "event_dispatcher.h"
#include "app.h"

void dispatch_event(App *app, const Event *e) {
    if (app->ctrl) controller_process(app->ctrl, e);
}
