#include "watch_ui.h"

#include <stdio.h>

#include "lvgl.h"
#include "watch_app.h"
#include "watch_time.h"

static lv_obj_t *home_screen;
static lv_obj_t *system_screen;
static lv_obj_t *settings_screen;
static lv_obj_t *time_label;
static lv_obj_t *date_label;
static lv_obj_t *system_label;
static lv_obj_t *hour_spinbox;
static lv_obj_t *minute_spinbox;
static lv_obj_t *status_label;
static WatchTime latest_time = {2026U, 1U, 1U, 0U, 0U, 0U};

static void WatchUi_AdjustHour(lv_event_t *event)
{
    int32_t value = lv_spinbox_get_value(hour_spinbox);
    int32_t delta = (int32_t)(intptr_t)lv_event_get_user_data(event);
    value = (value + delta + 24) % 24;
    lv_spinbox_set_value(hour_spinbox, value);
}

static void WatchUi_AdjustMinute(lv_event_t *event)
{
    int32_t value = lv_spinbox_get_value(minute_spinbox);
    int32_t delta = (int32_t)(intptr_t)lv_event_get_user_data(event);
    value = (value + delta + 60) % 60;
    lv_spinbox_set_value(minute_spinbox, value);
}

static void WatchUi_CreateAdjustButton(lv_obj_t *parent, const char *text, lv_coord_t x,
                                       lv_coord_t y, lv_event_cb_t callback, int32_t delta)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(button);
    lv_obj_set_size(button, 42, 34);
    lv_obj_align(button, LV_ALIGN_CENTER, x, y);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, (void *)(intptr_t)delta);
}

static void WatchUi_LoadRelative(int8_t direction)
{
    lv_obj_t *active = lv_scr_act();

    if (direction > 0)
    {
        lv_scr_load(active == home_screen ? system_screen :
                    active == system_screen ? settings_screen : home_screen);
    }
    else
    {
        lv_scr_load(active == home_screen ? settings_screen :
                    active == settings_screen ? system_screen : home_screen);
    }
}

static void WatchUi_GestureHandler(lv_event_t *event)
{
    lv_dir_t direction = lv_indev_get_gesture_dir(lv_indev_get_act());
    (void)event;

    if (direction == LV_DIR_LEFT)
    {
        WatchUi_LoadRelative(1);
    }
    else if (direction == LV_DIR_RIGHT)
    {
        WatchUi_LoadRelative(-1);
    }
}

static void WatchUi_SaveTime(lv_event_t *event)
{
    WatchTime requested = latest_time;
    (void)event;

    requested.hour = (uint8_t)lv_spinbox_get_value(hour_spinbox);
    requested.minute = (uint8_t)lv_spinbox_get_value(minute_spinbox);
    requested.second = 0U;

    if (!WatchTime_IsValid(&requested))
    {
        lv_label_set_text(status_label, "Invalid time");
    }
    else if (!WatchApp_RequestTimeSet(&requested))
    {
        lv_label_set_text(status_label, "Queue busy");
    }
    else
    {
        lv_label_set_text(status_label, "RTC update sent");
    }
}

static lv_obj_t *WatchUi_CreateTitle(lv_obj_t *screen, const char *text)
{
    lv_obj_t *label = lv_label_create(screen);
    lv_label_set_text(label, text);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 28);
    return label;
}

void WatchUi_Init(void)
{
    lv_obj_t *save_button;
    lv_obj_t *save_label;

    home_screen = lv_scr_act();
    system_screen = lv_obj_create(NULL);
    settings_screen = lv_obj_create(NULL);

    WatchUi_CreateTitle(home_screen, "SMART WATCH");
    time_label = lv_label_create(home_screen);
    lv_obj_set_style_text_font(time_label, &lv_font_montserrat_32, 0);
    lv_obj_align(time_label, LV_ALIGN_CENTER, 0, -5);
    date_label = lv_label_create(home_screen);
    lv_obj_align(date_label, LV_ALIGN_CENTER, 0, 35);

    WatchUi_CreateTitle(system_screen, "FreeRTOS STATUS");
    system_label = lv_label_create(system_screen);
    lv_label_set_text(system_label, "Tasks: 5\nUptime: 0 s\nHeap: --");
    lv_obj_center(system_label);

    WatchUi_CreateTitle(settings_screen, "TIME CALIBRATION");
    hour_spinbox = lv_spinbox_create(settings_screen);
    lv_spinbox_set_range(hour_spinbox, 0, 23);
    lv_spinbox_set_digit_format(hour_spinbox, 2, 0);
    lv_obj_align(hour_spinbox, LV_ALIGN_CENTER, -45, -20);

    minute_spinbox = lv_spinbox_create(settings_screen);
    lv_spinbox_set_range(minute_spinbox, 0, 59);
    lv_spinbox_set_digit_format(minute_spinbox, 2, 0);
    lv_obj_align(minute_spinbox, LV_ALIGN_CENTER, 45, -20);

    WatchUi_CreateAdjustButton(settings_screen, "-", -45, 18, WatchUi_AdjustHour, -1);
    WatchUi_CreateAdjustButton(settings_screen, "+", -45, -58, WatchUi_AdjustHour, 1);
    WatchUi_CreateAdjustButton(settings_screen, "-", 45, 18, WatchUi_AdjustMinute, -1);
    WatchUi_CreateAdjustButton(settings_screen, "+", 45, -58, WatchUi_AdjustMinute, 1);

    save_button = lv_btn_create(settings_screen);
    lv_obj_set_size(save_button, 100, 42);
    lv_obj_align(save_button, LV_ALIGN_CENTER, 0, 65);
    lv_obj_add_event_cb(save_button, WatchUi_SaveTime, LV_EVENT_CLICKED, NULL);
    save_label = lv_label_create(save_button);
    lv_label_set_text(save_label, "SAVE RTC");
    lv_obj_center(save_label);

    status_label = lv_label_create(settings_screen);
    lv_obj_align(status_label, LV_ALIGN_BOTTOM_MID, 0, -12);

    lv_obj_add_event_cb(home_screen, WatchUi_GestureHandler, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(system_screen, WatchUi_GestureHandler, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(settings_screen, WatchUi_GestureHandler, LV_EVENT_GESTURE, NULL);
    WatchUi_UpdateTime(&latest_time);
}

void WatchUi_UpdateTime(const WatchTime *time)
{
    latest_time = *time;
    lv_label_set_text_fmt(time_label, "%02u:%02u:%02u",
                          time->hour, time->minute, time->second);
    lv_label_set_text_fmt(date_label, "%04u-%02u-%02u",
                          time->year, time->month, time->day);
    if (lv_scr_act() != settings_screen)
    {
        lv_spinbox_set_value(hour_spinbox, time->hour);
        lv_spinbox_set_value(minute_spinbox, time->minute);
    }
}

void WatchUi_UpdateSystem(uint32_t uptime_seconds, uint32_t free_heap)
{
    lv_label_set_text_fmt(system_label, "Tasks: 5\nUptime: %lu s\nHeap: %lu B",
                          (unsigned long)uptime_seconds, (unsigned long)free_heap);
}
