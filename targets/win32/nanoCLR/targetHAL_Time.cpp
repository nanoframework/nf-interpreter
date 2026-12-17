//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "stdafx.h"

void HAL_Time_Sleep_MicroSeconds(unsigned int uSec)
{
    // UNDONE: FIXME: return EmulatorNative::GetITimeDriver()->Sleep_MicroSeconds( uSec );
}

void HAL_Time_Sleep_MicroSeconds_InterruptEnabled(unsigned int uSec)
{
    // UNDONE: FIXME: return EmulatorNative::GetITimeDriver()->Sleep_MicroSecondsInterruptsEnabled( uSec );
}

uint64_t HAL_Time_CurrentSysTicks()
{
    FILETIME ft = {0};
    GetSystemTimePreciseAsFileTime(&ft);
    SYSTEMTIME lpSystemTime;
    bool t = FileTimeToSystemTime(&ft, &lpSystemTime);
    return HAL_Time_ConvertFromSystemTime(&lpSystemTime);
}

// Converts CMSIS sysTicks to .NET ticks (100 nanoseconds)
uint64_t HAL_Time_SysTicksToTime(uint64_t sysTicks)
{
    _ASSERTE(sysTicks < 0x8000000000000000);

    return sysTicks;
}

uint64_t HAL_Time_CurrentDateTime(bool datePartOnly)
{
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
        // on Windows we'll just return what is the current time from HAL
        return HAL_Time_CurrentTime();
    }
}
