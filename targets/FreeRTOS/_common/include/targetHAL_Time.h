//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#ifndef TARGET_HAL_TIME_H
#define TARGET_HAL_TIME_H

#include <FreeRTOS.h>
#include <task.h>

#define HAL_Time_CurrentSysTicks xTaskGetTickCount

// because HAL_Time_SysTicksToTime needs to be called from C we need a proxy to allow it to be called from 'C' code
#ifdef __cplusplus
extern "C"
{
#endif

    // Converts FreeRTOS Tickcount to .NET ticks (100 nanoseconds)
    inline __attribute__((always_inline)) uint64_t HAL_Time_SysTicksToTime(uint64_t sysTicks)
    {
        return (10000000 % configTICK_RATE_HZ) == 0 ? sysTicks * (uint64_t)(10000000 / configTICK_RATE_HZ)
                                                    : (sysTicks * 10000000) / configTICK_RATE_HZ;
    }

    inline __attribute__((always_inline)) uint64_t HAL_Time_SysTicksToTime_C(uint64_t sysTicks)
    {
        return HAL_Time_SysTicksToTime(sysTicks);
    }

#ifdef __cplusplus
}
#endif

#endif // TARGET_HAL_TIME_H
