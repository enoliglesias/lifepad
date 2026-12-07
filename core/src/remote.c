#include "lifepad/remote.h"

#include <stddef.h>

void lp_remote_tracker_init(lp_remote_tracker_t *tracker)
{
    if (tracker == NULL) {
        return;
    }
    *tracker = (lp_remote_tracker_t){0};
}

bool lp_remote_take(lp_remote_tracker_t *tracker, uint32_t presses, uint32_t now_ms)
{
    if (tracker == NULL) {
        return false;
    }
    /* Presses counted before the UI started, such as the reconnection after a restart, never act. */
    const bool moved = tracker->seen && presses != tracker->presses;
    tracker->seen = true;
    tracker->presses = presses;
    if (!moved || (tracker->accepted && now_ms - tracker->accepted_ms < LP_REMOTE_GUARD_MS)) {
        return false;
    }
    tracker->accepted = true;
    tracker->accepted_ms = now_ms;
    return true;
}
