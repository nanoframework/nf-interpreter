//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoHAL.h>
#include <nanoHAL_Types.h>
#include <nanoCLR_Types.h>
#include <nanoHAL_Time.h>
#include <target_platform.h>

#include <mxc_device.h>
#include <rtc.h>

#include <tx_api.h>

// Returns the current date time from the RTC
uint64_t HAL_Time_CurrentDateTime(bool datePartOnly)
{
    SYSTEMTIME st;
    uint32_t secondsTime, subsec;

    // get the time from RTC
    MXC_RTC_GetTime (&secondsTime, &subsec);

    // Convert from Unix time(years since 1970) to SYSTEMTIME(Years since 1601)
    int64_t time = ((int64_t)secondsTime * (int64_t)TIME_CONVERSION__TO_SECONDS) + TIME_UNIX_EPOCH_AS_TICKS;

    HAL_Time_ToSystemTime(time, &st );

    // zero 'time' fields if date part only is required
    if(datePartOnly)
    {
        st.wMilliseconds = 0;
        st.wSecond = 0;
        st.wMinute = 0;
        st.wHour = 0;
    }

    return HAL_Time_ConvertFromSystemTime( &st );
};

void HAL_Time_SetUtcTime(uint64_t utcTime)
{
    // Convert from SYSTEMTIME(Years since 1601) to Unix time(years since 1970)
    uint32_t secondsTime = (uint32_t)((utcTime - TIME_UNIX_EPOCH_AS_TICKS) / (int64_t)TIME_CONVERSION__TO_SECONDS);

    MXC_RTC_Init (secondsTime, 0);
}

uint64_t CPU_MillisecondsToTicks(uint64_t ticks)
{
    return ((ticks * (uint64_t)TX_TIMER_TICKS_PER_SECOND) / 1000);
}
