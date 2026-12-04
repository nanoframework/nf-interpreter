//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoPAL.h>
#include <target_platform.h>
#include <ti/sysbios/knl/Clock.h>
#include <xdc/runtime/Error.h>

static Clock_Handle nextEventTimer;

static void NextEventTimer_Callback(UArg arg)
{
    (void)arg;

    // this call also schedules the next one, if there is one
    HAL_COMPLETION::DequeueAndExec();
}

HRESULT Time_Initialize()
{
    Clock_Params params;

    Clock_Params_init(&params);
    params.arg = NULL;
    params.startFlag = FALSE;
    params.period = 0;

    nextEventTimer = Clock_create(NextEventTimer_Callback, 0, &params, Error_IGNORE);

    return S_OK;
}

HRESULT Time_Uninitialize()
{
    Clock_stop(nextEventTimer);

    return S_OK;
}

void Time_SetCompare(uint64_t compareValueTicks)
{
    // need to stop the timer first, in case it's running
    Clock_stop(nextEventTimer);

    if (compareValueTicks != HAL_COMPLETION_IDLE_VALUE)
    {
        // read once, so the subtraction below can't underflow
        uint64_t now = HAL_Time_CurrentSysTicks();

        // always go through the timer, DequeueAndExec() must not be called from here
        uint32_t delay = 1;

        if (compareValueTicks > now)
        {
            compareValueTicks -= now;

            // if clamped, the timer fires early and DequeueAndExec() sets it again
            delay = compareValueTicks > UINT32_MAX ? UINT32_MAX : (uint32_t)compareValueTicks;
        }

        // one-shot timer (period is 0), so it's the timeout that has to be set
        Clock_setTimeout(nextEventTimer, delay);
        Clock_start(nextEventTimer);
    }
}
