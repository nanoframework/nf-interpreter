//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoPAL_Events.h>
#include <nanoCLR_Runtime.h>
#include <nanoPAL.h>

#include "FreeRTOS.h"
#include "timers.h"
#include "semphr.h"

// timer for bool events
static TimerHandle_t boolEventsTimer;

static void local_Events_SetBoolTimer_Callback(TimerHandle_t xTimer);

static SemaphoreHandle_t wakeupSemaphore = nullptr;

bool Events_WakeupInitialize()
{
    // never deleted, as it can be signalled at any time
    if (wakeupSemaphore == nullptr)
    {
        wakeupSemaphore = xSemaphoreCreateBinary();
    }

    return wakeupSemaphore != nullptr;
}

void Events_WakeupSignal()
{
    if (wakeupSemaphore == nullptr)
    {
        return;
    }

    if (xPortIsInsideInterrupt() == pdTRUE)
    {
        BaseType_t higherPriorityTaskWoken = pdFALSE;

        xSemaphoreGiveFromISR(wakeupSemaphore, &higherPriorityTaskWoken);
        portYIELD_FROM_ISR(higherPriorityTaskWoken);
    }
    else
    {
        xSemaphoreGive(wakeupSemaphore);
    }
}

void Events_WakeupWait(uint32_t timeoutMilliseconds)
{
    TickType_t delay = portMAX_DELAY;

    if (timeoutMilliseconds != EVENTS_TIMEOUT_INFINITE)
    {
        uint64_t ticks = ((uint64_t)timeoutMilliseconds * configTICK_RATE_HZ + 999) / 1000;

        delay = ticks >= portMAX_DELAY ? portMAX_DELAY - 1 : (TickType_t)ticks;
    }

    if (wakeupSemaphore == nullptr)
    {
        vTaskDelay(1);
        return;
    }

    (void)xSemaphoreTake(wakeupSemaphore, delay);
}

bool Events_Initialize_Platform()
{
    if (!Events_WakeupInitialize())
    {
        return false;
    }

    boolEventsTimer = xTimerCreate("boolEventsTimer", 10, pdFALSE, (void *)0, local_Events_SetBoolTimer_Callback);

    return true;
}

bool Events_Uninitialize_Platform()
{
    xTimerDelete(boolEventsTimer, 0);

    return true;
}

static void local_Events_SetBoolTimer_Callback(TimerHandle_t xTimer)
{
    NATIVE_PROFILE_PAL_EVENTS();
    bool *timerCompleteFlag = (bool *)pvTimerGetTimerID(xTimer);
    *timerCompleteFlag = true;
}

void Events_SetBoolTimer(bool *timerCompleteFlag, uint32_t millisecondsFromNow)
{
    NATIVE_PROFILE_PAL_EVENTS();

    // we assume only 1 can be active, abort previous just in case
    xTimerStop(boolEventsTimer, 0);

    if (timerCompleteFlag != nullptr)
    {
        vTimerSetTimerID(boolEventsTimer, (void *)timerCompleteFlag);
        xTimerChangePeriod(boolEventsTimer, millisecondsFromNow / portTICK_PERIOD_MS, 0);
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
