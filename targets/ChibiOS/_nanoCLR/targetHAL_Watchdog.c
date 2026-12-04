//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#include <ch.h>
#include <hal.h>
#include <targetHAL_Watchdog.h>
#include <target_common.h>

#if defined(IWATCHDOG_TIMEOUT_MILLIS)
// timeout actually programmed in the peripheral, which can be shorter than the requested one
static uint32_t watchdogTimeoutMillis = IWATCHDOG_TIMEOUT_MILLIS;
#endif

#if defined(RP2040) || defined(RP2350)

// RP2040/RP2350 watchdog implementation
// The RP2040 watchdog timer counts down and resets the chip when it reaches zero.
// A tick rate of 1 MHz gives 1 microsecond per tick.

static WDGConfig wdgConfig = {0};

void Watchdog_Init()
{
    // RP2040 watchdog reload value is in microseconds at 1 MHz tick rate
    // Set to IWATCHDOG_TIMEOUT_MILLIS converted to microseconds
#if defined(IWATCHDOG_TIMEOUT_MILLIS)
    wdgConfig.rlr = IWATCHDOG_TIMEOUT_MILLIS * 1000U;

    if (watchdogTimeoutMillis > WATCHDOG_CTRL_TIME / 2000U)
    {
        watchdogTimeoutMillis = WATCHDOG_CTRL_TIME / 2000U;
    }
#else
    // Default 10 second timeout
    wdgConfig.rlr = 10000U * 1000U;
#endif

    wdgStart(&WDGD1, &wdgConfig);
}

void Watchdog_Reset()
{
    wdgReset(&WDGD1);
}

#else // STM32 targets

// Watchdog configuration structure required by ChibiOS
#if (STM32_IWDG_IS_WINDOWED == TRUE)
static WDGConfig wdgConfig = {STM32_IWDG_PR_256, STM32_IWDG_RL(0xFFF), 0x0FFF}; // default is max
#else
static WDGConfig wdgConfig = {STM32_IWDG_PR_256, STM32_IWDG_RL(0xFFF)}; // default is max
#endif

//  Method to initialize the watchdog. In ChibiOS, the watchdog sub-system is
//  initialized when halInit() is called. In this method, we perform
//  further specific initializations and also start the watchdog
void Watchdog_Init()
{
    // setup required watchdog timeout...(for IWATCHDOG_TIMEOUT_MILLIS)
    // There are minor variations in STM32 LSI clock across models (e.g STM32F091 has 40KHz LSI
    // and STM32F401 has 32 KHz). Also, across the same model, due to manufacturing differences
    // the LSI clock has a minimum and maximum range. Therefore, the timeout is always an approximation
    // and not exact

    uint32_t ticksForTimeout = 0;

    uint16_t prescaler[] = {
        STM32_IWDG_PR_4,
        STM32_IWDG_PR_8,
        STM32_IWDG_PR_16,
        STM32_IWDG_PR_32,
        STM32_IWDG_PR_64,
        STM32_IWDG_PR_128,
        STM32_IWDG_PR_256};

    uint8_t length = (sizeof(prescaler) / sizeof(prescaler[0]));

    uint16_t divisor = 4;

#if defined(STM32H7XX)
    uint32_t lsiClock = STM32_LSI_CK;
#else
    uint32_t lsiClock = STM32_LSICLK;
#endif

    for (uint8_t index = 0; index < length; index++)
    {
        divisor = 4 << prescaler[index];

        // multiply by the timeout in milliseconds before dividing by 1000 to keep timeouts that aren't whole seconds
        // 64 bits intermediate result to prevent overflow
        uint64_t ticks = ((uint64_t)(lsiClock / divisor) * IWATCHDOG_TIMEOUT_MILLIS) / 1000U;

        // need at least one tick (reload value is the number of ticks minus 1)
        if (ticks == 0)
        {
            continue;
        }

        if (ticks - 1 <= 0xFFF)
        {
            // the max reload register value
            ticksForTimeout = (uint32_t)(ticks - 1);

            wdgConfig.pr = prescaler[index];
            wdgConfig.rlr = ticksForTimeout;
            break;
        }
    }

    wdgStart(&WDGD1, &wdgConfig);

#if defined(IWATCHDOG_TIMEOUT_MILLIS)
    uint32_t programmedMillis = (uint32_t)(((uint64_t)(wdgConfig.rlr + 1) * (4U << wdgConfig.pr) * 1000U) / lsiClock);

    if (programmedMillis < watchdogTimeoutMillis)
    {
        watchdogTimeoutMillis = programmedMillis;
    }
#endif

#if !defined(BUILD_RTM)
    // these are required to stop the watchdog peripheral when stopping the core
    // useful for debugging without the watchdog triggering

#if defined(STM32L4XX)
    DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_IWDG_STOP;
    DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_WWDG_STOP;
#elif defined(STM32H7XX)
    DBGMCU->APB4FZ1 |= DBGMCU_APB4FZ1_DBG_IWDG1;
    DBGMCU->APB3FZ1 |= DBGMCU_APB3FZ1_DBG_WWDG1;
#else
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_IWDG_STOP;
    DBGMCU->APB1FZ |= DBGMCU_APB1_FZ_DBG_WWDG_STOP;
#endif

#endif
}

//  Reset the watchdog. If not done within the timout period,
//  the watchdog will trigger and MCU will reset
void Watchdog_Reset()
{
    wdgReset(&WDGD1);
}

#endif // RP2040 || RP2350

#if defined(IWATCHDOG_TIMEOUT_MILLIS)
// half of the timeout, to cover the tolerance of the watchdog clock
uint32_t Watchdog_GetMaxSleepMilliseconds()
{
    return watchdogTimeoutMillis / 2;
}
#endif
