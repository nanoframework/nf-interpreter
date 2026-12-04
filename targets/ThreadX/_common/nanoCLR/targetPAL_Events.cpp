//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <tx_api.h>

#include <nanoPAL_Events.h>
#include <nanoCLR_Runtime.h>
#include <nanoPAL.h>
#include <target_platform.h>

// timer for bool events
TX_TIMER boolEventsTimer;
static bool *saveTimerCompleteFlag = 0;

static void local_Events_SetBoolTimer_Callback(uint32_t id)
{
    (void)id;

    *saveTimerCompleteFlag = true;
}

static TX_EVENT_FLAGS_GROUP wakeupFlags;
static bool wakeupFlagsCreated = false;

bool Events_WakeupInitialize()
{
    // never deleted, as it can be signalled at any time
    if (!wakeupFlagsCreated)
    {
        wakeupFlagsCreated = tx_event_flags_create(&wakeupFlags, (char *)"CLR wakeup") == TX_SUCCESS;
    }

    return wakeupFlagsCreated;
}

void Events_WakeupSignal()
{
    if (wakeupFlagsCreated)
    {
        tx_event_flags_set(&wakeupFlags, 1, TX_OR);
    }
}

void Events_WakeupWait(uint32_t timeoutMilliseconds)
{
    ULONG delay = TX_WAIT_FOREVER;
    ULONG actualFlags;

    if (timeoutMilliseconds != EVENTS_TIMEOUT_INFINITE)
    {
        uint64_t ticks = ((uint64_t)timeoutMilliseconds * TX_TIMER_TICKS_PER_SECOND + 999) / 1000;

        delay = ticks >= TX_WAIT_FOREVER ? TX_WAIT_FOREVER - 1 : (ULONG)ticks;
    }

    (void)tx_event_flags_get(&wakeupFlags, 1, TX_OR_CLEAR, &actualFlags, delay);
}

bool Events_Initialize_Platform()
{
    if (!Events_WakeupInitialize())
    {
        return false;
    }

    return tx_timer_create(
               &boolEventsTimer,
               (char *)"BoolEvents Timer",
               local_Events_SetBoolTimer_Callback,
               0,
               1,
               0,
               TX_NO_ACTIVATE) == TX_SUCCESS;
}

bool Events_Uninitialize_Platform()
{
    tx_timer_delete(&boolEventsTimer);

    return true;
}

void Events_SetBoolTimer(bool *timerCompleteFlag, uint32_t millisecondsFromNow)
{
    if (timerCompleteFlag != nullptr)
    {
        // As only one timer running at a time we will just save it
        saveTimerCompleteFlag = timerCompleteFlag;

        // need to stop the timer first
        tx_timer_deactivate(&boolEventsTimer);
        tx_timer_change(&boolEventsTimer, TX_TICKS_PER_MILLISEC(millisecondsFromNow), 0);
        tx_timer_activate(&boolEventsTimer);
    }
}

void FreeManagedEvent(uint8_t category, uint8_t subCategory, uint16_t data1, uint32_t data2)
{
    (void)category;
    (void)subCategory;
    (void)data1;
    (void)data2;

    NATIVE_PROFILE_PAL_EVENTS();
}
