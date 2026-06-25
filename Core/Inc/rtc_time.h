/*
 * rtc_time.h
 *
 *  Created on: 2026年4月25日
 *      Author: Administrator
 */

#ifndef INC_RTC_TIME_H_
#define INC_RTC_TIME_H_

#include "main.h"
#include "watch_types.h"

void RTC_Get_CurrentTime(uint8_t *hour, uint8_t *min, uint8_t *sec);
HAL_StatusTypeDef RTC_ReadWatchTime(WatchTime *time);
HAL_StatusTypeDef RTC_SetWatchTime(const WatchTime *time);

#endif /* INC_RTC_TIME_H_ */
