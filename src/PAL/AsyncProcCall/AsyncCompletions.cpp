//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//

#include "stdafx.h"

#include <nanoPAL.h>

HAL_DblLinkedList<HAL_CONTINUATION> g_HAL_Completion_List;
extern HAL_DblLinkedList<HAL_CONTINUATION> g_HAL_Continuation_List;

/***************************************************************************/

void HAL_COMPLETION::Execute()
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();

#if defined(_DEBUG)
    this->Start_RTC_Ticks = 0;
#endif

    if (this->ExecuteInISR)
    {
        HAL_CONTINUATION *cont = this;

        cont->Execute();
    }
    else
    {
        this->Enqueue();
    }
}

//--//

void HAL_COMPLETION::InitializeList()
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();
    g_HAL_Completion_List.Initialize();
}

//--//

void HAL_COMPLETION::DequeueAndExec()
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();

    bool expired = false;

    while (true)
    {
        HAL_COMPLETION *ptr;
        bool executeInIsr = false;

        GLOBAL_LOCK();

        ptr = (HAL_COMPLETION *)g_HAL_Completion_List.FirstNode();

        if (ptr->Next() == nullptr || HAL_Time_CurrentSysTicks() < ptr->EventTimeTicks)
        {
            ptr = nullptr;
        }
        else
        {
            ptr->Unlink();

#if defined(_DEBUG)
            ptr->EventTimeTicks = 0;
            ptr->Start_RTC_Ticks = 0;
#endif // defined(_DEBUG)

            executeInIsr = ptr->ExecuteInISR;

            // link while still locked, so a concurrent Abort() can't miss it
            if (!executeInIsr && ptr->GetEntryPoint() != nullptr)
            {
                g_HAL_Continuation_List.LinkAtBack(ptr);
            }
        }

        GLOBAL_UNLOCK();

        if (ptr == nullptr)
        {
            break;
        }

        expired = true;

        if (executeInIsr)
        {
            ((HAL_CONTINUATION *)ptr)->Execute();
        }
    }

    {
        GLOBAL_LOCK();

        HAL_COMPLETION *head = (HAL_COMPLETION *)g_HAL_Completion_List.FirstNode();

        Time_SetCompare(head->Next() ? head->EventTimeTicks : HAL_COMPLETION_IDLE_VALUE);

        GLOBAL_UNLOCK();
    }

    if (expired)
    {
        Events_Set(SYSTEM_EVENT_FLAG_SYSTEM_TIMER);
    }
}

//--//

void HAL_COMPLETION::EnqueueTicks(uint64_t eventTimeTicks)
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();
    ASSERT(eventTimeTicks != 0);

    this->EventTimeTicks = eventTimeTicks;

#if defined(_DEBUG)
    this->Start_RTC_Ticks = HAL_Time_CurrentSysTicks();
#endif

    GLOBAL_LOCK();

    HAL_COMPLETION *ptr = (HAL_COMPLETION *)g_HAL_Completion_List.FirstNode();
    HAL_COMPLETION *ptrNext;

    // If not empty list the find position in Completion list based on time
    // If empty just add at head.
    if (!g_HAL_Completion_List.IsEmpty())
    {
        do
        {
            ptrNext = (HAL_COMPLETION *)ptr->Next();

            if (eventTimeTicks < ptr->EventTimeTicks)
            {
                break;
            }

            ptr = ptrNext;
        } while (ptr);
    }

    g_HAL_Completion_List.InsertBeforeNode(ptr, this);

    if (this == g_HAL_Completion_List.FirstNode())
    {
        Time_SetCompare(eventTimeTicks);
    }

    GLOBAL_UNLOCK();
}

void HAL_COMPLETION::EnqueueDelta64(uint64_t uSecFromNow)
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();

    // grab time first to be closest to now as possible from when this function was called
    uint64_t now = HAL_Time_CurrentSysTicks();
    uint64_t eventTimeTicks = CPU_MillisecondsToTicks((uSecFromNow + 999) / 1000);

    EnqueueTicks(now + eventTimeTicks);
}

void HAL_COMPLETION::EnqueueDelta(uint32_t uSecFromNow)
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();

    EnqueueDelta64((uint64_t)uSecFromNow);
}

//--//

void HAL_COMPLETION::Abort()
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();

    GLOBAL_LOCK();

    HAL_COMPLETION *firstNode = (HAL_COMPLETION *)g_HAL_Completion_List.FirstNode();

    this->Unlink();

#if defined(_DEBUG)
    this->Start_RTC_Ticks = 0;
#endif

    if (firstNode == this)
    {
        uint64_t nextTicks;

        if (g_HAL_Completion_List.IsEmpty())
        {
            //
            // In case there's no other request to serve, set the next interrupt to be 356 years since last powerup
            // (@25kHz).
            //
            nextTicks = HAL_COMPLETION_IDLE_VALUE;
        }
        else
        {
            firstNode = (HAL_COMPLETION *)g_HAL_Completion_List.FirstNode();

            nextTicks = firstNode->EventTimeTicks;
        }

        Time_SetCompare(nextTicks);
    }

    GLOBAL_UNLOCK();
}

//--//

void HAL_COMPLETION::Uninitialize()
{
    NATIVE_PROFILE_PAL_ASYNC_PROC_CALL();

    HAL_COMPLETION *ptr;

    GLOBAL_LOCK();

    while (TRUE)
    {
        ptr = (HAL_COMPLETION *)g_HAL_Completion_List.ExtractFirstNode();

        if (!ptr)
        {
            break;
        }
    }

    GLOBAL_UNLOCK();
}
