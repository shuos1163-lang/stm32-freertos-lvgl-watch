#ifndef WATCH_UI_H
#define WATCH_UI_H

#include "watch_types.h"

void WatchUi_Init(void);
void WatchUi_UpdateTime(const WatchTime *time);
void WatchUi_UpdateSystem(uint32_t uptime_seconds, uint32_t free_heap);

#endif
