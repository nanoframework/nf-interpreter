//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <thread>

#include <nanoCLR_Types.h>
#include <nanoHAL_Time.h>

void HAL_Time_Sleep_MicroSeconds(unsigned int uSec)
{
    std::this_thread::sleep_for(std::chrono::microseconds(uSec));
}

void HAL_Time_Sleep_MicroSeconds_InterruptEnabled(unsigned int uSec)
{
    std::this_thread::sleep_for(std::chrono::microseconds(uSec));
}

uint64_t HAL_Time_CurrentSysTicks()
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);

    // Convert to .NET ticks (100ns units).
    return (static_cast<uint64_t>(ts.tv_sec) * 10000000ULL) + (static_cast<uint64_t>(ts.tv_nsec) / 100ULL);
}

// Converts CMSIS/monotonic sysTicks to .NET ticks (100 nanoseconds).
// For the POSIX host, sysTicks are already 100ns units so we pass through.
uint64_t HAL_Time_SysTicksToTime(uint64_t sysTicks)
{
    return sysTicks;
}

uint64_t HAL_Time_CurrentDateTime(bool datePartOnly)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    
    // Offset between Windows FILETIME epoch (1601-01-01) and Unix epoch (1970-01-01)
    // in 100-nanosecond units. TIME_UNIX_EPOCH_AS_TICKS is defined in nanoHAL_Time.h.
    uint64_t ticks = TIME_UNIX_EPOCH_AS_TICKS + static_cast<uint64_t>(ts.tv_sec) * 10000000ULL +
                     static_cast<uint64_t>(ts.tv_nsec) / 100ULL;

    if (datePartOnly)
    {
        // Truncate to start of UTC day (86400 s * 10 000 000 ticks/s)
        ticks -= ticks % (864000000000ULL);
    }
    return ticks;
}

// ------------------------------------------------------------------
// PAL Time — POSIX stub (no platform timer hardware to initialise).
// ------------------------------------------------------------------

extern "C" HRESULT Time_Initialize()
{
    return S_OK;
}

extern "C" HRESULT Time_Uninitialize()
{
    return S_OK;
}
