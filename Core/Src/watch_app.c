#include "watch_app.h"

#include <string.h>

#include "event_groups.h"
#include "lcd_gc9a01.h"
#include "lv_port_disp.h"
#include "lv_port_indev.h"
#include "lvgl.h"
#include "queue.h"
#include "rtc_time.h"
#include "stm32f4xx_hal.h"
#include "task.h"
#include "timers.h"
#include "watch_power.h"
#include "watch_time.h"
#include "watch_ui.h"
#include "cst816d.h"

#define WATCH_PRIORITY_GUI       4U
#define WATCH_PRIORITY_TOUCH     2U
#define WATCH_PRIORITY_RTC       2U
#define WATCH_PRIORITY_SYSTEM    2U
#define WATCH_PRIORITY_LOG       1U

#define WATCH_EVENT_TOUCH_ACTIVE (1U << 0)
#define WATCH_EVENT_SCREEN_ON    (1U << 1)
#define WATCH_EVENT_TIME_UPDATED (1U << 2)
#define WATCH_NOTIFY_SCREEN_OFF  (1UL << 0)
#define WATCH_NOTIFY_SCREEN_WAKE (1UL << 1)
#define WATCH_SCREEN_TIMEOUT_MS  30000U

typedef struct
{
    char text[64];
} WatchLogMessage;

extern UART_HandleTypeDef huart2;

static QueueHandle_t rtc_time_queue;
static QueueHandle_t rtc_set_queue;
static QueueHandle_t touch_queue;
static QueueHandle_t log_queue;
static EventGroupHandle_t watch_events;
static SemaphoreHandle_t lcd_mutex;
static SemaphoreHandle_t log_mutex;
static TimerHandle_t rtc_sample_timer;
static TimerHandle_t screen_off_timer;
static TaskHandle_t gui_task_handle;
static TaskHandle_t rtc_task_handle;
static TaskHandle_t system_task_handle;

static void GuiTask(void *argument);
static void TouchTask(void *argument);
static void RtcTask(void *argument);
static void SystemTask(void *argument);
static void HardwareLogTask(void *argument);
static void RtcSampleTimerCallback(TimerHandle_t timer);
static void ScreenOffTimerCallback(TimerHandle_t timer);

static bool WatchApp_CreateObjects(void)
{
    rtc_time_queue = xQueueCreate(1U, sizeof(WatchTime));
    rtc_set_queue = xQueueCreate(2U, sizeof(WatchTime));
    touch_queue = xQueueCreate(1U, sizeof(WatchTouchState));
    log_queue = xQueueCreate(8U, sizeof(WatchLogMessage));
    watch_events = xEventGroupCreate();
    lcd_mutex = xSemaphoreCreateMutex();
    log_mutex = xSemaphoreCreateMutex();
    rtc_sample_timer = xTimerCreate("RtcSample", pdMS_TO_TICKS(1000U),
                                    pdTRUE, NULL, RtcSampleTimerCallback);
    screen_off_timer = xTimerCreate("ScreenOff", pdMS_TO_TICKS(WATCH_SCREEN_TIMEOUT_MS),
                                    pdFALSE, NULL, ScreenOffTimerCallback);

    return rtc_time_queue != NULL && rtc_set_queue != NULL && touch_queue != NULL &&
           log_queue != NULL && watch_events != NULL && lcd_mutex != NULL &&
           log_mutex != NULL && rtc_sample_timer != NULL && screen_off_timer != NULL;
}

static bool WatchApp_CreateTasks(void)
{
    return xTaskCreate(GuiTask, "GUI", 768U, NULL, WATCH_PRIORITY_GUI, &gui_task_handle) == pdPASS &&
           xTaskCreate(TouchTask, "Touch", 256U, NULL, WATCH_PRIORITY_TOUCH, NULL) == pdPASS &&
           xTaskCreate(RtcTask, "RTC", 256U, NULL, WATCH_PRIORITY_RTC, &rtc_task_handle) == pdPASS &&
           xTaskCreate(SystemTask, "System", 256U, NULL, WATCH_PRIORITY_SYSTEM,
                       &system_task_handle) == pdPASS &&
           xTaskCreate(HardwareLogTask, "HWLog", 256U, NULL, WATCH_PRIORITY_LOG, NULL) == pdPASS;
}

bool WatchApp_Init(void)
{
    WatchTouchState released = {0};

    if (!WatchApp_CreateObjects())
    {
        return false;
    }
    xQueueOverwrite(touch_queue, &released);
    if (CST816D_Init() != 0U)
    {
        WatchApp_Log("CST816D init failed");
    }
    return WatchApp_CreateTasks();
}

void WatchApp_StartScheduler(void)
{
    vTaskStartScheduler();
}

SemaphoreHandle_t WatchApp_GetLcdMutex(void)
{
    return lcd_mutex;
}

bool WatchApp_ReadTouchSnapshot(WatchTouchState *state)
{
    return state != NULL && xQueuePeek(touch_queue, state, 0U) == pdPASS;
}

bool WatchApp_RequestTimeSet(const WatchTime *time)
{
    if (!WatchTime_IsValid(time) || xQueueSend(rtc_set_queue, time, 0U) != pdPASS)
    {
        return false;
    }
    if (rtc_task_handle != NULL)
    {
        xTaskNotifyGive(rtc_task_handle);
    }
    return true;
}

void WatchApp_Log(const char *message)
{
    WatchLogMessage item = {{0}};

    if (log_queue == NULL || message == NULL)
    {
        return;
    }
    strncpy(item.text, message, sizeof(item.text) - 1U);
    (void)xQueueSend(log_queue, &item, 0U);
}

static void GuiTask(void *argument)
{
    WatchTime time;
    TickType_t last_system_update = 0U;
    (void)argument;

    lv_init();
    lv_port_disp_init();
    lv_port_indev_init();
    WatchUi_Init();
    WatchApp_Log("GuiTask started");
    xTimerStart(screen_off_timer, 0U);

    for (;;)
    {
        if (xQueueReceive(rtc_time_queue, &time, 0U) == pdPASS)
        {
            WatchUi_UpdateTime(&time);
        }
        if ((xTaskGetTickCount() - last_system_update) >= pdMS_TO_TICKS(1000U))
        {
            last_system_update = xTaskGetTickCount();
            WatchUi_UpdateSystem((uint32_t)(last_system_update / configTICK_RATE_HZ),
                                 (uint32_t)xPortGetFreeHeapSize());
        }
        lv_timer_handler();
        (void)ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20U));
    }
}

static void TouchTask(void *argument)
{
    WatchTouchState snapshot = {0};
    CST816D_Touch_t raw = {0};
    TickType_t last_wake = xTaskGetTickCount();
    uint8_t stable_pressed = 0U;
    uint8_t candidate_count = 0U;
    uint8_t suppress_until_release = 0U;
    (void)argument;

    WatchApp_Log("TouchTask started");
    for (;;)
    {
        uint8_t pressed = CST816D_ReadTouch(&raw) != 0U &&
                          raw.x < 240U && raw.y < 240U;
        if (suppress_until_release != 0U)
        {
            stable_pressed = 0U;
            candidate_count = 0U;
            if (pressed == 0U)
            {
                suppress_until_release = 0U;
            }
        }
        else
        {
            if (pressed == stable_pressed)
            {
                candidate_count = 0U;
            }
            else if (++candidate_count >= 2U)
            {
                stable_pressed = pressed;
                candidate_count = 0U;
                if (stable_pressed != 0U)
                {
                    if ((xEventGroupGetBits(watch_events) & WATCH_EVENT_SCREEN_ON) == 0U)
                    {
                        xTaskNotify(system_task_handle, WATCH_NOTIFY_SCREEN_WAKE, eSetBits);
                        stable_pressed = 0U;
                        suppress_until_release = 1U;
                    }
                    else
                    {
                        xEventGroupSetBits(watch_events, WATCH_EVENT_TOUCH_ACTIVE);
                        xTimerReset(screen_off_timer, 0U);
                        xTaskNotifyGive(gui_task_handle);
                    }
                }
            }
        }

        snapshot.x = raw.x;
        snapshot.y = raw.y;
        snapshot.gesture = raw.gesture;
        snapshot.pressed = stable_pressed;
        xQueueOverwrite(touch_queue, &snapshot);
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(20U));
    }
}

static void RtcTask(void *argument)
{
    WatchTime time;
    WatchTime requested;
    (void)argument;

    WatchApp_Log("RtcTask started");
    xTimerStart(rtc_sample_timer, 0U);
    xTaskNotifyGive(rtc_task_handle);
    for (;;)
    {
        (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        while (xQueueReceive(rtc_set_queue, &requested, 0U) == pdPASS)
        {
            if (RTC_SetWatchTime(&requested) == HAL_OK)
            {
                WatchApp_Log("RTC calibrated");
            }
            else
            {
                WatchApp_Log("RTC calibration failed");
            }
        }
        if (RTC_ReadWatchTime(&time) == HAL_OK)
        {
            xQueueOverwrite(rtc_time_queue, &time);
            xEventGroupSetBits(watch_events, WATCH_EVENT_TIME_UPDATED);
            xTaskNotifyGive(gui_task_handle);
        }
    }
}

static void SystemTask(void *argument)
{
    uint32_t notification;
    WatchPowerState power;
    (void)argument;

    WatchPower_Init(&power);
    LCD_BacklightOn();
    xEventGroupSetBits(watch_events, WATCH_EVENT_SCREEN_ON);
    WatchApp_Log("SystemTask started");

    for (;;)
    {
        xTaskNotifyWait(0U, UINT32_MAX, &notification, portMAX_DELAY);
        if ((notification & WATCH_NOTIFY_SCREEN_OFF) != 0U)
        {
            WatchPower_OnTimeout(&power);
            LCD_BacklightOff();
            xEventGroupClearBits(watch_events, WATCH_EVENT_SCREEN_ON);
            WatchApp_Log("Screen off");
        }
        if ((notification & WATCH_NOTIFY_SCREEN_WAKE) != 0U)
        {
            (void)WatchPower_OnTouch(&power);
            LCD_BacklightOn();
            xEventGroupSetBits(watch_events, WATCH_EVENT_SCREEN_ON);
            xTimerReset(screen_off_timer, 0U);
            WatchApp_Log("Screen wake");
        }
    }
}

static void HardwareLogTask(void *argument)
{
    static const uint8_t newline[] = "\r\n";
    WatchLogMessage message;
    (void)argument;

    for (;;)
    {
        if (xQueueReceive(log_queue, &message, portMAX_DELAY) == pdPASS)
        {
            xSemaphoreTake(log_mutex, portMAX_DELAY);
            HAL_UART_Transmit(&huart2, (uint8_t *)message.text,
                              (uint16_t)strlen(message.text), 100U);
            HAL_UART_Transmit(&huart2, (uint8_t *)newline, sizeof(newline) - 1U, 100U);
            xSemaphoreGive(log_mutex);
        }
    }
}

static void ScreenOffTimerCallback(TimerHandle_t timer)
{
    (void)timer;
    xTaskNotify(system_task_handle, WATCH_NOTIFY_SCREEN_OFF, eSetBits);
}

static void RtcSampleTimerCallback(TimerHandle_t timer)
{
    (void)timer;
    if (rtc_task_handle != NULL)
    {
        xTaskNotifyGive(rtc_task_handle);
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *task_name)
{
    (void)task;
    (void)task_name;
    LCD_BacklightOff();
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}

void vApplicationMallocFailedHook(void)
{
    LCD_BacklightOff();
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}
