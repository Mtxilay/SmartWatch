/**
  Generated main.c file from MPLAB Code Configurator
*/

#include "System/system.h"
#include "DisplayModule.h"
#include "i2cDriver/i2c1_driver.h"
#include "Accel_i2c.h"
#include "System/delay.h"
#include <string.h>
#include <stdio.h>

/* --------------------------------------------------------------------------
 * ADXL345 I2C addresses and registers
 * -------------------------------------------------------------------------- */
#define ADXL345_ADDR_WRITE  0x3A
#define ADXL345_ADDR_READ   0x3B

#define REG_DEVID           0x00
#define REG_POWER_CTL       0x2D
#define REG_DATAX0          0x32

/* --------------------------------------------------------------------------
 * Color palette
 * -------------------------------------------------------------------------- */
#define COLOR_COUNT 8

const uint16_t colorOptions[COLOR_COUNT] =
{
    0x0000,   /* BLACK */
    0x001F,   /* BLUE */
    0xF800,   /* RED */
    0x07E0,   /* GREEN */
    0xFFE0,   /* YELLOW */
    0x07FF,   /* CYAN */
    0xF81F,   /* MAGENTA */
    0xFFFF    /* WHITE */
};

const char* colorNames[COLOR_COUNT] =
{
    "BLACK",
    "BLUE",
    "RED",
    "GREEN",
    "YELLOW",
    "CYAN",
    "MAGENTA",
    "WHITE"
};

/* --------------------------------------------------------------------------
 * Application types
 * -------------------------------------------------------------------------- */
typedef enum
{
    STATE_DIGITAL_CLOCK,
    STATE_MENU,
    STATE_SET_TIME,
    STATE_SET_DATE,
    STATE_SET_ALARM,
    STATE_SET_24_12,
    STATE_ANALOG_CLOCK,
    STATE_SET_COLOR
} AppState;

typedef enum
{
    CLOCK_MODE_DIGITAL,
    CLOCK_MODE_ANALOG
} ClockMode;

typedef enum
{
    HOURS = 0,
    MINUTES,
    SECONDS
} SetTimeIndex;

typedef enum
{
    DAY = 0,
    MONTH,
    YEAR
} SetDateIndex;

typedef enum
{
    HOUR_MODE_24,
    HOUR_MODE_12
} HourMode;

typedef enum
{
    ON,
    OFF
} AlarmMode;

/* --------------------------------------------------------------------------
 * Function declarations
 * -------------------------------------------------------------------------- */
void GPIO_Init(void);
void ADC_Init(void);
void TimerInit(void);

void I2C_ForceReset(void);
void AccInit(void);
void AccHandleError(void);
int ReadZAxis(void);
void UpdateAccelerometerSample(void);
int IsWatchDown(void);

uint16_t ADC_ReadPot(void);

int GetCurrentColorIndex(void);
void DrawSetColorScreen(int colorIndex);
void Set_Color(void);

void EnterState(AppState state);

void DigitalClockToMenuS1(void);
void CheckMenuDown(void);
void CheckMenuEnter(void);

void Set_Time(ClockTime* tempClock);
void NormalizeDate(ClockTime* clock);
void Set_Date(ClockTime* tempClock);
void Set_Alarm(ClockTime* tempClock);

void ResetAlarm(void);
void CheckAlarmTurnOff(void);

/* --------------------------------------------------------------------------
 * Accelerometer data
 * -------------------------------------------------------------------------- */
unsigned char devID;
unsigned char z0, z1;
int16_t accZ;

/* --------------------------------------------------------------------------
 * Timing counters
 * -------------------------------------------------------------------------- */
volatile unsigned int inputTicks = 0;
volatile unsigned int secondTicks = 0;
volatile unsigned int t1Subcount = 0;

/* --------------------------------------------------------------------------
 * Accelerometer sampling state
 * -------------------------------------------------------------------------- */
volatile int gLatestAccZ = 0;
volatile unsigned int gLastAccelSampleTick = 0;

/* --------------------------------------------------------------------------
 * Clock and alarm data
 * -------------------------------------------------------------------------- */
ClockTime myClock;
ClockTime prevClock;
ClockTime tempClock;
ClockTime alarmClock;

/* --------------------------------------------------------------------------
 * Application state
 * -------------------------------------------------------------------------- */
AppState state = STATE_DIGITAL_CLOCK;
AppState prevState = STATE_DIGITAL_CLOCK;
ClockMode clockMode = CLOCK_MODE_DIGITAL;

HourMode hourMode = HOUR_MODE_24;
AlarmMode alarmMode = OFF;

int selectedColorIndex = 0;

int S1_Timer = 0;
int alarmON = 0;
int alarmFlicker = 0;
int alarmCounter = 0;

MenuItem currMenuIndex = MENU_ITEM_SET_TIME;
SetTimeIndex mySetTimeIndex = HOURS;
SetDateIndex mySetDateIndex = DAY;

/* --------------------------------------------------------------------------
 * Potentiometer state
 * -------------------------------------------------------------------------- */
static int gLastAcceptedADC = -1;
static int gFieldEntryADC = -1;
static unsigned char gPotMovedSinceFieldEntry = 0;

/* --------------------------------------------------------------------------
 * Hardware initialization
 * -------------------------------------------------------------------------- */
void GPIO_Init(void)
{
    TRISAbits.TRISA8  = 0;
    TRISAbits.TRISA9  = 0;
    TRISAbits.TRISA11 = 1;
    TRISAbits.TRISA12 = 1;

    LATAbits.LATA8 = 0;
    LATAbits.LATA9 = 0;
}

void ADC_Init(void)
{
    ANSBbits.ANSB12 = 1;
    TRISBbits.TRISB12 = 1;

    AD1CON1 = 0x0000;
    AD1CON2 = 0x0000;
    AD1CON3 = 0x0000;

    AD1CON1bits.FORM = 0;
    AD1CON1bits.SSRC = 0;
    AD1CON1bits.ASAM = 0;
    AD1CON1bits.ADSIDL = 0;
    AD1CON1bits.MODE12 = 0;

    AD1CON3bits.ADRC = 0;
    AD1CON3bits.SAMC = 0x10;
    AD1CON3bits.ADCS = 0xFF;
}

void TimerInit(void)
{
    T1CONbits.TON = 0;
    T1CONbits.TSIDL = 1;
    T1CONbits.TGATE = 0;
    T1CONbits.TCS = 0;
    T1CONbits.TCKPS = 2;

    TMR1 = 0;
    PR1 = 624;

    IFS0bits.T1IF = 0;
    IEC0bits.T1IE = 1;

    T1CONbits.TON = 1;
}

/* --------------------------------------------------------------------------
 * Accelerometer functions
 * -------------------------------------------------------------------------- */
void I2C_ForceReset(void)
{
    i2c1_driver_close();
    I2C1STAT = 0x0000;
    DELAY_milliseconds(100);
    i2c1_driver_open();
    DELAY_milliseconds(100);
}

void AccInit(void)
{
    I2C_ForceReset();

    i2cReadSlaveRegister(ADXL345_ADDR_WRITE, REG_DEVID, &devID);
    if (devID != 0xE5)
    {
        DELAY_milliseconds(100);
        i2cReadSlaveRegister(ADXL345_ADDR_WRITE, REG_DEVID, &devID);
    }

    i2cWriteSlave(ADXL345_ADDR_WRITE, 0x31, 0x00);
    DELAY_milliseconds(10);

    i2cWriteSlave(ADXL345_ADDR_WRITE, REG_POWER_CTL, 0x08);
    DELAY_milliseconds(100);
}

void AccHandleError(void)
{
    I2C_ForceReset();
    i2cWriteSlave(ADXL345_ADDR_WRITE, REG_POWER_CTL, 0x08);
    DELAY_milliseconds(50);
}

int ReadZAxis(void)
{
    if (i2cReadSlaveRegister(ADXL345_ADDR_WRITE, 0x36, &z0))
        AccHandleError();

    DELAY_microseconds(20);

    if (i2cReadSlaveRegister(ADXL345_ADDR_WRITE, 0x37, &z1))
        AccHandleError();

    DELAY_microseconds(20);

    accZ = (int16_t)((z1 << 8) | z0);
    DELAY_microseconds(100);

    return accZ;
}

void UpdateAccelerometerSample(void)
{
    if ((inputTicks - gLastAccelSampleTick) >= 10)
    {
        gLastAccelSampleTick = inputTicks;
        gLatestAccZ = ReadZAxis();
    }
}

int IsWatchDown(void)
{
    return (gLatestAccZ <= -150) ? 1 : 0;
}

/* --------------------------------------------------------------------------
 * ADC and color helpers
 * -------------------------------------------------------------------------- */
uint16_t ADC_ReadPot(void)
{
    unsigned long sum = 0;
    unsigned int i, j;

    AD1CHSbits.CH0SA = 8;
    AD1CON1bits.ADON = 1;

    for (j = 0; j < 8; j++)
    {
        AD1CON1bits.SAMP = 1;
        for (i = 0; i < 300; i++);
        AD1CON1bits.SAMP = 0;

        while (AD1CON1bits.DONE == 0);

        sum += ADC1BUF0;
    }

    return (uint16_t)(sum / 8);
}

int GetCurrentColorIndex(void)
{
    int i;
    uint16_t currentColor = GetDisplayColor();

    for (i = 0; i < COLOR_COUNT; i++)
    {
        if (colorOptions[i] == currentColor)
            return i;
    }

    return 0;
}

/* --------------------------------------------------------------------------
 * State entry
 * -------------------------------------------------------------------------- */
void EnterState(AppState state)
{
    char tempPrevClock[20];

    oledC_clearScreen();
    LATAbits.LATA8 = 0;
    LATAbits.LATA9 = 0;

    switch (state)
    {
        case STATE_MENU:
            currMenuIndex = MENU_ITEM_SET_TIME;
            DrawMenu(currMenuIndex);
            break;

        case STATE_SET_TIME:
            tempClock = myClock;
            mySetTimeIndex = HOURS;

            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            sprintf(tempPrevClock, "%02d:%02d:%02d",
                    tempClock.hours, tempClock.minutes, tempClock.seconds);

            UpdateDrawSetTime(&tempClock, mySetTimeIndex, tempPrevClock);
            break;

        case STATE_SET_DATE:
            tempClock = myClock;
            mySetDateIndex = DAY;

            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            sprintf(tempPrevClock, "%02d/%02d/%04d",
                    tempClock.day, tempClock.month, tempClock.year);

            UpdateDrawSetDate(&tempClock, mySetDateIndex, tempPrevClock);
            break;

        case STATE_SET_ALARM:
            tempClock = alarmClock;
            mySetTimeIndex = HOURS;
            alarmMode = (alarmON == 1) ? ON : OFF;

            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            sprintf(tempPrevClock, "%02d:%02d",
                    tempClock.hours, tempClock.minutes);

            UpdateDrawSetAlarm(&tempClock, mySetTimeIndex, tempPrevClock, alarmMode);
            break;

        case STATE_ANALOG_CLOCK:
            InitAnalogClock();
            if (alarmON == 1)
                DrawAlarmOn();
            UpdateAnalogClock(&myClock);
            break;

        case STATE_DIGITAL_CLOCK:
            oledC_sendCommand(OLEDC_CMD_SET_DISPLAY_MODE_ON, 0, 0);
            UpdateDigitalClockDisplay(&myClock, &prevClock, hourMode);
            DrawDateInit(&myClock);
            prevClock = myClock;

            if (alarmON == 1)
                DrawAlarmOn();
            break;

        case STATE_SET_COLOR:
            selectedColorIndex = GetCurrentColorIndex();

            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            DrawSetColorScreen(selectedColorIndex);
            break;

        default:
            break;
    }
}

/* --------------------------------------------------------------------------
 * Timer interrupt
 * -------------------------------------------------------------------------- */
void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void)
{
    IFS0bits.T1IF = 0;

    inputTicks++;
    t1Subcount++;

    if (t1Subcount >= 100)
    {
        t1Subcount = 0;
        secondTicks++;
    }
}

/* --------------------------------------------------------------------------
 * Menu functions
 * -------------------------------------------------------------------------- */
void DigitalClockToMenuS1(void)
{
    if (PORTAbits.RA11 == 0)
    {
        if (LATAbits.LATA8 == 0)
        {
            LATAbits.LATA8 = 1;
            S1_Timer = inputTicks;
        }
        else if ((inputTicks - S1_Timer) > 100)
        {
            state = STATE_MENU;
            LATAbits.LATA8 = 0;
            S1_Timer = 0;
        }
    }
    else
    {
        LATAbits.LATA8 = 0;
        S1_Timer = 0;
    }
}

void CheckMenuDown(void)
{
    if (PORTAbits.RA11 == 0)
    {
        LATAbits.LATA8 = 1;
    }
    else
    {
        if (LATAbits.LATA8 == 1)
        {
            MenuItem prevMenuIndex = currMenuIndex;

            currMenuIndex++;
            if (currMenuIndex >= MENU_ITEM_COUNT)
            {
                currMenuIndex = MENU_ITEM_SET_TIME;
            }

            UpdateMenuSelection(prevMenuIndex, currMenuIndex);
        }

        LATAbits.LATA8 = 0;
    }
}

void CheckMenuEnter(void)
{
    if (PORTAbits.RA12 == 0)
    {
        LATAbits.LATA9 = 1;
    }
    else
    {
        if (LATAbits.LATA9 == 1)
        {
            switch (currMenuIndex)
            {
                case MENU_ITEM_SET_TIME:
                    state = STATE_SET_TIME;
                    break;

                case MENU_ITEM_SET_DATE:
                    state = STATE_SET_DATE;
                    break;

                case MENU_ITEM_SET_ALARM:
                    state = STATE_SET_ALARM;
                    break;

                case MENU_ITEM_ANALOG_DIGITAL:
                    if (clockMode == CLOCK_MODE_DIGITAL)
                    {
                        clockMode = CLOCK_MODE_ANALOG;
                        state = STATE_ANALOG_CLOCK;
                    }
                    else
                    {
                        clockMode = CLOCK_MODE_DIGITAL;
                        state = STATE_DIGITAL_CLOCK;
                    }
                    break;

                case MENU_ITEM_24H:
                    hourMode = (hourMode == HOUR_MODE_24) ? HOUR_MODE_12 : HOUR_MODE_24;
                    oledC_clearScreen();
                    DrawMenu(currMenuIndex);
                    UpdateMenuClockDisplay(&myClock, &prevClock, hourMode);
                    break;

                case MENU_ITEM_THEME:
                    state = STATE_SET_COLOR;
                    break;

                default:
                    break;
            }
        }

        LATAbits.LATA9 = 0;
    }
}

/* --------------------------------------------------------------------------
 * Time setting functions
 * -------------------------------------------------------------------------- */
void Set_Time(ClockTime* tempClock)
{
    int potValue = ADC_ReadPot();
    char tempPrevClock[20];

    if (gLastAcceptedADC >= 0)
    {
        if ((potValue <= gLastAcceptedADC + 10) && (potValue >= gLastAcceptedADC - 10))
            potValue = gLastAcceptedADC;
        else
            gLastAcceptedADC = potValue;
    }
    else
    {
        gLastAcceptedADC = potValue;
    }

    if (!gPotMovedSinceFieldEntry)
    {
        int diff = potValue - gFieldEntryADC;
        if (diff < 0) diff = -diff;
        if (diff > 15) gPotMovedSinceFieldEntry = 1;
    }

    if (gPotMovedSinceFieldEntry)
    {
        switch (mySetTimeIndex)
        {
            case HOURS:
            {
                int value = ((long)potValue * 24) / 1024;
                if (value > 23) value = 23;

                if (value != tempClock->hours)
                {
                    sprintf(tempPrevClock, "%02d:%02d:%02d",
                            tempClock->hours, tempClock->minutes, tempClock->seconds);
                    tempClock->hours = value;
                    UpdateDrawSetTime(tempClock, mySetTimeIndex, tempPrevClock);
                }
                break;
            }

            case MINUTES:
            {
                int value = ((long)potValue * 60) / 1024;
                if (value > 59) value = 59;

                if (value != tempClock->minutes)
                {
                    sprintf(tempPrevClock, "%02d:%02d:%02d",
                            tempClock->hours, tempClock->minutes, tempClock->seconds);
                    tempClock->minutes = value;
                    UpdateDrawSetTime(tempClock, mySetTimeIndex, tempPrevClock);
                }
                break;
            }

            case SECONDS:
            {
                int value = ((long)potValue * 60) / 1024;
                if (value > 59) value = 59;

                if (value != tempClock->seconds)
                {
                    sprintf(tempPrevClock, "%02d:%02d:%02d",
                            tempClock->hours, tempClock->minutes, tempClock->seconds);
                    tempClock->seconds = value;
                    UpdateDrawSetTime(tempClock, mySetTimeIndex, tempPrevClock);
                }
                break;
            }

            default:
                break;
        }
    }

    if (PORTAbits.RA11 == 0)
    {
        LATAbits.LATA8 = 1;
    }
    else
    {
        if (LATAbits.LATA8 == 1)
        {
            mySetTimeIndex = (mySetTimeIndex + 1) % 3;

            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            sprintf(tempPrevClock, "%02d:%02d:%02d",
                    tempClock->hours, tempClock->minutes, tempClock->seconds);

            UpdateDrawSetTime(tempClock, mySetTimeIndex, tempPrevClock);
        }

        LATAbits.LATA8 = 0;
    }

    if (PORTAbits.RA12 == 0)
    {
        LATAbits.LATA9 = 1;
    }
    else
    {
        if (LATAbits.LATA9 == 1)
        {
            myClock = *tempClock;
            prevClock = myClock;
            mySetTimeIndex = HOURS;

            gLastAcceptedADC = -1;
            gFieldEntryADC = -1;
            gPotMovedSinceFieldEntry = 0;

            state = STATE_MENU;
        }

        LATAbits.LATA9 = 0;
    }
}

/* --------------------------------------------------------------------------
 * Date setting functions
 * -------------------------------------------------------------------------- */
void NormalizeDate(ClockTime* clock)
{
    int maxDays;

    if (clock->month < 1)  clock->month = 1;
    if (clock->month > 12) clock->month = 12;
    if (clock->year < 1)   clock->year = 1;

    maxDays = GetDaysInMonth(clock->month, clock->year);

    if (clock->day < 1) clock->day = 1;
    if (clock->day > maxDays) clock->day = maxDays;
}

void Set_Date(ClockTime* tempClock)
{
    int potValue = ADC_ReadPot();
    char tempPrevDate[20];

    if (gLastAcceptedADC >= 0)
    {
        if ((potValue <= gLastAcceptedADC + 10) && (potValue >= gLastAcceptedADC - 10))
            potValue = gLastAcceptedADC;
        else
            gLastAcceptedADC = potValue;
    }
    else
    {
        gLastAcceptedADC = potValue;
    }

    if (!gPotMovedSinceFieldEntry)
    {
        int diff = potValue - gFieldEntryADC;
        if (diff < 0) diff = -diff;
        if (diff > 15) gPotMovedSinceFieldEntry = 1;
    }

    if (gPotMovedSinceFieldEntry)
    {
        switch (mySetDateIndex)
        {
            case DAY:
            {
                int maxDays = GetDaysInMonth(tempClock->month, tempClock->year);
                int value = ((long)potValue * maxDays) / 1024 + 1;
                if (value > maxDays) value = maxDays;

                if (value != tempClock->day)
                {
                    sprintf(tempPrevDate, "%02d/%02d/%02d",
                            tempClock->day, tempClock->month, tempClock->year % 100);
                    tempClock->day = value;
                    NormalizeDate(tempClock);
                    UpdateDrawSetDate(tempClock, mySetDateIndex, tempPrevDate);
                }
                break;
            }

            case MONTH:
            {
                int value = ((long)potValue * 12) / 1024 + 1;
                if (value > 12) value = 12;

                if (value != tempClock->month)
                {
                    sprintf(tempPrevDate, "%02d/%02d/%02d",
                            tempClock->day, tempClock->month, tempClock->year % 100);
                    tempClock->month = value;
                    NormalizeDate(tempClock);
                    UpdateDrawSetDate(tempClock, mySetDateIndex, tempPrevDate);
                }
                break;
            }

            case YEAR:
            {
                int value = ((long)potValue * 100) / 1024 + 2000;
                if (value > 2099) value = 2099;

                if (value != tempClock->year)
                {
                    sprintf(tempPrevDate, "%02d/%02d/%02d",
                            tempClock->day, tempClock->month, tempClock->year % 100);
                    tempClock->year = value;
                    NormalizeDate(tempClock);
                    UpdateDrawSetDate(tempClock, mySetDateIndex, tempPrevDate);
                }
                break;
            }

            default:
                break;
        }
    }

    if (PORTAbits.RA11 == 0)
    {
        LATAbits.LATA8 = 1;
    }
    else
    {
        if (LATAbits.LATA8 == 1)
        {
            mySetDateIndex = (mySetDateIndex + 1) % 3;

            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            sprintf(tempPrevDate, "%02d/%02d/%02d",
                    tempClock->day, tempClock->month, tempClock->year % 100);

            UpdateDrawSetDate(tempClock, mySetDateIndex, tempPrevDate);
        }

        LATAbits.LATA8 = 0;
    }

    if (PORTAbits.RA12 == 0)
    {
        LATAbits.LATA9 = 1;
    }
    else
    {
        if (LATAbits.LATA9 == 1)
        {
            myClock.day = tempClock->day;
            myClock.month = tempClock->month;
            myClock.year = tempClock->year;

            prevClock = myClock;
            mySetDateIndex = DAY;
            gLastAcceptedADC = -1;
            gFieldEntryADC = -1;
            gPotMovedSinceFieldEntry = 0;
            state = STATE_MENU;
        }

        LATAbits.LATA9 = 0;
    }
}

/* --------------------------------------------------------------------------
 * Alarm functions
 * -------------------------------------------------------------------------- */
void Set_Alarm(ClockTime* tempClock)
{
    int potValue = ADC_ReadPot();
    char tempPrevClock[20];

    if (gLastAcceptedADC >= 0)
    {
        if ((potValue <= gLastAcceptedADC + 10) && (potValue >= gLastAcceptedADC - 10))
            potValue = gLastAcceptedADC;
        else
            gLastAcceptedADC = potValue;
    }
    else
    {
        gLastAcceptedADC = potValue;
    }

    if (!gPotMovedSinceFieldEntry)
    {
        int diff = potValue - gFieldEntryADC;
        if (diff < 0) diff = -diff;
        if (diff > 15) gPotMovedSinceFieldEntry = 1;
    }

    if (gPotMovedSinceFieldEntry)
    {
        switch (mySetTimeIndex)
        {
            case HOURS:
            {
                int value = ((long)potValue * 24) / 1024;
                if (value > 23) value = 23;

                if (value != tempClock->hours)
                {
                    sprintf(tempPrevClock, "%02d:%02d",
                            tempClock->hours, tempClock->minutes);
                    tempClock->hours = value;
                    UpdateDrawSetAlarm(tempClock, mySetTimeIndex, tempPrevClock, alarmMode);
                }
                break;
            }

            case MINUTES:
            {
                int value = ((long)potValue * 60) / 1024;
                if (value > 59) value = 59;

                if (value != tempClock->minutes)
                {
                    sprintf(tempPrevClock, "%02d:%02d",
                            tempClock->hours, tempClock->minutes);
                    tempClock->minutes = value;
                    UpdateDrawSetAlarm(tempClock, mySetTimeIndex, tempPrevClock, alarmMode);
                }
                break;
            }

            case SECONDS:
            {
                AlarmMode prevAlarmMode = alarmMode;
                static char prevMode[4] = "OFF";
                char mode[4];

                if (potValue >= 512)
                    alarmMode = ON;
                else
                    alarmMode = OFF;

                if (alarmMode != prevAlarmMode)
                {
                    strcpy(tempPrevClock, "");
                    UpdateDrawSetAlarm(tempClock, mySetTimeIndex, tempPrevClock, alarmMode);

                    UpdateSetAlarmOnOff(prevMode, mode, potValue, alarmMode);
                    strcpy(prevMode, mode);
                }

                break;
            }

            default:
                break;
        }
    }

    if (PORTAbits.RA11 == 0)
    {
        LATAbits.LATA8 = 1;
    }
    else
    {
        if (LATAbits.LATA8 == 1)
        {
            mySetTimeIndex = (mySetTimeIndex + 1) % 3;
            gFieldEntryADC = ADC_ReadPot();
            gLastAcceptedADC = gFieldEntryADC;
            gPotMovedSinceFieldEntry = 0;

            sprintf(tempPrevClock, "%02d:%02d",
                    tempClock->hours, tempClock->minutes);

            UpdateDrawSetAlarm(tempClock, mySetTimeIndex, tempPrevClock, alarmMode);
        }

        LATAbits.LATA8 = 0;
    }

    if (PORTAbits.RA12 == 0)
    {
        LATAbits.LATA9 = 1;
    }
    else
    {
        if (LATAbits.LATA9 == 1)
        {
            alarmClock = *tempClock;
            mySetTimeIndex = HOURS;
            gLastAcceptedADC = -1;
            gFieldEntryADC = -1;
            gPotMovedSinceFieldEntry = 0;

            if (alarmMode == ON)
                alarmON = 1;
            else
                alarmON = 0;

            alarmFlicker = 0;
            alarmCounter = 0;
            state = STATE_MENU;
        }

        LATAbits.LATA9 = 0;
    }
}

void ResetAlarm(void)
{
    alarmCounter = 0;
    alarmFlicker = 0;
    alarmON = 0;
    oledC_sendCommand(OLEDC_CMD_SET_DISPLAY_MODE_ON, 0, 0);
    DrawAlarmOff();
    alarmMode = OFF;
}

void CheckAlarmTurnOff(void)
{
    if (IsWatchDown())
    {
        ResetAlarm();
        return;
    }

    if (PORTAbits.RA12 == 0)
    {
        LATAbits.LATA9 = 1;
    }

    if (PORTAbits.RA12 == 1)
    {
        if (LATAbits.LATA9 == 1)
        {
            ResetAlarm();
            LATAbits.LATA9 = 0;
        }
    }
}

/* --------------------------------------------------------------------------
 * Color functions
 * -------------------------------------------------------------------------- */
void Set_Color(void)
{
    int potValue = ADC_ReadPot();
    int newIndex;

    if (gLastAcceptedADC >= 0)
    {
        if ((potValue <= gLastAcceptedADC + 10) && (potValue >= gLastAcceptedADC - 10))
            potValue = gLastAcceptedADC;
        else
            gLastAcceptedADC = potValue;
    }
    else
    {
        gLastAcceptedADC = potValue;
    }

    newIndex = ((long)potValue * COLOR_COUNT) / 1024;
    if (newIndex >= COLOR_COUNT)
        newIndex = COLOR_COUNT - 1;

    if (newIndex != selectedColorIndex)
    {
        selectedColorIndex = newIndex;
        DrawSetColorScreen(selectedColorIndex);
    }

    if (PORTAbits.RA12 == 0)
    {
        LATAbits.LATA9 = 1;
    }
    else
    {
        if (LATAbits.LATA9 == 1)
        {
            SetDisplayColor(colorOptions[selectedColorIndex]);
            state = STATE_MENU;
        }

        LATAbits.LATA9 = 0;
    }
}

void DrawSetColorScreen(int colorIndex)
{
    oledC_setBackground(colorOptions[colorIndex]);

    if (colorIndex < 7)
        oledC_DrawString(20, 10, 1, 1, (uint8_t*)"SET COLOR", 0xFFFF);
    else
        oledC_DrawString(20, 10, 1, 1, (uint8_t*)"SET COLOR", 0x0000);
}

/* --------------------------------------------------------------------------
 * Main loop
 * -------------------------------------------------------------------------- */
int main(void)
{
    SYSTEM_Initialize();
    TimerInit();
    GPIO_Init();
    ADC_Init();

    Clock_Init(&myClock);
    Clock_Init(&alarmClock);

    DisplayInit();
    AccInit();

    prevClock = myClock;

    UpdateDigitalClockDisplay(&myClock, &prevClock, hourMode);
    DrawDateInit(&myClock);

    gLatestAccZ = ReadZAxis();
    gLastAccelSampleTick = inputTicks;

    while (1)
    {
        UpdateAccelerometerSample();

        if (secondTicks > 0)
        {
            secondTicks = 0;
            Clock_Tick(&myClock);

            if (alarmON == 1 &&
                alarmFlicker == 0 &&
                alarmClock.hours == myClock.hours &&
                alarmClock.minutes == myClock.minutes &&
                (state == STATE_DIGITAL_CLOCK || state == STATE_ANALOG_CLOCK))
            {
                alarmFlicker = 1;
                alarmCounter = 0;
            }

            if (alarmFlicker == 1)
            {
                if ((alarmCounter % 2) == 0)
                    oledC_sendCommand(OLEDC_CMD_SET_DISPLAY_MODE_INVERSE, 0, 0);
                else
                    oledC_sendCommand(OLEDC_CMD_SET_DISPLAY_MODE_ON, 0, 0);

                alarmCounter++;

                if (alarmCounter >= 20)
                {
                    ResetAlarm();
                    oledC_sendCommand(OLEDC_CMD_SET_DISPLAY_MODE_ON, 0, 0);
                }
            }

            if (state == STATE_DIGITAL_CLOCK)
            {
                UpdateDigitalClockDisplay(&myClock, &prevClock, hourMode);
            }

            if (state == STATE_MENU)
            {
                UpdateMenuClockDisplay(&myClock, &prevClock, hourMode);
            }

            if (state == STATE_ANALOG_CLOCK)
            {
                UpdateAnalogClock(&myClock);
            }
        }

        if (alarmFlicker == 1)
        {
            CheckAlarmTurnOff();
        }

        if (state != prevState)
        {
            EnterState(state);
            prevState = state;
        }

        if (state == STATE_DIGITAL_CLOCK)
        {
            DigitalClockToMenuS1();
        }
        else if (state == STATE_ANALOG_CLOCK)
        {
            DigitalClockToMenuS1();
        }
        else if (state == STATE_SET_TIME)
        {
            Set_Time(&tempClock);
        }
        else if (state == STATE_SET_DATE)
        {
            Set_Date(&tempClock);
        }
        else if (state == STATE_SET_ALARM)
        {
            Set_Alarm(&tempClock);
        }
        else if (state == STATE_SET_COLOR)
        {
            Set_Color();
        }
        else if (state == STATE_MENU)
        {
            CheckMenuDown();
            CheckMenuEnter();

            if (IsWatchDown())
            {
                if (clockMode == CLOCK_MODE_DIGITAL)
                    state = STATE_DIGITAL_CLOCK;
                else
                    state = STATE_ANALOG_CLOCK;
            }
        }
    }

    return 0;
}