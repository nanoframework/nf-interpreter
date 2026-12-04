//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoPAL_Events.h>
#include <nanoCLR_Runtime.h>
#include <nanoPAL.h>
#include <target_platform.h>
#include <hal.h>

// timer for bool events
static virtual_timer_t boolEventsTimer;

// statically initialized, as it can be signalled at any time
static BSEMAPHORE_DECL(wakeupSemaphore, true);

bool Events_WakeupInitialize()
{
    return true;
}

void Events_WakeupSignal()
{
    syssts_t status = chSysGetStatusAndLockX();

    chBSemSignalI(&wakeupSemaphore);

    // reschedules, if the lock was taken here from thread context
    chSysRestoreStatusX(status);
}

void Events_WakeupWait(uint32_t timeoutMilliseconds)
{
    sysinterval_t delay = TIME_INFINITE;

    if (timeoutMilliseconds != EVENTS_TIMEOUT_INFINITE)
    {
        uint64_t ticks = ((uint64_t)timeoutMilliseconds * CH_CFG_ST_FREQUENCY + 999) / 1000;

        delay = ticks > TIME_MAX_INTERVAL ? TIME_MAX_INTERVAL : (sysinterval_t)ticks;
    }

    (void)chBSemWaitTimeout(&wakeupSemaphore, delay);
}

bool Events_Initialize_Platform()
{
    return Events_WakeupInitialize();
}

bool Events_Uninitialize_Platform()
{
    chVTReset(&boolEventsTimer);

    return true;
}

static void local_Events_SetBoolTimer_Callback(virtual_timer_t *vtp, void *arg)
{
    (void)vtp;
    NATIVE_PROFILE_PAL_EVENTS();
    bool *timerCompleteFlag = (bool *)arg;

    *timerCompleteFlag = true;
}

void Events_SetBoolTimer(bool *timerCompleteFlag, uint32_t millisecondsFromNow)
{
    NATIVE_PROFILE_PAL_EVENTS();

    if (timerCompleteFlag != nullptr)
    {
        // no need to stop the timer even if it's running because the API does it anyway
        if (port_is_isr_context())
        {
            chVTSetI(
                &boolEventsTimer,
                TIME_MS2I(millisecondsFromNow),
                local_Events_SetBoolTimer_Callback,
                timerCompleteFlag);
        }
        else
        {
            chVTSet(
                &boolEventsTimer,
                TIME_MS2I(millisecondsFromNow),
                local_Events_SetBoolTimer_Callback,
                timerCompleteFlag);
        }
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
