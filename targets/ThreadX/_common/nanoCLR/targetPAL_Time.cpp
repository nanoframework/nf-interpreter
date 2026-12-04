//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <tx_api.h>

#include <nanoPAL.h>
#include <target_platform.h>

// timer for next event
static TX_TIMER nextEventTimer;
void *nextEventCallbackDummyArg = nullptr;

static void NextEventTimer_Callback(uint32_t id)
{
    (void)id;

    // this call also schedules the next one, if there is one
    HAL_COMPLETION::DequeueAndExec();
}

HRESULT Time_Initialize()
{
    // create timer without activating it
    if (tx_timer_create(
            &nextEventTimer,
            (char *)"PAL Events Timer",
            NextEventTimer_Callback,
            0,
            1,
            0,
            TX_NO_ACTIVATE) == TX_SUCCESS)
    {
        return S_OK;
    }

    return S_FALSE;
}

HRESULT Time_Uninitialize()
{
    tx_timer_delete(&nextEventTimer);

    return S_OK;
}

void Time_SetCompare(uint64_t compareValueTicks)
{
    // need to stop the timer first
    tx_timer_deactivate(&nextEventTimer);

    if (compareValueTicks != HAL_COMPLETION_IDLE_VALUE)
    {
        // read once, so the subtraction below can't underflow
        uint64_t now = HAL_Time_CurrentSysTicks();

        // can't call tx_timer_change with 'immediate delay value', so use value 1 to get it executed ASAP
        ULONG delay = 1;

        if (compareValueTicks > now)
        {
            compareValueTicks -= now;

            // if clamped, the timer fires early and DequeueAndExec() sets it again
            delay = compareValueTicks >= TX_WAIT_FOREVER ? TX_WAIT_FOREVER - 1 : (ULONG)compareValueTicks;
        }

        tx_timer_change(&nextEventTimer, delay, 0);
        tx_timer_activate(&nextEventTimer);
    }
}
