//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoPAL.h>
#include <target_platform.h>
#include <esp32_idf.h>

static TimerHandle_t nextEventTimer;

static void NextEventTimer_Callback( TimerHandle_t xTimer )
{
    (void)xTimer;
    
    // this call also schedules the next one, if there is one
    HAL_COMPLETION::DequeueAndExec();
}

HRESULT Time_Initialize()
{
    nextEventTimer = xTimerCreate( "NextEventTimer", 10, pdFALSE, (void *)0, NextEventTimer_Callback);

    return S_OK;
}

HRESULT Time_Uninitialize()
{
    xTimerDelete(nextEventTimer, 0);

    return S_OK;
}

void Time_SetCompare(uint64_t compareValueTicks)
{
    if (compareValueTicks == HAL_COMPLETION_IDLE_VALUE)
    {
        xTimerStop(nextEventTimer, 0);
    }
    else
    {
        // read once, so the subtraction below can't underflow
        uint64_t now = HAL_Time_CurrentSysTicks();

        // always go through the timer, DequeueAndExec() must not be called from here
        TickType_t delay = 1;

        if (compareValueTicks > now)
        {
            compareValueTicks -= now;

            // if clamped, the timer fires early and DequeueAndExec() sets it again
            delay = compareValueTicks >= portMAX_DELAY ? portMAX_DELAY - 1 : (TickType_t)compareValueTicks;
        }

        // no need to stop the timer even if it's running because the API does it anyway
        xTimerChangePeriod(nextEventTimer, delay, 0);
    }
}
