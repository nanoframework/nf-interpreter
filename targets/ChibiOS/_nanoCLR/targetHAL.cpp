//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <ch.h>
#include <hal.h>
#include <nanoPAL.h>
#include <nanoHAL_Time.h>
#include <nanoHAL_Types.h>
#include <target_platform.h>
#include <nanoPAL_Events.h>
#include <nanoPAL_BlockStorage.h>
#include <nanoHAL_ConfigurationManager.h>
#include <nanoHAL_StorageOperation.h>
#include <WireProtocol_Transport.h>
#include <nanoHAL_Graphics.h>

#if (HAL_USE_CAN == TRUE)
#include <nf_device_can_native_target.h>
#endif
#if (HAL_USE_I2C == TRUE)
#include <sys_dev_i2c_native_target.h>
#endif
#if (HAL_USE_SPI == TRUE)
#include <sys_dev_spi_native_target.h>
#endif
#if (HAL_USE_UART == TRUE)
#include <sys_io_ser_native_target.h>
#endif

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
#include <MCUboot_UpdateSession.h>
#endif

//
//  Reboot handlers clean up on reboot
//
static ON_SOFT_REBOOT_HANDLER s_rebootHandlers[16] = {
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr};

void HAL_AddSoftRebootHandler(ON_SOFT_REBOOT_HANDLER handler)
{
    for (unsigned int i = 0; i < ARRAYSIZE(s_rebootHandlers); i++)
    {
        if (s_rebootHandlers[i] == nullptr)
        {
            s_rebootHandlers[i] = handler;
            return;
        }
        else if (s_rebootHandlers[i] == handler)
        {
            return;
        }
    }
}

// because nanoHAL_Initialize/Uninitialize needs to be called in both C and C++ we need a proxy to allow it to be called
// in 'C'
extern "C"
{

    void nanoHAL_Initialize_C()
    {
        nanoHAL_Initialize();
    }

    void nanoHAL_Uninitialize_C(bool isPoweringDown)
    {
        nanoHAL_Uninitialize(isPoweringDown);
    }

}

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT

void Ifu_SessionLock(void)
{
    chSysLock();
}

void Ifu_SessionUnlock(void)
{
    chSysUnlock();
}

#endif

void nanoHAL_Initialize()
{
#if !defined(BUILD_RTM)
    // keep the debugger connection while the core is sleeping
#if defined(DBGMCU_CR_DBG_SLEEP)
    DBGMCU->CR |= DBGMCU_CR_DBG_SLEEP;
#elif defined(DBGMCU_CR_DBG_SLEEPD1)
    DBGMCU->CR |= DBGMCU_CR_DBG_SLEEPD1;
#endif
#endif

    HAL_CONTINUATION::InitializeList();
    HAL_COMPLETION ::InitializeList();

    BlockStorageList_Initialize();

    // initialize block storage devices
    BlockStorage_AddDevices();

    BlockStorageList_InitializeDevices();

    FS_Initialize();
    FileSystemVolumeList::Initialize();
    FS_AddVolumes();
    FileSystemVolumeList::InitializeVolumes();

    // clear managed heap region
    unsigned char *heapStart = nullptr;
    unsigned int heapSize = 0;

    ::HeapLocation(heapStart, heapSize);
    memset(heapStart, 0, heapSize);

    ConfigurationManager_Initialize();

    Events_Initialize();

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
    Ifu_SessionResetAll();
#endif

    CPU_GPIO_Initialize();

#if (HAL_USE_CAN == TRUE)

#if defined(STM32_CAN_USE_CAN1) && (STM32_CAN_USE_CAN1 == TRUE)
    memset(&Can1_PAL, 0, sizeof(Can1_PAL));
#endif
#if (STM32_CAN_USE_CAN2) && (STM32_CAN_USE_CAN2 == TRUE)
    memset(&Can2_PAL, 0, sizeof(Can2_PAL));
#endif
#if (STM32_CAN_USE_CAN3) && (STM32_CAN_USE_CAN3 == TRUE)
    memset(&Can3_PAL, 0, sizeof(Can3_PAL));
#endif

#endif

#if (HAL_USE_I2C == TRUE)

#if defined(STM32_I2C_USE_I2C1) && (STM32_I2C_USE_I2C1 == TRUE)
    memset(&I2C1_PAL, 0, sizeof(I2C1_PAL));
#endif
#if defined(STM32_I2C_USE_I2C2) && (STM32_I2C_USE_I2C2 == TRUE)
    memset(&I2C2_PAL, 0, sizeof(I2C2_PAL));
#endif
#if defined(STM32_I2C_USE_I2C3) && (STM32_I2C_USE_I2C3 == TRUE)
    memset(&I2C3_PAL, 0, sizeof(I2C3_PAL));
#endif
#if defined(STM32_I2C_USE_I2C4) && (STM32_I2C_USE_I2C4 == TRUE)
    memset(&I2C4_PAL, 0, sizeof(I2C4_PAL));
#endif

#endif

#if (HAL_USE_SPI == TRUE)
    nanoSPI_Initialize();
#endif

#if (HAL_USE_UART == TRUE)

#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART1) && (NF_SERIAL_COMM_STM32_UART_USE_USART1 == TRUE)
    memset(&Uart1_PAL, 0, sizeof(Uart1_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART2) && (NF_SERIAL_COMM_STM32_UART_USE_USART2 == TRUE)
    memset(&Uart2_PAL, 0, sizeof(Uart2_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART3) && (NF_SERIAL_COMM_STM32_UART_USE_USART3 == TRUE)
    memset(&Uart3_PAL, 0, sizeof(Uart3_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART4) && (NF_SERIAL_COMM_STM32_UART_USE_UART4 == TRUE)
    memset(&Uart4_PAL, 0, sizeof(Uart4_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART5) && (NF_SERIAL_COMM_STM32_UART_USE_UART5 == TRUE)
    memset(&Uart5_PAL, 0, sizeof(Uart5_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART6) && (NF_SERIAL_COMM_STM32_UART_USE_USART6 == TRUE)
    memset(&Uart6_PAL, 0, sizeof(Uart6_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART7) && (NF_SERIAL_COMM_STM32_UART_USE_UART7 == TRUE)
    memset(&Uart7_PAL, 0, sizeof(Uart7_PAL));
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART8) && (NF_SERIAL_COMM_STM32_UART_USE_UART8 == TRUE)
    memset(&Uart8_PAL, 0, sizeof(Uart8_PAL));
#endif

#endif

#if (NANOCLR_GRAPHICS == TRUE)
    DisplayInterfaceConfig config; // not used for DSI display
    g_DisplayInterface.Initialize(config);
    g_DisplayDriver.Initialize();

    // g_TouchInterface.Initialize();
    // g_TouchDevice.Initialize();

    // PalEvent_Initialize();
    // Gesture_Initialize();
    // Ink_Initialize();
#endif

    // Initialise Network Stack
    Network_Initialize();

#if CONFIG_NF_WP_CHANNEL_NETWORK
    // Start Wire Protocol over network (listener and discovery)
    WP_Network_Initialize();
#endif
}

void nanoHAL_Uninitialize(bool isPoweringDown)
{
    (void)isPoweringDown;

    // process Reboot Handlers
    for (size_t i = 0; i < ARRAYSIZE(s_rebootHandlers); i++)
    {
        if (s_rebootHandlers[i] != nullptr)
        {
            s_rebootHandlers[i]();
        }
        else
        {
            break;
        }
    }

#if defined(CONFIG_NF_FEATURE_HAS_MCUBOOT) && CONFIG_NF_FEATURE_HAS_MCUBOOT
    Ifu_SessionResetAll();
#endif

    SOCKETS_CloseConnections();

#if !defined(HAL_REDUCESIZE)
    // TODO need to call this but it's preventing the debug session from starting
    // Network_Uninitialize();
#endif

    FileSystemVolumeList::UninitializeVolumes();

    BlockStorageList_UnInitializeDevices();

    // need to be sure that:
    // - all mutexes for drivers that use them are released
    // - all drivers are stopped

#if (HAL_USE_SPI == TRUE)
    nanoSPI_Uninitialize();
#endif

#if (HAL_USE_CAN == TRUE)

#if defined(STM32_CAN_USE_CAN1) && (STM32_CAN_USE_CAN1 == TRUE)
    canStop(&CAND1);
#endif
#if (STM32_CAN_USE_CAN2) && (STM32_CAN_USE_CAN2 == TRUE)
    canStop(&CAND2);
#endif
#if (STM32_CAN_USE_CAN3) && (STM32_CAN_USE_CAN3 == TRUE)
    canStop(&CAND3);
#endif

#endif

#if (HAL_USE_I2C == TRUE)

#if defined(STM32_I2C_USE_I2C1) && (STM32_I2C_USE_I2C1 == TRUE)
    i2cReleaseBus(&I2CD1);
    i2cStop(&I2CD1);
#endif
#if defined(STM32_I2C_USE_I2C2) && (STM32_I2C_USE_I2C2 == TRUE)
    i2cReleaseBus(&I2CD2);
    i2cStop(&I2CD2);
#endif
#if defined(STM32_I2C_USE_I2C3) && (STM32_I2C_USE_I2C3 == TRUE)
    i2cReleaseBus(&I2CD3);
    i2cStop(&I2CD3);
#endif
#if defined(STM32_I2C_USE_I2C4) && (STM32_I2C_USE_I2C4 == TRUE)
    i2cReleaseBus(&I2CD4);
    i2cStop(&I2CD4);
#endif

#endif

#if (HAL_USE_SPI == TRUE)
    nanoSPI_Uninitialize();
#endif

#if (HAL_USE_UART == TRUE)

#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART1) && (NF_SERIAL_COMM_STM32_UART_USE_USART1 == TRUE)
    uartReleaseBus(&UARTD1);
    uartStop(&UARTD1);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART2) && (NF_SERIAL_COMM_STM32_UART_USE_USART2 == TRUE)
    uartReleaseBus(&UARTD2);
    uartStop(&UARTD2);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART3) && (NF_SERIAL_COMM_STM32_UART_USE_USART3 == TRUE)
    uartReleaseBus(&UARTD3);
    uartStop(&UARTD3);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART4) && (NF_SERIAL_COMM_STM32_UART_USE_UART4 == TRUE)
    uartReleaseBus(&UARTD4);
    uartStop(&UARTD4);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART5) && (NF_SERIAL_COMM_STM32_UART_USE_UART5 == TRUE)
    uartReleaseBus(&UARTD5);
    uartStop(&UARTD5);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_USART6) && (NF_SERIAL_COMM_STM32_UART_USE_USART6 == TRUE)
    uartReleaseBus(&UARTD6);
    uartStop(&UARTD6);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART7) && (NF_SERIAL_COMM_STM32_UART_USE_UART7 == TRUE)
    uartReleaseBus(&UARTD7);
    uartStop(&UARTD7);
#endif
#if defined(NF_SERIAL_COMM_STM32_UART_USE_UART8) && (NF_SERIAL_COMM_STM32_UART_USE_UART8 == TRUE)
    uartReleaseBus(&UARTD8);
    uartStop(&UARTD8);
#endif

#endif

    CPU_GPIO_Uninitialize();

    Events_Uninitialize();

    HAL_CONTINUATION::Uninitialize();
    HAL_COMPLETION ::Uninitialize();
}
