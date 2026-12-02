//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

// AT25SF641 SPI flash driver for ORGPAL_PALTHREE (STM32F769ZI, SPI1).
//
// Provides the shared AT25SF641_* API declared in target_ext_flash.h.
// This implementation uses ChibiOS SPI (SPID1) and is shared between:
//   - The littlefs driver  (targets/ChibiOS/ORGPAL_PALTHREE/target_littlefs.c)
//   - The MCUboot porting layer (MCUboot/mcuboot_flash_map_boot.c)
//
// The DMA transfer buffer (dataBuffer_0) lives in the .nocache section to
// satisfy the Cortex-M7 D-cache / DMA coherency requirement.
//
// There are concurrency concerns in nanoCLR. Several threads reach this chip:
// - the CLR thread (littlefs FS0, in-field update sessions staging the MCUboot secondary slots)
// - WP receiver thread (image info / write / erase commands).
//
// The MCUboot bootloader is single-threaded and built without mutexes: there the lock compiles to
// nothing and mcuboot_ext_flash_init() starts SPI1 once.

#include <ch.h>
#include <hal.h>
#include <cache.h>
#include <string.h>
#include <nanoHAL_v2.h>

#include "target_ext_flash.h"

// AT25SF641 command bytes (internal to this translation unit)
#define READ_CMD              0x03U
#define BLOCK32_ERASE_CMD     0x52U
#define BLOCK64_ERASE_CMD     0xD8U
#define SECTOR_ERASE_CMD      0x20U
#define PAGE_PROG_CMD         0x02U
#define WRITE_ENABLE_CMD      0x06U
#define WRITE_DISABLE_CMD     0x04U
#define READ_STATUS_REG1_CMD  0x05U
#define WRITE_STATUS_REG1_CMD 0x01U
#define READ_STATUS_REG2_CMD  0x35U
#define WRITE_STATUS_REG2_CMD 0x31U
#define READ_ID_CMD           0x90U
#define READ_ID_CMD2          0x9FU
#define RESUME_DEEP_PD_CMD    0xABU
#define DEEP_POWER_DOWN_CMD   0xB9U

#define CS_SELECT   palClearPad(PAL_PORT(LINE_FLASH_SPI1_CS), PAL_PAD(LINE_FLASH_SPI1_CS))
#define CS_UNSELECT palSetPad(PAL_PORT(LINE_FLASH_SPI1_CS), PAL_PAD(LINE_FLASH_SPI1_CS))

#if CACHE_LINE_SIZE > 0
CC_ALIGN_DATA(CACHE_LINE_SIZE)
uint8_t dataBuffer_0[CACHE_SIZE_ALIGN(uint8_t, AT25SF641_PAGE_SIZE)] __attribute__((section(".nocache")));
#else
uint8_t dataBuffer_0[AT25SF641_PAGE_SIZE];
#endif

extern uint32_t HAL_GetTick(void);
extern void Watchdog_Reset(void);

// Checks the result of an SPI transfer.
// On failure (e.g. DMA error) unselects the chip and gets the SPI driver back to a usable state: after a DMA error the
// driver is left active, so the transfer is stopped. In the nanoCLR the driver is also stopped, the next
// ExtFlash_Lock() starts it again from scratch. The bootloader starts SPI1 only once, so there it's kept started.
static bool ExtFlash_Check(msg_t result)
{
    if (result == MSG_OK)
    {
        return true;
    }

    CS_UNSELECT;

    (void)spiStopTransfer(&SPID1, NULL);

#if !defined(NF_MCUBOOT_BOOTLOADER)
    spiStop(&SPID1);
#endif

    return false;
}

#if defined(NF_MCUBOOT_BOOTLOADER)

#define ExtFlash_Lock()                                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (0)
#define ExtFlash_Unlock()                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
    } while (0)

#else

#if !defined(CH_CFG_USE_MUTEXES) || (CH_CFG_USE_MUTEXES != TRUE) || !defined(SPI_USE_MUTUAL_EXCLUSION) ||              \
    (SPI_USE_MUTUAL_EXCLUSION != TRUE)
#error "AT25SF641 is shared between threads: CH_CFG_USE_MUTEXES and SPI_USE_MUTUAL_EXCLUSION must be TRUE"
#endif

// serialises every user of the chip (see the concurrency note at the top of the file)
static MUTEX_DECL(s_extFlashMutex);

static const SPIConfig s_extFlashSpiConfig = {
    .circular = false,
    .slave = false,
    .data_cb = NULL,
    .error_cb = NULL,
    .cr1 = 0U,
    .cr2 = SPI_CR2_DS_2 | SPI_CR2_DS_1 | SPI_CR2_DS_0};

// Completes an async transfer that the calling thread may still be holding SPI1 with (managed SPI, see cpu_spi.cpp),
// otherwise that thread would deadlock trying to acquire a bus that it already holds.
// Weak, so that builds without managed SPI support still link.
__attribute__((weak)) void CPU_SPI_CompleteAsyncTransfer(uint8_t busIndex)
{
    (void)busIndex;
}

static void ExtFlash_Lock(void)
{
    // SPI1 is bus index 0
    CPU_SPI_CompleteAsyncTransfer(0);

    chMtxLock(&s_extFlashMutex);

    spiAcquireBus(&SPID1);
    spiStart(&SPID1, &s_extFlashSpiConfig);
}

static void ExtFlash_Unlock(void)
{
    spiReleaseBus(&SPID1);
    chMtxUnlock(&s_extFlashMutex);
}

#endif // NF_MCUBOOT_BOOTLOADER

static bool WaitReady(void)
{
    uint32_t tickstart = HAL_GetTick();

    memset(dataBuffer_0, 0xFF, 1);

    dataBuffer_0[0] = READ_STATUS_REG1_CMD;
    cacheBufferFlush(dataBuffer_0, sizeof(dataBuffer_0));

    CS_SELECT;

    if (!ExtFlash_Check(spiSend(&SPID1, 1, dataBuffer_0)))
    {
        return false;
    }

    while (true)
    {
        if (!ExtFlash_Check(spiReceive(&SPID1, 1, dataBuffer_0)))
        {
            return false;
        }

        cacheBufferInvalidate(dataBuffer_0, sizeof(dataBuffer_0));

        if (!(dataBuffer_0[0] & AT25SF641_SR_BUSY))
        {
            break;
        }

        if ((HAL_GetTick() - tickstart) > HAL_SPI_TIMEOUT_DEFAULT_VALUE)
        {
            CS_UNSELECT;
            return false;
        }
    }

    CS_UNSELECT;

    return true;
}

static bool ReadUnlocked(uint8_t *buf, uint32_t addr, uint32_t size);

static bool IsBlankUnlocked(uint32_t addr, uint32_t size)
{
    uint8_t buf[AT25SF641_PAGE_SIZE];

    for (uint32_t end = addr + size; addr < end; addr += sizeof(buf))
    {
        if (!ReadUnlocked(buf, addr, sizeof(buf)))
        {
            return false;
        }

        for (uint32_t i = 0; i < sizeof(buf); i++)
        {
            if (buf[i] != 0xFF)
            {
                return false;
            }
        }
    }

    return true;
}

static bool EraseUnlocked(uint32_t addr, bool is32kBlock)
{
    if (IsBlankUnlocked(addr, is32kBlock ? AT25SF641_BLOCK32_SIZE : AT25SF641_SUBSECTOR_SIZE))
    {
        return true;
    }

    // send write enable
    dataBuffer_0[0] = WRITE_ENABLE_CMD;
    cacheBufferFlush(dataBuffer_0, sizeof(dataBuffer_0));

    CS_SELECT;
    if (!ExtFlash_Check(spiSend(&SPID1, 1, dataBuffer_0)))
    {
        return false;
    }
    CS_UNSELECT;

    // send erase command with 24-bit address
    dataBuffer_0[0] = is32kBlock ? BLOCK32_ERASE_CMD : SECTOR_ERASE_CMD;
    dataBuffer_0[1] = (uint8_t)(addr >> 16);
    dataBuffer_0[2] = (uint8_t)(addr >> 8);
    dataBuffer_0[3] = (uint8_t)addr;

    CS_SELECT;
    if (!ExtFlash_Check(spiSend(&SPID1, 4, dataBuffer_0)))
    {
        return false;
    }
    CS_UNSELECT;

    return WaitReady();
}

static bool ReadUnlocked(uint8_t *buf, uint32_t addr, uint32_t size)
{
    // send read command with 24-bit address; CS stays asserted for the data phase
    dataBuffer_0[0] = READ_CMD;
    dataBuffer_0[1] = (uint8_t)(addr >> 16);
    dataBuffer_0[2] = (uint8_t)(addr >> 8);
    dataBuffer_0[3] = (uint8_t)addr;

    CS_SELECT;
    if (!ExtFlash_Check(spiSend(&SPID1, 4, dataBuffer_0)))
    {
        return false;
    }

    // read in page-sized chunks through the DMA buffer for cache coherency
    uint32_t remaining = size;
    uint8_t *out = buf;

    while (remaining > 0)
    {
        uint32_t chunk = (remaining < AT25SF641_PAGE_SIZE) ? remaining : AT25SF641_PAGE_SIZE;

        if (!ExtFlash_Check(spiReceive(&SPID1, chunk, dataBuffer_0)))
        {
            return false;
        }

        cacheBufferInvalidate(dataBuffer_0, sizeof(dataBuffer_0));
        memcpy(out, dataBuffer_0, chunk);

        out += chunk;
        remaining -= chunk;
    }

    CS_UNSELECT;

    return true;
}

static bool WriteUnlocked(const uint8_t *buf, uint32_t addr, uint32_t size)
{
    uint32_t writeSize;
    uint32_t address = addr;

    while (size > 0)
    {
        // send write enable
        dataBuffer_0[0] = WRITE_ENABLE_CMD;
        cacheBufferFlush(dataBuffer_0, sizeof(dataBuffer_0));

        CS_SELECT;
        if (!ExtFlash_Check(spiSend(&SPID1, 1, dataBuffer_0)))
        {
            return false;
        }
        CS_UNSELECT;

        // clamp to the remaining space in the current page
        writeSize = AT25SF641_PAGE_SIZE - (address % AT25SF641_PAGE_SIZE);
        if (writeSize > size)
        {
            writeSize = size;
        }

        dataBuffer_0[0] = PAGE_PROG_CMD;
        dataBuffer_0[1] = (uint8_t)(address >> 16);
        dataBuffer_0[2] = (uint8_t)(address >> 8);
        // when writing a full page the LSB wraps to 0 per the AT25SF641 protocol
        dataBuffer_0[3] = (uint8_t)(writeSize == AT25SF641_PAGE_SIZE ? address & 0xFFFFFF00U : address);

        CS_SELECT;
        if (!ExtFlash_Check(spiSend(&SPID1, 4, dataBuffer_0)))
        {
            return false;
        }

        memcpy(dataBuffer_0, buf, writeSize);

        if (!ExtFlash_Check(spiSend(&SPID1, writeSize, dataBuffer_0)))
        {
            return false;
        }
        CS_UNSELECT;

        if (!WaitReady())
        {
            return false;
        }

        address += writeSize;
        buf += writeSize;
        size -= writeSize;
    }

    return true;
}

static bool InitUnlocked(void)
{
    // resume from deep power down; required to make the device functional after sleep
    dataBuffer_0[0] = RESUME_DEEP_PD_CMD;

    CS_SELECT;
    if (!ExtFlash_Check(spiSend(&SPID1, 1, dataBuffer_0)))
    {
        return false;
    }
    CS_UNSELECT;

    // from AT25SF641 datasheet: device needs time to become fully responsive
    dataBuffer_0[0] = READ_ID_CMD2;
    chThdSleepMilliseconds(10);

    CS_SELECT;
    if (!ExtFlash_Check(spiSend(&SPID1, 1, dataBuffer_0)))
    {
        return false;
    }
    if (!ExtFlash_Check(spiReceive(&SPID1, 3, dataBuffer_0)))
    {
        return false;
    }
    CS_UNSELECT;

    // verify JEDEC ID (constants from AT25SF641 datasheet, ID Definitions table)
    ASSERT(dataBuffer_0[0] == AT25SF641_MANUFACTURER_ID);
    ASSERT(dataBuffer_0[1] == AT25SF641_DEVICE_ID1);
    ASSERT(dataBuffer_0[2] == AT25SF641_DEVICE_ID2);

    return (dataBuffer_0[0] == AT25SF641_MANUFACTURER_ID) && (dataBuffer_0[1] == AT25SF641_DEVICE_ID1) &&
           (dataBuffer_0[2] == AT25SF641_DEVICE_ID2);
}

bool AT25SF641_Init(void)
{
    ExtFlash_Lock();

    bool ok = InitUnlocked();

    ExtFlash_Unlock();

    return ok;
}

bool AT25SF641_Erase(uint32_t addr, bool is32kBlock)
{
    ExtFlash_Lock();

    bool ok = EraseUnlocked(addr, is32kBlock);

    ExtFlash_Unlock();

    return ok;
}

bool AT25SF641_Read(uint8_t *buf, uint32_t addr, uint32_t size)
{
    ExtFlash_Lock();

    bool ok = ReadUnlocked(buf, addr, size);

    ExtFlash_Unlock();

    return ok;
}

bool AT25SF641_Write(const uint8_t *buf, uint32_t addr, uint32_t size)
{
    ExtFlash_Lock();

    bool ok = WriteUnlocked(buf, addr, size);

    ExtFlash_Unlock();

    return ok;
}

bool AT25SF641_EraseChip(void)
{
    for (uint32_t i = 0; i < AT25SF641_FLASH_SIZE / AT25SF641_BLOCK32_SIZE; i++)
    {
        if (!AT25SF641_Erase(i * AT25SF641_BLOCK32_SIZE, true))
        {
            return false;
        }

        Watchdog_Reset();
    }

    return true;
}
