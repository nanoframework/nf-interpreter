//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <esp32_idf.h>

#include <nanoCLR_Application.h>
#include <nanoHAL_v2.h>

extern void Target_PowerManagementInit(bool enableLightSleep);

void CLRStartupThread(void const *argument)
{
    CLR_SETTINGS *clrSettings = (CLR_SETTINGS *)argument;

    nanoHAL_Initialize_C();

    Target_PowerManagementInit(CONFIG_NF_ESP32_AUTO_LIGHT_SLEEP);

    ClrStartup(*clrSettings);

    // nothing to deinitialize or cleanup, so it's safe to return
}
