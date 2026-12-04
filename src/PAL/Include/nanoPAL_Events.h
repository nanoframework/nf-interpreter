//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#ifndef NANOPAL_EVENTS_H
#define NANOPAL_EVENTS_H

#include <nanoHAL.h>
#include <nanoWeak.h>

typedef void (*set_Event_Callback)(void *);

#define EVENTS_TIMEOUT_INFINITE 0xFFFFFFFF

/////////////////////////////////////////////////////////////////////////////////////////////////////
// DEBUGGER HELPER                                                                                 //
// The line below is meant to be used as helper on checking that the execution engine is running.  //
// This can be inferred by checking if Events_WaitForEvents loop is running.                       //
// The implementation should is to be provided by each target at target_common.h.in                //
/////////////////////////////////////////////////////////////////////////////////////////////////////
#if defined(BUILD_RTM)
#undef EVENTS_HEART_BEAT
#define EVENTS_HEART_BEAT
#elif !defined(EVENTS_HEART_BEAT)
#define EVENTS_HEART_BEAT
#endif

#ifdef __cplusplus
extern "C"
{
#endif

    bool Events_Initialize();
    bool Events_Uninitialize();
    void Events_Set(uint32_t events);

    // destructive read system event flags
    uint32_t Events_Get(uint32_t eventsOfInterest);

    // non-destructive read system event flags
    uint32_t Events_MaskedRead(uint32_t eventsOfInterest);

    // blocks at most once, until a wake signal or the timeout (in milliseconds)
    // returns the requested events that are set (non-destructive read), which can be 0 even before the timeout
    uint32_t Events_WaitForEvents(uint32_t powerLevel, uint32_t wakeupSystemEvents, uint32_t timeoutMilliseconds);

    // wake primitive of the CLR thread, implemented by each platform
    bool Events_WakeupInitialize();
    void Events_WakeupSignal();
    void Events_WakeupWait(uint32_t timeoutMilliseconds);

    void Events_SetBoolTimer(bool *timerCompleteFlag, uint32_t millisecondsFromNow);
    void Events_SetCallback(set_Event_Callback pfn, void *arg);
    void FreeManagedEvent(uint8_t category, uint8_t subCategory, uint16_t data1, uint32_t data2);

    void PostManagedEvent(uint8_t category, uint8_t subCategory, uint16_t data1, uint32_t data2);

#ifdef __cplusplus
}
#endif

__inline uint32_t Events_WaitForEvents(uint32_t wakeupSystemEvents, uint32_t timeoutMilliseconds)
{
    return Events_WaitForEvents(SLEEP_LEVEL__SLEEP, wakeupSystemEvents, timeoutMilliseconds);
}

//--//

typedef void (*PALEVENTLISTENER)(uint32_t e, uint32_t param);

struct PalEventListener : public HAL_DblLinkedNode<PalEventListener>
{
    PALEVENTLISTENER m_palEventListener;
    uint32_t m_eventMask;
};

HRESULT PalEvent_Initialize();
HRESULT PalEvent_Uninitialize();
HRESULT PalEvent_Post(uint32_t e, uint32_t param);
HRESULT PalEvent_Enlist(PalEventListener *listener);

//--//

struct PalEventDriver
{
  public:
    HAL_DblLinkedList<PalEventListener> listenerList;

    static HRESULT Initialize();
    static HRESULT Uninitialize();
    static HRESULT PostEvent(uint32_t e, uint32_t param);
    static HRESULT EnlistListener(PalEventListener *listener);

  private:
    static bool s_initialized;
};

extern PalEventDriver g_palEventDriver;

#endif // NANOPAL_EVENTS_H
