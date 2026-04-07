#include "xc.h"
#include "myclock.h"

/* --------------------------------------------------------------------------
 * Clock initialization
 * -------------------------------------------------------------------------- */
void Clock_Init(ClockTime* clock)
{
    clock->hours = 0;
    clock->minutes = 0;
    clock->seconds = 0;
    clock->day = 1;
    clock->month = 1;
    clock->year = 2000;
}

/* --------------------------------------------------------------------------
 * Calendar helper functions
 * -------------------------------------------------------------------------- */
int GetDaysInMonth(int month, int year)
{
    (void)year;

    switch (month)
    {
        case 1:  return 31;
        case 2:  return 28;
        case 3:  return 31;
        case 4:  return 30;
        case 5:  return 31;
        case 6:  return 30;
        case 7:  return 31;
        case 8:  return 31;
        case 9:  return 30;
        case 10: return 31;
        case 11: return 30;
        case 12: return 31;
        default: return 30;
    }
}

/* --------------------------------------------------------------------------
 * Clock update functions
 * -------------------------------------------------------------------------- */
void Clock_Tick(ClockTime* clock)
{
    int maxDays;

    clock->seconds++;

    if (clock->seconds >= 60)
    {
        clock->seconds = 0;
        clock->minutes++;
    }

    if (clock->minutes >= 60)
    {
        clock->minutes = 0;
        clock->hours++;
    }

    if (clock->hours >= 24)
    {
        clock->hours = 0;
        clock->day++;
    }

    maxDays = GetDaysInMonth(clock->month, clock->year);

    if (clock->day > maxDays)
    {
        clock->day = 1;
        clock->month++;
    }

    if (clock->month > 12)
    {
        clock->month = 1;
        clock->year++;
    }
}