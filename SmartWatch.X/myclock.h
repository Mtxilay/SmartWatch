#ifndef MYCLOCK_H
#define MYCLOCK_H

#include <xc.h>

/* --------------------------------------------------------------------------
 * Clock data
 * -------------------------------------------------------------------------- */
typedef struct
{
    int seconds;
    int minutes;
    int hours;
    int day;
    int month;
    int year;
} ClockTime;

/* --------------------------------------------------------------------------
 * Clock functions
 * -------------------------------------------------------------------------- */
void Clock_Init(ClockTime* clock);
void Clock_Tick(ClockTime* clock);
int GetDaysInMonth(int month, int year);

#endif /* MYCLOCK_H */