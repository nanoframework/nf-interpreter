//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include "stdafx.h"
#include <Win32TimerQueue.h>

void TimerCallback()
{
    GLOBAL_LOCK();
    HAL_COMPLETION::DequeueAndExec();
}

void Time_SetCompare(UINT64 CompareValue)
{
    static std::unique_ptr<Microsoft::Win32::Timer> pCompletionsTimer;

    if (CompareValue == HAL_COMPLETION_IDLE_VALUE)
    {
        pCompletionsTimer.reset();
        return;
    }

    // CompareValue is an absolute time in sys ticks (100ns), the OS timer wants a delay in milliseconds
    uint64_t now = HAL_Time_CurrentSysTicks();
    uint64_t delayMs = CompareValue > now ? (CompareValue - now + 9999) / 10000 : 0;

    if (delayMs == 0)
    {
        // a zero period doesn't start the timer
        delayMs = 1;
    }
    else if (delayMs >= UINT32_MAX)
    {
        delayMs = UINT32_MAX - 1;
    }

    pCompletionsTimer = std::make_unique<Microsoft::Win32::Timer>((UINT32)delayMs, TimerCallback);
}
