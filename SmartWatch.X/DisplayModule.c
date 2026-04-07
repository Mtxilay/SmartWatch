/*
 * File:   DisplayModule.c
 * Author: mtxil
 *
 * Created on March 10, 2026, 12:51 PM
 */

#include "xc.h"
#include "DisplayModule.h"
#include "oledDriver/oledC_colors.h"

/* --------------------------------------------------------------------------
 * Types
 * -------------------------------------------------------------------------- */
typedef struct
{
    uint8_t x;
    uint8_t y;
} Point;

/* --------------------------------------------------------------------------
 * Analog clock constants
 * -------------------------------------------------------------------------- */
#define CLOCK_CENTER_X 48
#define CLOCK_CENTER_Y 48

static const uint8_t OLED_DIM_WIDTH = 0x5F;
static const uint8_t OLED_DIM_HEIGHT = 0x5F;

const Point clockPoints[60] =
{
    {48,10}, {52,10}, {56,11}, {60,12}, {63,14},
    {67,15}, {70,18}, {73,20}, {76,23}, {79,26},
    {81,29}, {83,33}, {84,36}, {85,40}, {86,44},
    {86,48}, {86,52}, {85,56}, {84,60}, {83,63},
    {81,67}, {79,70}, {76,73}, {73,76}, {70,78},
    {67,81}, {63,82}, {60,84}, {56,85}, {52,86},
    {48,86}, {44,86}, {40,85}, {36,84}, {33,82},
    {29,81}, {26,78}, {23,76}, {20,73}, {17,70},
    {15,67}, {13,63}, {12,60}, {11,56}, {10,52},
    {10,48}, {10,44}, {11,40}, {12,36}, {13,33},
    {15,29}, {17,26}, {20,23}, {23,20}, {26,18},
    {29,15}, {33,14}, {36,12}, {40,11}, {44,10}
};

/* --------------------------------------------------------------------------
 * Display state
 * -------------------------------------------------------------------------- */
static uint16_t gBackgroundColor = 0x0000;
static uint16_t gTextColor = 0xFFFF;

/* --------------------------------------------------------------------------
 * Analog clock state
 * -------------------------------------------------------------------------- */
static uint8_t gAnalogInitialized = 0;
static uint8_t gPrevHourX = 0;
static uint8_t gPrevHourY = 0;
static uint8_t gPrevMinuteX = 0;
static uint8_t gPrevMinuteY = 0;
static uint8_t gPrevSecondX = 0;
static uint8_t gPrevSecondY = 0;

/* --------------------------------------------------------------------------
 * Menu helper functions
 * -------------------------------------------------------------------------- */
static uint8_t GetMenuItemY(MenuItem item)
{
    switch (item)
    {
        case MENU_ITEM_SET_TIME:       return 5;
        case MENU_ITEM_SET_DATE:       return 20;
        case MENU_ITEM_SET_ALARM:      return 35;
        case MENU_ITEM_ANALOG_DIGITAL: return 50;
        case MENU_ITEM_24H:            return 65;
        case MENU_ITEM_THEME:          return 80;
        default:                       return 5;
    }
}

static uint8_t GetMenuItemX(MenuItem item)
{
    switch (item)
    {
        case MENU_ITEM_SET_TIME:       return 60;
        case MENU_ITEM_SET_DATE:       return 60;
        case MENU_ITEM_SET_ALARM:      return 70;
        case MENU_ITEM_ANALOG_DIGITAL: return 96;
        case MENU_ITEM_24H:            return 50;
        case MENU_ITEM_THEME:          return 40;
        default:                       return 5;
    }
}

static const char* GetMenuItemText(MenuItem item)
{
    switch (item)
    {
        case MENU_ITEM_SET_TIME:       return "SET TIME";
        case MENU_ITEM_SET_DATE:       return "SET DATE";
        case MENU_ITEM_SET_ALARM:      return "SET ALARM";
        case MENU_ITEM_ANALOG_DIGITAL: return "ANALOG/DIGITAL";
        case MENU_ITEM_24H:            return "24H/12H";
        case MENU_ITEM_THEME:          return "THEME";
        default:                       return "";
    }
}

/* --------------------------------------------------------------------------
 * Display initialization and theme functions
 * -------------------------------------------------------------------------- */
void SetDisplayColor(uint16_t backgroundColor)
{
    gBackgroundColor = backgroundColor;

    if (backgroundColor == OLEDC_COLOR_BLACK)
        gTextColor = OLEDC_COLOR_WHITE;
    else
        gTextColor = OLEDC_COLOR_BLACK;

    oledC_setBackground(gBackgroundColor);
}

uint16_t GetDisplayColor(void)
{
    return gBackgroundColor;
}

void DisplayInit(void)
{
    oledC_setBackground(gBackgroundColor);
    oledC_clearScreen();
    oledC_sendCommand(OLEDC_CMD_SET_DISPLAY_MODE_ON, 0, 0);
}

/* --------------------------------------------------------------------------
 * Menu drawing functions
 * -------------------------------------------------------------------------- */
void UpdateMenuSelection(MenuItem prevSelection, MenuItem newSelection)
{
    uint8_t prevY = GetMenuItemY(prevSelection);
    uint8_t newY  = GetMenuItemY(newSelection);

    uint8_t prevX = GetMenuItemX(prevSelection);
    uint8_t newX  = GetMenuItemX(newSelection);

    const char* prevText = GetMenuItemText(prevSelection);
    const char* newText  = GetMenuItemText(newSelection);

    if (prevSelection != newSelection)
    {
        oledC_DrawRectangle(5, prevY, prevX, prevY + 12, gBackgroundColor);
        oledC_DrawString(8, prevY + 2, 1, 1, (uint8_t*)prevText, gTextColor);
    }

    oledC_DrawRectangle(5, newY, newX, newY + 12, gTextColor);
    oledC_DrawString(8, newY + 2, 1, 1, (uint8_t*)newText, gBackgroundColor);
}

void DrawMenuItem(uint8_t y, const char* text, uint8_t selected)
{
    uint8_t rightX = 60;

    if (text == GetMenuItemText(MENU_ITEM_SET_TIME))
        rightX = GetMenuItemX(MENU_ITEM_SET_TIME);
    else if (text == GetMenuItemText(MENU_ITEM_SET_DATE))
        rightX = GetMenuItemX(MENU_ITEM_SET_DATE);
    else if (text == GetMenuItemText(MENU_ITEM_SET_ALARM))
        rightX = GetMenuItemX(MENU_ITEM_SET_ALARM);
    else if (text == GetMenuItemText(MENU_ITEM_ANALOG_DIGITAL))
        rightX = GetMenuItemX(MENU_ITEM_ANALOG_DIGITAL);
    else if (text == GetMenuItemText(MENU_ITEM_24H))
        rightX = GetMenuItemX(MENU_ITEM_24H);
    else if (text == GetMenuItemText(MENU_ITEM_THEME))
        rightX = GetMenuItemX(MENU_ITEM_THEME);

    if (selected == 0)
    {
        oledC_DrawRectangle(5, y, rightX, y + 12, gBackgroundColor);
        oledC_DrawString(8, y + 2, 1, 1, (uint8_t*)text, gTextColor);
    }
    else
    {
        oledC_DrawRectangle(5, y, rightX, y + 12, gTextColor);
        oledC_DrawString(8, y + 2, 1, 1, (uint8_t*)text, gBackgroundColor);
    }
}

void DrawMenu(MenuItem selection)
{
    DrawMenuItem(5,  "SET TIME",       selection == MENU_ITEM_SET_TIME);
    DrawMenuItem(20, "SET DATE",       selection == MENU_ITEM_SET_DATE);
    DrawMenuItem(35, "SET ALARM",      selection == MENU_ITEM_SET_ALARM);
    DrawMenuItem(50, "ANALOG/DIGITAL", selection == MENU_ITEM_ANALOG_DIGITAL);
    DrawMenuItem(65, "24H/12H",        selection == MENU_ITEM_24H);
    DrawMenuItem(80, "THEME",          selection == MENU_ITEM_THEME);
}

/* --------------------------------------------------------------------------
 * Digital clock display functions
 * -------------------------------------------------------------------------- */
void UpdateDigitalClockDisplay(ClockTime* currentClock, ClockTime* prevClock, int hourMode)
{
    char currentTimeString[20];
    char prevTimeString[20];
    char currentDateString[20];
    char prevDateString[20];

    int displayCurrentHour = currentClock->hours;
    int displayPrevHour = prevClock->hours;

    const char* currentAmPm = "";
    const char* prevAmPm = "";

    if (hourMode == 1)
    {
        currentAmPm = (currentClock->hours >= 12) ? "PM" : "AM";
        prevAmPm    = (prevClock->hours >= 12) ? "PM" : "AM";

        if (displayCurrentHour == 0)
            displayCurrentHour = 12;
        else if (displayCurrentHour > 12)
            displayCurrentHour -= 12;

        if (displayPrevHour == 0)
            displayPrevHour = 12;
        else if (displayPrevHour > 12)
            displayPrevHour -= 12;

        oledC_DrawString(80, 60, 1, 1, (uint8_t*)prevAmPm, gBackgroundColor);
        oledC_DrawString(80, 60, 1, 1, (uint8_t*)currentAmPm, gTextColor);
    }
    else
    {
        oledC_DrawString(80, 60, 1, 1, (uint8_t*)"AM", gBackgroundColor);
        oledC_DrawString(80, 60, 1, 1, (uint8_t*)"PM", gBackgroundColor);
    }

    sprintf(prevTimeString, "%02d:%02d:%02d",
            displayPrevHour,
            prevClock->minutes,
            prevClock->seconds);

    sprintf(currentTimeString, "%02d:%02d:%02d",
            displayCurrentHour,
            currentClock->minutes,
            currentClock->seconds);

    oledC_DrawString(5, 42, 2, 2, (uint8_t*)prevTimeString, gBackgroundColor);
    oledC_DrawString(5, 42, 2, 2, (uint8_t*)currentTimeString, gTextColor);

    if (prevClock->day != currentClock->day ||
        prevClock->month != currentClock->month ||
        prevClock->year != currentClock->year)
    {
        sprintf(prevDateString, "%02d/%02d/%04d",
                prevClock->day,
                prevClock->month,
                prevClock->year);

        sprintf(currentDateString, "%02d/%02d/%04d",
                currentClock->day,
                currentClock->month,
                currentClock->year);

        oledC_DrawString(35, 80, 1, 1, (uint8_t*)prevDateString, gBackgroundColor);
        oledC_DrawString(35, 80, 1, 1, (uint8_t*)currentDateString, gTextColor);
    }

    *prevClock = *currentClock;
}

void UpdateMenuClockDisplay(ClockTime* currentClock, ClockTime* prevClock, int hourMode)
{
    char currentTimeString[20];
    char prevTimeString[20];

    int displayCurrentHour = currentClock->hours;
    int displayPrevHour = prevClock->hours;

    if (hourMode == 1)
    {
        if (displayCurrentHour == 0)
            displayCurrentHour = 12;
        else if (displayCurrentHour > 12)
            displayCurrentHour -= 12;

        if (displayPrevHour == 0)
            displayPrevHour = 12;
        else if (displayPrevHour > 12)
            displayPrevHour -= 12;
    }

    sprintf(prevTimeString, "%02d:%02d:%02d",
            displayPrevHour,
            prevClock->minutes,
            prevClock->seconds);

    sprintf(currentTimeString, "%02d:%02d:%02d",
            displayCurrentHour,
            currentClock->minutes,
            currentClock->seconds);

    oledC_DrawString(45, 82, 1, 1, (uint8_t*)prevTimeString, gBackgroundColor);
    oledC_DrawString(45, 82, 1, 1, (uint8_t*)currentTimeString, gTextColor);

    *prevClock = *currentClock;
}

void DrawDateInit(ClockTime* currentClock)
{
    char currentDateString[20];

    sprintf(currentDateString, "%02d/%02d/%04d",
            currentClock->day,
            currentClock->month,
            currentClock->year);

    oledC_DrawString(35, 80, 1, 1, (uint8_t*)currentDateString, gTextColor);
}

/* --------------------------------------------------------------------------
 * Utility drawing functions
 * -------------------------------------------------------------------------- */
void DrawPlaceholderScreen(const char* text)
{
    oledC_clearScreen();
    oledC_DrawString(10, 35, 1, 1, (uint8_t*)text, gTextColor);
}

/* --------------------------------------------------------------------------
 * Time and date setting display functions
 * -------------------------------------------------------------------------- */
void DrawSetTime(ClockTime* clock)
{
    ClockTime clockBuffer = *clock;
    char timeString[20];

    sprintf(timeString, "%02d:%02d:%02d",
            clockBuffer.hours,
            clockBuffer.minutes,
            clockBuffer.seconds);

    oledC_DrawRectangle(3, 40, 28, 60, gTextColor);
    oledC_DrawString(5, 42, 2, 2, (uint8_t*)timeString, gTextColor);

    sprintf(timeString, "%02d", clockBuffer.hours);
    oledC_DrawString(5, 42, 2, 2, (uint8_t*)timeString, gBackgroundColor);
}

void UpdateDrawSetTime(ClockTime* tempClock, int index, char* prevClockString)
{
    char timeString[20];

    oledC_DrawString(5, 42, 2, 2, (uint8_t*)prevClockString, gBackgroundColor);

    sprintf(timeString, "%02d:%02d:%02d",
            tempClock->hours,
            tempClock->minutes,
            tempClock->seconds);

    oledC_DrawString(5, 42, 2, 2, (uint8_t*)timeString, gTextColor);

    if (index == 0)
    {
        oledC_DrawRectangle(70, 60, 91, 65, gBackgroundColor);
        oledC_DrawRectangle(5, 60, 25, 65, gTextColor);
    }
    else if (index == 1)
    {
        oledC_DrawRectangle(5, 60, 25, 65, gBackgroundColor);
        oledC_DrawRectangle(36, 60, 62, 65, gTextColor);
    }
    else if (index == 2)
    {
        oledC_DrawRectangle(36, 60, 62, 65, gBackgroundColor);
        oledC_DrawRectangle(70, 60, 91, 65, gTextColor);
    }
}

void UpdateDrawSetDate(ClockTime* tempClock, int index, char* tempPrevDate)
{
    char dateString[20];

    oledC_DrawString(5, 42, 2, 2, (uint8_t*)tempPrevDate, gBackgroundColor);

    sprintf(dateString, "%02d/%02d/%02d",
            tempClock->day,
            tempClock->month,
            tempClock->year % 100);

    oledC_DrawString(5, 42, 2, 2, (uint8_t*)dateString, gTextColor);

    if (index == 0)
    {
        oledC_DrawRectangle(70, 60, 91, 65, gBackgroundColor);
        oledC_DrawRectangle(5, 60, 25, 65, gTextColor);
    }
    else if (index == 1)
    {
        oledC_DrawRectangle(5, 60, 25, 65, gBackgroundColor);
        oledC_DrawRectangle(36, 60, 58, 65, gTextColor);
    }
    else if (index == 2)
    {
        oledC_DrawRectangle(36, 60, 58, 65, gBackgroundColor);
        oledC_DrawRectangle(70, 60, 91, 65, gTextColor);
    }
}

/* --------------------------------------------------------------------------
 * Alarm display functions
 * -------------------------------------------------------------------------- */
void UpdateDrawSetAlarm(ClockTime* tempClock, int index, char* prevClockString, int alarmMode)
{
    char timeString[20];

    oledC_DrawString(20, 15, 1, 1, (uint8_t*)"Set Alarm", gTextColor);
    oledC_DrawString(20, 42, 2, 2, (uint8_t*)prevClockString, gBackgroundColor);

    sprintf(timeString, "%02d:%02d",
            tempClock->hours,
            tempClock->minutes);

    oledC_DrawString(20, 42, 2, 2, (uint8_t*)timeString, gTextColor);

    oledC_DrawRectangle(22, 60, 42, 64, gBackgroundColor);
    oledC_DrawRectangle(50, 60, 72, 64, gBackgroundColor);
    oledC_DrawRectangle(28, 88, 58, 92, gBackgroundColor);

    if (index == 0)
    {
        oledC_DrawRectangle(22, 60, 42, 64, gTextColor);
    }
    else if (index == 1)
    {
        oledC_DrawRectangle(50, 60, 72, 64, gTextColor);
    }
    else if (index == 2)
    {
        oledC_DrawRectangle(28, 88, 58, 92, gTextColor);
    }

    if (alarmMode == 0)
        oledC_DrawString(30, 70, 2, 2, (uint8_t*)"ON", gTextColor);
    else
        oledC_DrawString(30, 70, 2, 2, (uint8_t*)"OFF", gTextColor);
}

void DrawAlarmOn(void)
{
    oledC_DrawString(0, 5, 1, 1, (uint8_t*)"ALM", gTextColor);
}

void DrawAlarmOff(void)
{
    oledC_DrawString(0, 5, 1, 1, (uint8_t*)"ALM", gBackgroundColor);
}

void UpdateSetAlarmOnOff(char* prevMode, char* mode, int value, int alarmModeValue)
{
    (void)value;

    if (alarmModeValue)
        sprintf(mode, "OFF");
    else
        sprintf(mode, "ON ");

    oledC_DrawString(30, 70, 2, 2, (uint8_t*)prevMode, gBackgroundColor);
    oledC_DrawString(30, 70, 2, 2, (uint8_t*)mode, gTextColor);
    oledC_DrawRectangle(28, 88, 58, 92, gTextColor);
}

/* --------------------------------------------------------------------------
 * Analog clock drawing functions
 * -------------------------------------------------------------------------- */
static void DrawLineFixed(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t width, uint16_t color)
{
    int x = x0;
    int y = y0;
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    int e2;

    if (width < 1)
        width = 1;

    while (1)
    {
        if (x >= 0 && x < OLED_DIM_WIDTH && y >= 0 && y < OLED_DIM_HEIGHT)
        {
            if (width == 1)
                oledC_DrawPoint((uint8_t)x, (uint8_t)y, color);
            else
                oledC_DrawCircle((uint8_t)x, (uint8_t)y, width / 2, color);
        }

        if (x == x1 && y == y1)
            break;

        e2 = 2 * err;

        if (e2 > -dy)
        {
            err -= dy;
            x += sx;
        }

        if (e2 < dx)
        {
            err += dx;
            y += sy;
        }
    }
}

void DrawClockTicksFixed(uint16_t color)
{
    int i;

    for (i = 0; i < 60; i++)
    {
        int dx = clockPoints[i].x - CLOCK_CENTER_X;
        int dy = clockPoints[i].y - CLOCK_CENTER_Y;

        uint8_t startX;
        uint8_t startY;
        uint8_t width;

        if ((i % 5) == 0)
        {
            startX = CLOCK_CENTER_X + (8 * dx) / 10;
            startY = CLOCK_CENTER_Y + (8 * dy) / 10;
            width = 3;
        }
        else
        {
            startX = CLOCK_CENTER_X + (9 * dx) / 10;
            startY = CLOCK_CENTER_Y + (9 * dy) / 10;
            width = 1;
        }

        DrawLineFixed(startX, startY,
                      clockPoints[i].x, clockPoints[i].y,
                      width, color);
    }
}

void GetHandEndPoint(uint8_t index, uint8_t numerator, uint8_t denominator,
                     uint8_t* endX, uint8_t* endY)
{
    int dx = clockPoints[index].x - CLOCK_CENTER_X;
    int dy = clockPoints[index].y - CLOCK_CENTER_Y;

    *endX = CLOCK_CENTER_X + (numerator * dx) / denominator;
    *endY = CLOCK_CENTER_Y + (numerator * dy) / denominator;
}

void InitAnalogClock(void)
{
    gAnalogInitialized = 0;
    DrawClockTicksFixed(gTextColor);
}

void UpdateAnalogClock(ClockTime* clock)
{
    uint8_t newHourX, newHourY;
    uint8_t newMinuteX, newMinuteY;
    uint8_t newSecondX, newSecondY;

    uint8_t hourIndex;
    uint8_t minuteIndex;
    uint8_t secondIndex;

    hourIndex = ((clock->hours % 12) * 5) + (clock->minutes / 12);
    minuteIndex = clock->minutes;
    secondIndex = clock->seconds;

    GetHandEndPoint(hourIndex, 1, 2, &newHourX, &newHourY);
    GetHandEndPoint(minuteIndex, 4, 5, &newMinuteX, &newMinuteY);
    GetHandEndPoint(secondIndex, 9, 10, &newSecondX, &newSecondY);

    if (gAnalogInitialized)
    {
        DrawLineFixed(CLOCK_CENTER_X, CLOCK_CENTER_Y,
                      gPrevSecondX, gPrevSecondY,
                      1, gBackgroundColor);
    }
    else
    {
        DrawClockTicksFixed(gTextColor);
    }

    DrawClockTicksFixed(gTextColor);

    DrawLineFixed(CLOCK_CENTER_X, CLOCK_CENTER_Y,
                  newHourX, newHourY,
                  3, gTextColor);

    DrawLineFixed(CLOCK_CENTER_X, CLOCK_CENTER_Y,
                  newMinuteX, newMinuteY,
                  2, gTextColor);

    DrawLineFixed(CLOCK_CENTER_X, CLOCK_CENTER_Y,
                  newSecondX, newSecondY,
                  1, gTextColor);

    gPrevHourX = newHourX;
    gPrevHourY = newHourY;
    gPrevMinuteX = newMinuteX;
    gPrevMinuteY = newMinuteY;
    gPrevSecondX = newSecondX;
    gPrevSecondY = newSecondY;

    gAnalogInitialized = 1;
}