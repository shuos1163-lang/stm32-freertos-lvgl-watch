#include "watch_time.h"

#include <stddef.h>

bool WatchTime_IsLeapYear(uint16_t year)
{
    return ((year % 4U) == 0U && (year % 100U) != 0U) || ((year % 400U) == 0U);
}

uint8_t WatchTime_DaysInMonth(uint16_t year, uint8_t month)
{
    static const uint8_t days[] = {31U, 28U, 31U, 30U, 31U, 30U,
                                   31U, 31U, 30U, 31U, 30U, 31U};

    if (month < 1U || month > 12U)
    {
        return 0U;
    }

    if (month == 2U && WatchTime_IsLeapYear(year))
    {
        return 29U;
    }
    return days[month - 1U];
}

bool WatchTime_IsValid(const WatchTime *time)
{
    uint8_t max_day;

    if (time == NULL || time->year < 2000U || time->year > 2099U)
    {
        return false;
    }

    max_day = WatchTime_DaysInMonth(time->year, time->month);
    return max_day != 0U && time->day >= 1U && time->day <= max_day &&
           time->hour <= 23U && time->minute <= 59U && time->second <= 59U;
}
