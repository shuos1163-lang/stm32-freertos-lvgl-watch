#ifndef WATCH_TYPES_H
#define WATCH_TYPES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
} WatchTime;

typedef struct
{
    uint16_t x;
    uint16_t y;
    uint8_t pressed;
    uint8_t gesture;
} WatchTouchState;

#endif
