#include "lifepad/power.h"

#include <stddef.h>

void lp_power_key_init(lp_power_key_t *key)
{
    if (key != NULL) {
        *key = (lp_power_key_t){0};
    }
}

lp_power_key_event_t lp_power_key_update(lp_power_key_t *key, bool pressed, uint32_t now_ms)
{
    if (key == NULL) {
        return LP_POWER_KEY_NONE;
    }
    if (!key->armed) {
        key->armed = !pressed;
        return LP_POWER_KEY_NONE;
    }
    if (!key->down) {
        if (pressed) {
            key->down = true;
            key->shown = false;
            key->fired = false;
            key->down_at = now_ms;
        }
        return LP_POWER_KEY_NONE;
    }
    const uint32_t held = now_ms - key->down_at;
    if (pressed) {
        if (key->fired) {
            return LP_POWER_KEY_NONE;
        }
        if (held >= LP_POWER_HOLD_OFF_MS) {
            key->fired = true;
            return LP_POWER_KEY_HOLD_OFF;
        }
        if (!key->shown && held >= LP_POWER_HOLD_SHOW_MS) {
            key->shown = true;
            return LP_POWER_KEY_HOLD_SHOW;
        }
        return LP_POWER_KEY_NONE;
    }
    const bool shown = key->shown;
    const bool fired = key->fired;
    key->down = false;
    key->shown = false;
    key->fired = false;
    if (fired) {
        return LP_POWER_KEY_NONE;
    }
    if (shown) {
        return LP_POWER_KEY_HOLD_CANCEL;
    }
    /* A release before the show time: a press that never reached it is a tap unless it was a bounce. */
    return held >= LP_POWER_TAP_MIN_MS && held < LP_POWER_HOLD_SHOW_MS ? LP_POWER_KEY_TAP : LP_POWER_KEY_NONE;
}

uint8_t lp_power_key_progress(const lp_power_key_t *key, uint32_t now_ms)
{
    if (key == NULL || !key->down || !(key->shown || key->fired)) {
        return 0;
    }
    if (key->fired) {
        return 100;
    }
    const uint32_t held = now_ms - key->down_at;
    if (held <= LP_POWER_HOLD_SHOW_MS) {
        return 0;
    }
    const uint32_t span = LP_POWER_HOLD_OFF_MS - LP_POWER_HOLD_SHOW_MS;
    const uint32_t past = held - LP_POWER_HOLD_SHOW_MS;
    return past >= span ? 100 : (uint8_t)(past * 100u / span);
}
