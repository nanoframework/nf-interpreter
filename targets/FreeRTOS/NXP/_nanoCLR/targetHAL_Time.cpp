//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoHAL.h>
#include <nanoHAL_Types.h>
#include <nanoCLR_Types.h>
#include <nanoHAL_Time.h>

#if defined(NXP_USE_RTC)
#include "fsl_snvs_lp.h"
#else
#include "time.h"
#include <sys/time.h>
#endif

// Returns the current date time from the RTC
uint64_t HAL_Time_CurrentDateTime(bool datePartOnly)
{
#ifdef NXP_USE_RTC

    SYSTEMTIME st;
    snvs_lp_srtc_datetime_t rtcDate;

    SNVS_LP_SRTC_GetDatetime(SNVS, &rtcDate);

    st.wYear = rtcDate.year;
    st.wMonth = rtcDate.month;
    st.wDay = rtcDate.day;

    // zero 'time' fields if date part only is required
    if (datePartOnly)
    {
        st.wHour = 0;
        st.wMinute = 0;
        st.wSecond = 0;
    }
    else
    {
        st.wHour = rtcDate.hour;
        st.wMinute = rtcDate.minute;
        st.wSecond = rtcDate.second;
    }

    st.wMilliseconds = 0;

    return HAL_Time_ConvertFromSystemTime(&st);
#else
    if (datePartOnly)
    {
        SYSTEMTIME st;
        HAL_Time_ToSystemTime(HAL_Time_CurrentTime(), &st);

        st.wHour = 0;
        st.wMinute = 0;
        st.wSecond = 0;
        st.wMilliseconds = 0;

        return HAL_Time_ConvertFromSystemTime(&st);
    }
    else
    {
        return HAL_Time_CurrentTime();
    }
#endif
}

void HAL_Time_SetUtcTime(uint64_t utcTime)
{
    SYSTEMTIME systemTime;

    HAL_Time_ToSystemTime(utcTime, &systemTime);

#if defined(NXP_USE_RTC)

    snvs_lp_srtc_datetime_t srtcDate;

    srtcDate.year = systemTime.wYear;
    srtcDate.month = systemTime.wMonth;
    srtcDate.day = systemTime.wDay;
    srtcDate.hour = systemTime.wHour;
    srtcDate.minute = systemTime.wMinute;
    srtcDate.second = systemTime.wSecond;

    // Set new date and start RTC
    SNVS_LP_SRTC_SetDatetime(SNVS, &srtcDate);

#else
    // TODO FIXME
    // need to add implementation when RTC is not being used
    // can't mess with the systicks because the scheduling can fail
#endif
}

uint64_t CPU_MillisecondsToTicks(uint64_t ticks)
{
    return (ticks * (uint64_t)configTICK_RATE_HZ) / 1000;
}
