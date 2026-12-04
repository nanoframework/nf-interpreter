//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <nanoHAL_v2.h>
#include "MIMXRT1062.h"

inline void CPU_Reset()
{
    NVIC_SystemReset();
};

inline bool CPU_IsSoftRebootSupported()
{
    return true;
};

void CPU_SetPowerMode(PowerLevel_type powerLevel)
{
    //TODO power modes support
    (void)powerLevel;
}
