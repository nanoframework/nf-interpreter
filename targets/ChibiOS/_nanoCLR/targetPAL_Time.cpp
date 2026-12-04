//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoPAL.h>
#include <target_platform.h>
#include <hal.h>
#include <ch.h>

// timer for next event
static virtual_timer_t nextEventTimer;
void *nextEventCallbackDummyArg = nullptr;

static void NextEventTimer_Callback(virtual_timer_t *vtp, void *arg)
{
    (void)vtp;
    (void)arg;

    // this call also schedules the next one, if there is one
    HAL_COMPLETION::DequeueAndExec();
}

HRESULT Time_Initialize()
{
    // need to setup the timer at boot, but stopped
    chVTSet(&nextEventTimer, TIME_INFINITE, NextEventTimer_Callback, nextEventCallbackDummyArg);

    return S_OK;
}

HRESULT Time_Uninitialize()
{
    chVTReset(&nextEventTimer);

    // nothing to do here has time management is handled by ChibiOS
    return S_OK;
}

void Time_SetCompare(uint64_t compareValueTicks)
{
    // called with and without GLOBAL_LOCK held
    syssts_t status = chSysGetStatusAndLockX();

    if (compareValueTicks == HAL_COMPLETION_IDLE_VALUE)
    {
        chVTResetI(&nextEventTimer);
    }
    else
    {
        // read once, so the subtraction below can't underflow
        uint64_t now = HAL_Time_CurrentSysTicks();

        // can't set a timer with 'immediate delay value', so use value 1 to get it executed ASAP
        sysinterval_t delay = 1;

        if (compareValueTicks > now)
        {
            compareValueTicks -= now;

            // if clamped, the timer fires early and DequeueAndExec() sets it again
            delay = compareValueTicks > TIME_MAX_INTERVAL ? TIME_MAX_INTERVAL : (sysinterval_t)compareValueTicks;
        }

        chVTSetI(&nextEventTimer, delay, NextEventTimer_Callback, nextEventCallbackDummyArg);
    }

    chSysRestoreStatusX(status);
}
