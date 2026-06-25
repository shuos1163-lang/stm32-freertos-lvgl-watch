#ifndef WATCH_TIME_H
#define WATCH_TIME_H

#include "watch_types.h"

bool WatchTime_IsLeapYear(uint16_t year);
uint8_t WatchTime_DaysInMonth(uint16_t year, uint8_t month);
bool WatchTime_IsValid(const WatchTime *time);

#endif
