#pragma once

#include <guidexos/app.h>

static const uint32_t kPacManMaxEventsPerBatch = 16u;

// Dispatch the first event returned by the normal wait, then immediately drain
// any events already queued by the host. A bounded batch keeps simulation
// updates from being starved if a host continuously produces unrelated events.
template <typename PollEvent, typename Handler>
static uint32_t pacman_drain_event_batch(gx_app_context* ctx, gx_event* event,
                                         gx_result* pollResult, uint32_t maximumEvents,
                                         PollEvent pollEvent, Handler handler) {
    if (!ctx || !event || !pollResult) return 0u;

    uint32_t dispatched = 0u;
    while (*pollResult == GX_OK && dispatched < maximumEvents) {
        const bool continueBatch = handler(*event);
        ++dispatched;
        if (!continueBatch || dispatched >= maximumEvents) break;

        event->size = 0u;
        event->type = GX_EVENT_NONE;
        event->window = 0u;
        event->param1 = 0;
        event->param2 = 0;
        event->param3 = 0;
        event->param4 = 0;
        *pollResult = pollEvent(ctx, event, 0);
    }
    return dispatched;
}
