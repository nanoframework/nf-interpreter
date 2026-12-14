//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

// target_os.h stub for the standalone MCUboot bootloader binary.
//
// nanoHAL_Boot.c (the boot clipboard shared with nanoBooter and nanoCLR) needs the symbols that the nanoCLR build gets
// from the generated target_os.h. The bootloader doesn't go through that pipeline, so they are provided here.

#ifndef TARGET_OS_H
#define TARGET_OS_H

#define CONFIG_RTOS                     "ChibiOS"
#define CONFIG_RTOS_CHIBIOS             1
#define CONFIG_NF_FEATURE_HAS_MCUBOOT   1
#define CONFIG_NF_TARGET_HAS_NANOBOOTER 0

#define VERSION_MAJOR    NF_NANOMCUBOOT_VERSION_MAJOR
#define VERSION_MINOR    NF_NANOMCUBOOT_VERSION_MINOR
#define VERSION_BUILD    NF_NANOMCUBOOT_VERSION_BUILD
#define VERSION_REVISION NF_NANOMCUBOOT_VERSION_REVISION

#endif // TARGET_OS_H
