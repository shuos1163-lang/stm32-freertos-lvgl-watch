#ifndef WATCH_APP_H
#define WATCH_APP_H

#include <stdbool.h>
#include "FreeRTOS.h"
#include "semphr.h"
#include "watch_types.h"

bool WatchApp_Init(void);
void WatchApp_StartScheduler(void);
bool WatchApp_ReadTouchSnapshot(WatchTouchState *state);
SemaphoreHandle_t WatchApp_GetLcdMutex(void);
bool WatchApp_RequestTimeSet(const WatchTime *time);
void WatchApp_Log(const char *message);

#endif
