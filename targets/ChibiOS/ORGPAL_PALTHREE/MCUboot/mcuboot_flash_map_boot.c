//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

// MCUboot flash_area_* porting layer for ORGPAL_PALTHREE (STM32F769ZI).
//
// This is the single flash_area_* implementation for the board
//
// PRIMARY SLOTS (FLASH_DEVICE_INTERNAL_FLASH):
//   STM32 HAL flash driver (stm32FlashWrite / stm32FlashErase).
//   Internal flash is memory-mapped (XIP); reads use direct memcpy.
//
// SECONDARY SLOTS (FLASH_DEVICE_EXTERNAL_FLASH):
//   AT25SF641 8 MB SPI1 flash. This is the only staging area MCUboot knows about.
//   SD card and USB MSD are *update media*, not slots.

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <errno.h>

#include "mcuboot_config.h"

#include "flash_map_backend/flash_map_backend.h"
#include "sysflash/sysflash.h"

#include "stm32_f7xx_flash.h"
#include "target_ext_flash.h"
#include "mcuboot_flash_layout.h"

// Forward declarations for the nf-overlay internal flash API.
// Available in both the bootloader and the nanoCLR runtime via the nf-overlay FLASHv2 driver.
int stm32FlashWrite(uint32_t startAddress, uint32_t length, const uint8_t *buffer);
int stm32FlashErase(uint32_t address);

#if defined(NF_MCUBOOT_BOOTLOADER)

#include <ch.h>
#include <hal.h>

#include "mcuboot_board_iface.h"

// HAL_GetTick() is declared extern in target_ext_flash.c for the wait-ready
// timeout. Implemented here using the ChibiOS system tick counter.
uint32_t HAL_GetTick(void)
{
    return (uint32_t)(chVTGetSystemTimeX() / (CH_CFG_ST_FREQUENCY / 1000UL));
}

// SPI1 configuration for AT25SF641.
// Master mode, hardware NSS (SSOE added by ChibiOS LLD), CPOL=0, CPHA=0.
// BR=000 → fPCLK2/2 = 108/2 = 54 MHz (AT25SF641 max is 104 MHz — within spec).
// DS=0111 → 8-bit transfers.
static const SPIConfig s_spi1cfg = {
    .circular = false,
    .slave = false,
    .data_cb = NULL,
    .error_cb = NULL,
    .cr1 = 0U,
    .cr2 = SPI_CR2_DS_2 | SPI_CR2_DS_1 | SPI_CR2_DS_0,
};

// Board interface: initialise AT25SF641 via ChibiOS SPI1 HAL.
// Removable update media (SD card, USB MSD) are brought up separately by the
// media table in mcuboot_media_boot.c.
int mcuboot_ext_flash_init(void)
{
    spiStart(&SPID1, &s_spi1cfg);
    return AT25SF641_Init() ? 0 : -1;
}

#endif // NF_MCUBOOT_BOOTLOADER

// clang-format off
static const struct flash_area s_flash_areas[] = {
    { .fa_id = FLASH_AREA_BOOTLOADER,        .fa_device_id = FLASH_DEVICE_INTERNAL_FLASH, .fa_off = NF_MCUBOOT_SLOT_BOOTLOADER_OFF, .fa_size = NF_MCUBOOT_SLOT_BOOTLOADER_SIZE },
    { .fa_id = FLASH_AREA_IMAGE_0_PRIMARY,   .fa_device_id = FLASH_DEVICE_INTERNAL_FLASH, .fa_off = NF_MCUBOOT_SLOT_IMG0_PRI_OFF,   .fa_size = NF_MCUBOOT_SLOT_IMG0_PRI_SIZE   },
    { .fa_id = FLASH_AREA_IMAGE_0_SECONDARY, .fa_device_id = FLASH_DEVICE_EXTERNAL_FLASH, .fa_off = NF_MCUBOOT_SLOT_IMG0_SEC_OFF,   .fa_size = NF_MCUBOOT_SLOT_IMG0_SEC_SIZE   },
    { .fa_id = FLASH_AREA_IMAGE_1_PRIMARY,   .fa_device_id = FLASH_DEVICE_INTERNAL_FLASH, .fa_off = NF_MCUBOOT_SLOT_IMG1_PRI_OFF,   .fa_size = NF_MCUBOOT_SLOT_IMG1_PRI_SIZE   },
    { .fa_id = FLASH_AREA_IMAGE_1_SECONDARY, .fa_device_id = FLASH_DEVICE_EXTERNAL_FLASH, .fa_off = NF_MCUBOOT_SLOT_IMG1_SEC_OFF,   .fa_size = NF_MCUBOOT_SLOT_IMG1_SEC_SIZE   },
};
// clang-format on

#define FLASH_AREA_TABLE_COUNT (sizeof(s_flash_areas) / sizeof(s_flash_areas[0]))

// MCUBOOT_MAX_IMG_SECTORS bounds the unit the swap algorithms count in, which is the
// logical sector when one is configured and the physical sector otherwise. The image 0
// secondary slot is the largest, so it sets the requirement.
#if defined(MCUBOOT_LOGICAL_SECTOR_SIZE) && MCUBOOT_LOGICAL_SECTOR_SIZE != 0
static_assert(
    NF_MCUBOOT_SLOT_IMG0_SEC_SIZE / MCUBOOT_LOGICAL_SECTOR_SIZE <= MCUBOOT_MAX_IMG_SECTORS,
    "Image 0 secondary logical sector count exceeds MCUBOOT_MAX_IMG_SECTORS");
static_assert(
    MCUBOOT_LOGICAL_SECTOR_SIZE % MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE == 0,
    "Logical sector size must be a whole number of external flash sectors");

// swap-using-offset erases and copies one logical sector at a time. Every logical-sector
// boundary in an internal primary slot must fall on a real STM32F7 erase-page boundary
static_assert(
    NF_MCUBOOT_SLOT_IMG0_PRI_OFF % MCUBOOT_LOGICAL_SECTOR_SIZE == 0 &&
        NF_MCUBOOT_SLOT_IMG0_PRI_SIZE % MCUBOOT_LOGICAL_SECTOR_SIZE == 0,
    "Image 0 primary slot must be logical-sector aligned and sized");
static_assert(
    NF_MCUBOOT_SLOT_IMG1_PRI_OFF % MCUBOOT_LOGICAL_SECTOR_SIZE == 0 &&
        NF_MCUBOOT_SLOT_IMG1_PRI_SIZE % MCUBOOT_LOGICAL_SECTOR_SIZE == 0,
    "Image 1 primary slot must be logical-sector aligned and sized");
#else
static_assert(
    NF_MCUBOOT_SLOT_IMG0_SEC_SIZE / MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE <= MCUBOOT_MAX_IMG_SECTORS,
    "Image 0 secondary sector count exceeds MCUBOOT_MAX_IMG_SECTORS");
#endif

int flash_area_open(uint8_t id, const struct flash_area **area_outp)
{
    for (uint32_t i = 0; i < FLASH_AREA_TABLE_COUNT; i++)
    {
        if (s_flash_areas[i].fa_id == id)
        {
            *area_outp = &s_flash_areas[i];
            return 0;
        }
    }
    return -1;
}

void flash_area_close(const struct flash_area *area)
{
    (void)area;
}

// Checks that [off, off + len) lies within the flash area (overflow-safe).
static bool flash_area_range_is_valid(const struct flash_area *area, uint32_t off, uint32_t len)
{
    return off <= area->fa_size && len <= area->fa_size - off;
}

int flash_area_read(const struct flash_area *area, uint32_t off, void *dst, uint32_t len)
{
    if (!flash_area_range_is_valid(area, off, len))
    {
        return -1;
    }

    if (area->fa_device_id == FLASH_DEVICE_INTERNAL_FLASH)
    {
        memcpy(dst, (const void *)(uintptr_t)(area->fa_off + off), len);
        return 0;
    }
    else if (area->fa_device_id == FLASH_DEVICE_EXTERNAL_FLASH)
    {
        return AT25SF641_Read((uint8_t *)dst, area->fa_off + off, len) ? 0 : -1;
    }

    return -1;
}

int flash_area_write(const struct flash_area *area, uint32_t off, const void *src, uint32_t len)
{
    if (!flash_area_range_is_valid(area, off, len))
    {
        return -1;
    }

    if (area->fa_device_id == FLASH_DEVICE_INTERNAL_FLASH)
    {
        // stm32FlashWrite() returns true (non-zero) on success; MCUboot expects 0 on success.
        return stm32FlashWrite(area->fa_off + off, len, (const uint8_t *)src) ? 0 : -1;
    }
    else if (area->fa_device_id == FLASH_DEVICE_EXTERNAL_FLASH)
    {
        return AT25SF641_Write((const uint8_t *)src, area->fa_off + off, len) ? 0 : -1;
    }

    return -1;
}

// Skip erasing an already blank block: on the external flash it costs ~450 ms per 32 kB block
static bool ext_flash_is_blank(uint32_t addr, uint32_t len)
{
    uint8_t buf[256];

    while (len > 0)
    {
        uint32_t chunk = len < sizeof(buf) ? len : sizeof(buf);

        if (!AT25SF641_Read(buf, addr, chunk))
        {
            return false;
        }

        for (uint32_t i = 0; i < chunk; i++)
        {
            if (buf[i] != 0xFF)
            {
                return false;
            }
        }

        addr += chunk;
        len -= chunk;
    }

    return true;
}

int flash_area_erase(const struct flash_area *area, uint32_t off, uint32_t len)
{
    if (!flash_area_range_is_valid(area, off, len))
    {
        return -1;
    }

    if (area->fa_device_id == FLASH_DEVICE_INTERNAL_FLASH)
    {
        uint32_t erase_addr = area->fa_off + off;
        uint32_t end = erase_addr + len;

        while (erase_addr < end)
        {
            // stm32FlashErase() returns true on success;
            if (stm32FlashErase(erase_addr) != true)
            {
                return -1;
            }
            erase_addr = stm32_f7xx_next_sector_boundary(erase_addr);

            MCUBOOT_WATCHDOG_FEED();
        }
    }
    else if (area->fa_device_id == FLASH_DEVICE_EXTERNAL_FLASH)
    {
        // erase with 32kB block. Keep this in step with  MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE.
        const bool use32kBlock = (MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE == AT25SF641_BLOCK32_SIZE);

        uint32_t erase_addr = area->fa_off + off;
        uint32_t end = erase_addr + len;

        while (erase_addr < end)
        {
            if (!ext_flash_is_blank(erase_addr, MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE) &&
                !AT25SF641_Erase(erase_addr, use32kBlock))
            {
                return -1;
            }
            erase_addr += MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;

            MCUBOOT_WATCHDOG_FEED();
        }
    }
    else
    {
        return -1;
    }

    return 0;
}

uint32_t flash_area_align(const struct flash_area *area)
{
    if (area->fa_device_id == FLASH_DEVICE_INTERNAL_FLASH)
    {
        return 4U;
    }
    else
    {
        return 1U;
    }
}

uint8_t flash_area_erased_val(const struct flash_area *area)
{
    (void)area;
    return 0xFFU;
}

// Returns sector geometry for a flash area.
//
// Contract: on input, *count is the capacity of the `sectors` buffer. On
// return, *count is the number of entries written (min(actual, capacity)).
// If the area has more sectors than the buffer holds, returns -ENOMEM with
// the buffer filled up to capacity -- MCUboot's serial direct-upload path
// (SWAP_USING_OFFSET) relies on this: it probes with a 1-entry buffer just
// to read sector 0's size and treats -ENOMEM as a valid partial result.
int flash_area_get_sectors(int fa_id, uint32_t *count, struct flash_sector *sectors)
{
    const struct flash_area *fa = NULL;

    for (uint32_t i = 0; i < FLASH_AREA_TABLE_COUNT; i++)
    {
        if (s_flash_areas[i].fa_id == (uint8_t)fa_id)
        {
            fa = &s_flash_areas[i];
            break;
        }
    }

    if (fa == NULL)
    {
        return -1;
    }

    if (fa->fa_device_id == FLASH_DEVICE_INTERNAL_FLASH)
    {
        uint32_t addr = fa->fa_off;
        uint32_t end = fa->fa_off + fa->fa_size;
        uint32_t cap = *count;
        uint32_t n = 0U;

        while (addr < end)
        {
            uint32_t sz = stm32_f7xx_get_sector_size(addr);
            if (sz == 0U)
            {
                *count = n;
                return -1;
            }

            // Fill within capacity; keep counting to detect overflow below.
            if (n < cap)
            {
                sectors[n].fs_off = addr - fa->fa_off;
                sectors[n].fs_size = sz;
            }

            addr += sz;
            n++;
        }

        *count = (n < cap) ? n : cap;

        if (n > cap)
        {
            return -ENOMEM;
        }
    }
    else
    {
        uint32_t n = fa->fa_size / MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;
        uint32_t cap = *count;
        uint32_t fill = (n < cap) ? n : cap;

        for (uint32_t i = 0U; i < fill; i++)
        {
            sectors[i].fs_off = i * MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;
            sectors[i].fs_size = MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;
        }

        *count = fill;

        if (n > cap)
        {
            return -ENOMEM;
        }
    }

    return 0;
}

int flash_area_id_from_multi_image_slot(int image_index, int slot)
{
    if (image_index == 0)
    {
        return (slot == 0) ? FLASH_AREA_IMAGE_0_PRIMARY : FLASH_AREA_IMAGE_0_SECONDARY;
    }
    else if (image_index == 1)
    {
        return (slot == 0) ? FLASH_AREA_IMAGE_1_PRIMARY : FLASH_AREA_IMAGE_1_SECONDARY;
    }
    return -1;
}

int flash_area_id_from_image_slot(int slot)
{
    return flash_area_id_from_multi_image_slot(0, slot);
}

int flash_area_get_sector(const struct flash_area *area, uint32_t off, struct flash_sector *sector)
{
    if (off >= area->fa_size)
    {
        return -1;
    }

    if (area->fa_device_id == FLASH_DEVICE_INTERNAL_FLASH)
    {
        uint32_t addr = area->fa_off;
        uint32_t end = area->fa_off + area->fa_size;
        uint32_t target = area->fa_off + off;

        while (addr < end)
        {
            uint32_t sz = stm32_f7xx_get_sector_size(addr);
            if (sz == 0U)
            {
                return -1;
            }

            if (target >= addr && target < addr + sz)
            {
                sector->fs_off = addr - area->fa_off;
                sector->fs_size = sz;
                return 0;
            }

            addr += sz;
        }

        return -1;
    }
    else
    {
        uint32_t idx = off / MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;
        sector->fs_off = idx * MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;
        sector->fs_size = MCUBOOT_EXTERNAL_FLASH_SECTOR_SIZE;
        return 0;
    }
}
