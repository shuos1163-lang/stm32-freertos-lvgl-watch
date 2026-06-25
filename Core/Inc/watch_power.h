#ifndef WATCH_POWER_H
#define WATCH_POWER_H

#include <stdbool.h>

typedef struct
{
    bool screen_on;
    bool consume_next_touch;
} WatchPowerState;

void WatchPower_Init(WatchPowerState *state);
void WatchPower_OnTimeout(WatchPowerState *state);
bool WatchPower_OnTouch(WatchPowerState *state);

#endif
