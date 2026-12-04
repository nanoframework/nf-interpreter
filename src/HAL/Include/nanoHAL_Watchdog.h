//
// Copyright (c) .NET Foundation and Contributors
// Portions Copyright (c) Microsoft Corporation.  All rights reserved.
// See LICENSE file in the project root for full license information.
//
#ifndef NANOHAL_WATCHDOG_H
#define NANOHAL_WATCHDOG_H

#include <stdint.h>
#include <nanoWeak.h>   

#ifdef __cplusplus
extern "C" {
#endif
    //Watchdog functions
    void Watchdog_Init();
    void Watchdog_Reset();
    // longest time that can be slept without resetting the watchdog
    uint32_t Watchdog_GetMaxSleepMilliseconds();
#ifdef __cplusplus
}
#endif

#endif // NANOHAL_WATCHDOG_H
