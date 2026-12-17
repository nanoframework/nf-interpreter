//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "stdafx.h"
#include <stdint.h>

#include <nanoCLR_Types.h>
#include <nanoHAL_Time.h>

const int CummulativeDaysForMonth[13] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365};
const int DaysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

#define IS_LEAP_YEAR(y) (((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0))
// Number of leap years until base year, not including the target year itself.
#define NUMBER_OF_LEAP_YEARS(y) ((((y - 1) / 4) - ((y - 1) / 100) + ((y - 1) / 400)) - BASE_YEAR_LEAPYEAR_ADJUST)
#define NUMBER_OF_YEARS(y)      (y - BASE_YEAR)

#define YEARS_TO_DAYS(y)    ((NUMBER_OF_YEARS(y) * DAYS_IN_NORMAL_YEAR) + NUMBER_OF_LEAP_YEARS(y))
#define MONTH_TO_DAYS(y, m) (CummulativeDaysForMonth[m - 1] + ((IS_LEAP_YEAR(y) && (m > 2)) ? 1 : 0))
#define DAYS_IN_MONTH(y, m) (DaysInMonth[m - 1] + ((IS_LEAP_YEAR(y) && (m == 2)) ? 1 : 0))

#define TIMEUNIT_TO_MINUTES      600000000
#define TIMEUNIT_TO_MILLISECONDS 10000
#define MILLISECONDS_TO_SECONDS  1000
#define SECONDS_TO_MINUTES       60
#define MINUTES_TO_HOUR          60
#define HOURS_TO_DAY             24

#define TICKS_PER_SECOND   10000000
#define MILLISECONDS_A_DAY 86400000

uint64_t HAL_Time_CurrentTime()
{
    return HAL_Time_SysTicksToTime(HAL_Time_CurrentSysTicks());
};

/// <summary>
/// Converts a SYSTEMTIME value to HAL time value
/// </summary>
uint64_t HAL_Time_ConvertFromSystemTime(const SYSTEMTIME *systemTime)
{
    return HAL_Time_ConvertFromSystemTimeWithTicks(systemTime, 0);
}

/// <summary>
/// Converts a SYSTEMTIME value to HAL time value, with extra ticks
/// </summary>
uint64_t HAL_Time_ConvertFromSystemTimeWithTicks(const SYSTEMTIME *systemTime, const uint32_t extraTicks)
{
    int64_t days =
        YEARS_TO_DAYS(systemTime->wYear) + MONTH_TO_DAYS(systemTime->wYear, systemTime->wMonth) + systemTime->wDay - 1;

    uint32_t milliseconds =
        ((systemTime->wHour * MINUTES_TO_HOUR + systemTime->wMinute) * SECONDS_TO_MINUTES + systemTime->wSecond) *
            MILLISECONDS_TO_SECONDS +
        systemTime->wMilliseconds;

    return (uint64_t)(days * MILLISECONDS_A_DAY + milliseconds) * TIMEUNIT_TO_MILLISECONDS + extraTicks;
}

bool HAL_Time_ToSystemTime(uint64_t time, SYSTEMTIME *systemTime)
{
    uint32_t ytd = 0;
    uint32_t mtd = 0;

    uint64_t milliseconds = time / TIMEUNIT_TO_MILLISECONDS;
    uint32_t days = (uint32_t)(milliseconds / MILLISECONDS_A_DAY);
    uint32_t rest = (uint32_t)(milliseconds - (uint64_t)days * MILLISECONDS_A_DAY);

    systemTime->wMilliseconds = rest % MILLISECONDS_TO_SECONDS;
    rest /= MILLISECONDS_TO_SECONDS;
    systemTime->wSecond = rest % SECONDS_TO_MINUTES;
    rest /= SECONDS_TO_MINUTES;
    systemTime->wMinute = rest % MINUTES_TO_HOUR;
    systemTime->wHour = rest / MINUTES_TO_HOUR;

    systemTime->wDayOfWeek = (days + BASE_YEAR_DAYOFWEEK_SHIFT) % 7;
    systemTime->wYear = (unsigned short)(days / DAYS_IN_NORMAL_YEAR + BASE_YEAR);
    ytd = YEARS_TO_DAYS(systemTime->wYear);

    if (ytd > days)
    {
        systemTime->wYear--;
        ytd = YEARS_TO_DAYS(systemTime->wYear);
    }

    days -= ytd;

    systemTime->wMonth = (unsigned short)(days / 31 + 1);
    mtd = MONTH_TO_DAYS(systemTime->wYear, systemTime->wMonth + 1);

    if (days >= mtd)
    {
        systemTime->wMonth++;
    }

    mtd = MONTH_TO_DAYS(systemTime->wYear, systemTime->wMonth);

    systemTime->wDay = (unsigned short)(days - mtd + 1);

    return true;
}

HRESULT HAL_Time_AccDaysInMonth(signed int year, signed int month, signed int *days)
{
    *days = MONTH_TO_DAYS(year, month);

    return S_OK;
}

HRESULT HAL_Time_DaysInMonth(signed int year, signed int month, signed int *days)
{
    *days = DAYS_IN_MONTH(year, month);

    return S_OK;
}

void nanoTextWriter::Write(uint32_t value, int minDigits)
{
    char digits[10];
    int count = 0;

    do
    {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value != 0);

    for (int i = count; i < minDigits; i++)
    {
        Write('0');
    }

    while (count > 0)
    {
        Write(digits[--count]);
    }
}

int HAL_Time_TimeSpanToStringEx(int64_t ticks, char *dest)
{
    nanoTextWriter writer = {dest, 0};
    uint64_t magnitude = (uint64_t)ticks;

    if (ticks < 0)
    {
        writer.Write('-');

        magnitude = 0 - magnitude;
    }

    uint64_t totalSeconds = magnitude / TICKS_PER_SECOND;
    uint32_t fraction = (uint32_t)(magnitude - totalSeconds * TICKS_PER_SECOND);
    uint32_t days = (uint32_t)(totalSeconds / TIME_CONVERSION__ONEDAY);
    uint32_t seconds = (uint32_t)(totalSeconds - (uint64_t)days * TIME_CONVERSION__ONEDAY);

    if (days != 0)
    {
        writer.Write(days, 1);
        writer.Write('.');
    }

    writer.Write(seconds / TIME_CONVERSION__ONEHOUR, 2);
    writer.Write(':');
    writer.Write((seconds / TIME_CONVERSION__ONEMINUTE) % 60, 2);
    writer.Write(':');
    writer.Write(seconds % 60, 2);

    if (fraction != 0)
    {
        writer.Write('.');
        writer.Write(fraction, 7);
    }

    return writer.m_length;
}

const char *HAL_Time_CurrentDateTimeToString()
{
#if defined(__linux__) || defined(__APPLE__)
    // hosted builds call this from several threads
    static thread_local char buffer[32];
#else
    static char buffer[32];
#endif
    char *p = buffer;
    size_t length = sizeof(buffer);
    SYSTEMTIME st;

    HAL_Time_ToSystemTime(HAL_Time_CurrentDateTime(false), &st);

    CLR_SafeSprintf(
        p,
        length,
        "%4d/%02d/%02d %02d:%02d:%02d.%03d",
        st.wYear,
        st.wMonth,
        st.wDay,
        st.wHour,
        st.wMinute,
        st.wSecond,
        st.wMilliseconds);

    return buffer;
}
