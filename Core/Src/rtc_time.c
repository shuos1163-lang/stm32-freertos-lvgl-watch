/*
 * rtc_time.c
 *
 *  Created on: 2026年4月25日
 *      Author: Administrator
 */
#include "main.h"
#include "rtc_time.h"
#include "watch_time.h"

extern RTC_HandleTypeDef hrtc;

void RTC_Get_CurrentTime(uint8_t *hour, uint8_t *min, uint8_t *sec)
{
    RTC_TimeTypeDef sTime;
    HAL_RTC_GetTime(&hrtc, &sTime, RTC_FORMAT_BIN);
    HAL_RTC_GetDate(&hrtc, (RTC_DateTypeDef*)0, RTC_FORMAT_BIN); // 必须读，否则时间不更新

    *hour = sTime.Hours;
    *min  = sTime.Minutes;
    *sec  = sTime.Seconds;
}

HAL_StatusTypeDef RTC_ReadWatchTime(WatchTime *time)
{
    RTC_TimeTypeDef rtc_time = {0};
    RTC_DateTypeDef rtc_date = {0};

    if (time == NULL)
    {
        return HAL_ERROR;
    }
    if (HAL_RTC_GetTime(&hrtc, &rtc_time, RTC_FORMAT_BIN) != HAL_OK ||
        HAL_RTC_GetDate(&hrtc, &rtc_date, RTC_FORMAT_BIN) != HAL_OK)
    {
        return HAL_ERROR;
    }

    time->year = (uint16_t)(2000U + rtc_date.Year);
    time->month = rtc_date.Month;
    time->day = rtc_date.Date;
    time->hour = rtc_time.Hours;
    time->minute = rtc_time.Minutes;
    time->second = rtc_time.Seconds;
    return WatchTime_IsValid(time) ? HAL_OK : HAL_ERROR;
}

static uint8_t RTC_CalculateWeekday(const WatchTime *time)
{
    uint16_t year = time->year;
    uint8_t month = time->month;
    uint8_t day = time->day;
    uint16_t value;

    if (month < 3U)
    {
        month = (uint8_t)(month + 12U);
        year--;
    }
    value = (uint16_t)(day + (13U * (month + 1U)) / 5U + year +
                       year / 4U - year / 100U + year / 400U);
    return (uint8_t)(((value + 5U) % 7U) + 1U);
}

HAL_StatusTypeDef RTC_SetWatchTime(const WatchTime *time)
{
    RTC_TimeTypeDef rtc_time = {0};
    RTC_DateTypeDef rtc_date = {0};

    if (!WatchTime_IsValid(time))
    {
        return HAL_ERROR;
    }

    rtc_time.Hours = time->hour;
    rtc_time.Minutes = time->minute;
    rtc_time.Seconds = time->second;
    rtc_time.DayLightSaving = RTC_DAYLIGHTSAVING_NONE;
    rtc_time.StoreOperation = RTC_STOREOPERATION_RESET;

    rtc_date.Year = (uint8_t)(time->year - 2000U);
    rtc_date.Month = time->month;
    rtc_date.Date = time->day;
    rtc_date.WeekDay = RTC_CalculateWeekday(time);

    if (HAL_RTC_SetDate(&hrtc, &rtc_date, RTC_FORMAT_BIN) != HAL_OK)
    {
        return HAL_ERROR;
    }
    return HAL_RTC_SetTime(&hrtc, &rtc_time, RTC_FORMAT_BIN);
}

