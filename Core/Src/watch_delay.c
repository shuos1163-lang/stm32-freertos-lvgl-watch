#include "watch_delay.h"

#include "FreeRTOS.h"
#include "task.h"
#include "stm32f4xx_hal.h"

void Watch_DelayMs(uint32_t milliseconds)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        vTaskDelay(pdMS_TO_TICKS(milliseconds));
    }
    else
    {
        uint32_t start_tick = HAL_GetTick();
        while ((HAL_GetTick() - start_tick) < milliseconds)
        {
            /* 调度器启动前仅用于 LCD/触控硬件复位。 */
        }
    }
}
