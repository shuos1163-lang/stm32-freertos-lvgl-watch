#include "watch_power.h"

void WatchPower_Init(WatchPowerState *state)
{
    state->screen_on = true;
    state->consume_next_touch = false;
}

void WatchPower_OnTimeout(WatchPowerState *state)
{
    state->screen_on = false;
    state->consume_next_touch = true;
}

bool WatchPower_OnTouch(WatchPowerState *state)
{
    if (!state->screen_on)
    {
        state->screen_on = true;
        state->consume_next_touch = false;
        return false;
    }
    return true;
}
