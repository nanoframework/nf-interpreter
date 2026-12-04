//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#ifndef TARGET_HAL_TIME_H
#define TARGET_HAL_TIME_H

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>

#define HAL_Time_CurrentSysTicks xTaskGetTickCount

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

#ifdef __cplusplus
}
#endif

#define ESP32_TICKS_PER_MS(x) ((x * (uint64_t)configTICK_RATE_HZ) / 1000)

#endif // TARGET_HAL_TIME_H
