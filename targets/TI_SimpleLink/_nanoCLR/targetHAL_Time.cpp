//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoHAL.h>
#include <nanoHAL_Types.h>
#include <nanoCLR_Types.h>
#include <nanoHAL_Time.h>
#include <target_platform.h>
// #include <FreeRTOS.h>
// #include <timers.h>
#include <ti/sysbios/knl/Clock.h>
#include <time.h>
#include <ti/sysbios/hal/Seconds.h>

// Returns the current date time from the RTC
uint64_t HAL_Time_CurrentDateTime(bool datePartOnly)
{
    SYSTEMTIME st;
    uint32_t t;

    t = Seconds_get();

    // Convert from Unix time(year since 1900) to SYSTEMTIME(Years since 1601)
    int64_t time = ((int64_t)t * (int64_t)TIME_CONVERSION__TO_SECONDS) + TIME_UNIX_EPOCH_AS_TICKS;

    HAL_Time_ToSystemTime(time, &st);

    // zero 'time' fields if date part only is required
    if (datePartOnly)
    {
        st.wMilliseconds = 0;
        st.wSecond = 0;
        st.wMinute = 0;
        st.wHour = 0;
    }

    return HAL_Time_ConvertFromSystemTime(&st);
};

void HAL_Time_SetUtcTime(uint64_t utcTime)
{
    SYSTEMTIME systemTime;
    struct tm newTime;

    HAL_Time_ToSystemTime(utcTime, &systemTime);

    newTime.tm_year = systemTime.wYear - 1900;     // years since 1900
    newTime.tm_mon = systemTime.wMonth - 1;        // months since January 0-11
    newTime.tm_mday = systemTime.wDay;             // day of the month 1-31
    newTime.tm_wday = systemTime.wDayOfWeek;       // days since Sunday 0-6
    newTime.tm_hour = (uint32_t)systemTime.wHour;  // hours since midnight 0-23
    newTime.tm_min = (uint32_t)systemTime.wMinute; // minutes after the hour 0-59
    newTime.tm_sec = (uint32_t)systemTime.wSecond; // seconds after the minute	 0-59

    time_t t = mktime(&newTime);

    Seconds_set(t);
}

uint64_t CPU_MillisecondsToTicks(uint64_t ticks)
{
    // Clock_tickPeriod is in microseconds
    return ((ticks * (uint64_t)1000) / Clock_tickPeriod);
}
