//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoPAL_Events.h>
#include <nanoCLR_Runtime.h>
#include <nanoPAL.h>
#include <target_platform.h>
#include <ti/sysbios/knl/Clock.h>
#include <ti/sysbios/knl/Semaphore.h>
#include <ti/sysbios/BIOS.h>
#include <xdc/runtime/Error.h>

// timer for bool events
static Clock_Handle boolEventsTimer;
static bool *saveTimerCompleteFlag = 0;

static void local_Events_SetBoolTimer_Callback(UArg arg);

static Semaphore_Struct wakeupSemaphoreStruct;
static Semaphore_Handle wakeupSemaphore = NULL;

bool Events_WakeupInitialize()
{
    // never destructed, as it can be signalled at any time
    if (wakeupSemaphore == NULL)
    {
        Semaphore_Params semaphoreParams;

        Semaphore_Params_init(&semaphoreParams);
        semaphoreParams.mode = Semaphore_Mode_BINARY;

        Semaphore_construct(&wakeupSemaphoreStruct, 0, &semaphoreParams);
        wakeupSemaphore = Semaphore_handle(&wakeupSemaphoreStruct);
    }

    return true;
}

void Events_WakeupSignal()
{
    if (wakeupSemaphore != NULL)
    {
        Semaphore_post(wakeupSemaphore);
    }
}

void Events_WakeupWait(uint32_t timeoutMilliseconds)
{
    uint32_t delay = BIOS_WAIT_FOREVER;

    if (timeoutMilliseconds != EVENTS_TIMEOUT_INFINITE)
    {
        // Clock_tickPeriod is in microseconds
        uint64_t ticks = ((uint64_t)timeoutMilliseconds * 1000 + Clock_tickPeriod - 1) / Clock_tickPeriod;

        delay = ticks >= BIOS_WAIT_FOREVER ? BIOS_WAIT_FOREVER - 1 : (uint32_t)ticks;
    }

    (void)Semaphore_pend(wakeupSemaphore, delay);
}

bool Events_Initialize_Platform()
{
    if (!Events_WakeupInitialize())
    {
        return false;
    }

    Clock_Params params;

    Clock_Params_init(&params);
    params.arg = NULL;
    params.startFlag = FALSE;
    params.period = 0;

    boolEventsTimer = Clock_create(local_Events_SetBoolTimer_Callback, 0, &params, Error_IGNORE);

    return true;
}

bool Events_Uninitialize_Platform()
{
    Clock_stop(boolEventsTimer);

    return true;
}

static void local_Events_SetBoolTimer_Callback(UArg arg)
{
    NATIVE_PROFILE_PAL_EVENTS();

    (void)arg;

    *saveTimerCompleteFlag = true;
}

void Events_SetBoolTimer(bool *timerCompleteFlag, uint32_t millisecondsFromNow)
{
    NATIVE_PROFILE_PAL_EVENTS();

    // we assume only 1 can be active, abort previous just in case
    Clock_stop(boolEventsTimer);

    if (timerCompleteFlag != NULL)
    {
        // As only one timer running at a time we will just save it
        saveTimerCompleteFlag = timerCompleteFlag;

        Clock_setPeriod(boolEventsTimer, millisecondsFromNow);
        Clock_start(boolEventsTimer);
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
