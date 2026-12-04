//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "stdafx.h"
#include <Win32TimerQueue.h>
#include <chrono>
#include <condition_variable>
#include <mutex>

static std::unique_ptr<Microsoft::Win32::Timer> boolEventsTimer = nullptr;
static bool *saveTimerCompleteFlag = nullptr;

void local_Events_SetBoolTimer_Callback()
{
    NATIVE_PROFILE_PAL_EVENTS();

    *saveTimerCompleteFlag = true;
}

bool Events_Initialize_Platform()
{
    boolEventsTimer = nullptr;

    return true;
}

void Events_SetBoolTimer(bool *timerCompleteFlag, uint32_t millisecondsFromNow)
{
    NATIVE_PROFILE_PAL_EVENTS();

    // we assume only 1 can be active, abort previous just in case
    if (boolEventsTimer != nullptr)
    {
        boolEventsTimer.reset();
    }

    if (timerCompleteFlag)
    {
        // As only one timer running at a time we will just save it
        saveTimerCompleteFlag = timerCompleteFlag;

        boolEventsTimer =
            std::make_unique<Microsoft::Win32::Timer>(millisecondsFromNow, local_Events_SetBoolTimer_Callback);
    }
}

// mutex, condition variable and flags for CLR's global events state
static std::mutex EventsMutex;
static std::condition_variable EventsConditionVar;
static uint32_t SystemEvents;
static bool WakeupPending;

bool Events_WakeupInitialize()
{
    return true;
}

void Events_WakeupSignal()
{
    {
        std::lock_guard<std::mutex> lock(EventsMutex);
        WakeupPending = true;
    }

    EventsConditionVar.notify_all();
}

void Events_WakeupWait(uint32_t timeoutMilliseconds)
{
    std::unique_lock<std::mutex> lock(EventsMutex);
    auto signalled = [] { return WakeupPending; };

    if (timeoutMilliseconds == EVENTS_TIMEOUT_INFINITE)
    {
        EventsConditionVar.wait(lock, signalled);
    }
    else
    {
        EventsConditionVar.wait_until(
            lock,
            std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMilliseconds),
            signalled);
    }

    WakeupPending = false;
}

bool Events_Initialize()
{
    Events_Initialize_Platform();

    std::lock_guard<std::mutex> lock(EventsMutex);

    SystemEvents = 0;

    return Events_WakeupInitialize();
}

bool Events_Uninitialize()
{
    std::lock_guard<std::mutex> lock(EventsMutex);

    SystemEvents = 0;

    return TRUE;
}

void Events_Set(UINT32 Events)
{
    {
        std::lock_guard<std::mutex> lock(EventsMutex);
        SystemEvents |= Events;
    }

    Events_WakeupSignal();
}

uint32_t Events_Get(UINT32 EventsOfInterest)
{
    std::lock_guard<std::mutex> lock(EventsMutex);

    auto retVal = SystemEvents & EventsOfInterest;
    SystemEvents &= ~EventsOfInterest;

    return retVal;
}

void Events_Clear(UINT32 Events)
{
    {
        std::lock_guard<std::mutex> lock(EventsMutex);
        SystemEvents &= ~Events;
    }

    Events_WakeupSignal();
}

uint32_t Events_MaskedRead(uint32_t Events)
{
    return SystemEvents & Events;
}

// blocks at most once, until a wake signal or the timeout
uint32_t Events_WaitForEvents(uint32_t powerLevel, uint32_t wakeupSystemEvents, uint32_t timeoutMilliseconds)
{
    (void)powerLevel;

    uint32_t events = Events_MaskedRead(wakeupSystemEvents);

    if (events || CLR_EE_DBG_IS(RebootPending) || CLR_EE_DBG_IS(ExitPending))
    {
        return events;
    }

    bool ranContinuation = false;

    while (HAL_CONTINUATION::Dequeue_And_Execute())
    {
        ranContinuation = true;
    }

    if (!ranContinuation)
    {
        Events_WakeupWait(timeoutMilliseconds);
    }

    return Events_MaskedRead(wakeupSystemEvents);
}

void Events_SetCallback(set_Event_Callback pfn, void *arg)
{
    (void)pfn;
    (void)arg;

    _ASSERTE(FALSE);
}

void FreeManagedEvent(uint8_t category, uint8_t subCategory, uint16_t data1, uint32_t data2)
{
    (void)category;
    (void)subCategory;
    (void)data1;
    (void)data2;

    // nothing to release in this platform
}
