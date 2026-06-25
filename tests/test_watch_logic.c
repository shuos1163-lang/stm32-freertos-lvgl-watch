#include <assert.h>
#include <stdio.h>

#include "watch_power.h"
#include "watch_time.h"

int main(void)
{
    WatchPowerState power;

    assert(WatchTime_IsValid(&(WatchTime){2026, 6, 4, 12, 30, 59}));
    assert(!WatchTime_IsValid(&(WatchTime){2025, 2, 29, 12, 0, 0}));
    assert(WatchTime_IsValid(&(WatchTime){2024, 2, 29, 23, 59, 59}));
    assert(!WatchTime_IsValid(&(WatchTime){2026, 13, 1, 0, 0, 0}));
    assert(!WatchTime_IsValid(&(WatchTime){2026, 6, 4, 24, 0, 0}));

    WatchPower_Init(&power);
    assert(power.screen_on);
    WatchPower_OnTimeout(&power);
    assert(!power.screen_on);
    assert(!WatchPower_OnTouch(&power));
    assert(power.screen_on);
    assert(WatchPower_OnTouch(&power));

    puts("watch logic tests passed");
    return 0;
}
