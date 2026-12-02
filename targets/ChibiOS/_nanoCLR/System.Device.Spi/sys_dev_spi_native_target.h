//
// Copyright (c) .NET Foundation and Contributors
// See LICENSE file in the project root for full license information.
//

#ifndef SYS_DEV_SPI_NATIVE_TARGET_H
#define SYS_DEV_SPI_NATIVE_TARGET_H

#include <sys_dev_spi_native.h>
#include <hal.h>
#include <targetPAL.h>

// struct representing the SPI bus
struct NF_PAL_SPI
{
    int BusIndex;
    SPIDriver *Driver;
    SPIConfig Configuration;
    SpiBusConfiguration BusConfiguration;

    SPI_Callback Callback;

    bool SequentialTxRx;
    bool BufferIs16bits;

    // thread that started the async transfer in progress, NULL if there is none
    // an async transfer keeps holding the bus until it completes and the bus can only be released by this thread
    thread_t *AsyncOwner;

    // set from the SPI completion callback (ISR context) when an async transfer completes
    volatile bool AsyncTransferComplete;

    // thread waiting for the async transfer to complete, resumed from the SPI completion callback
    thread_reference_t AsyncWaiter;

    // set when the last transfer failed (DMA error), the driver is reset when the bus is released
    volatile bool TransferFailed;

    uint8_t *WriteBuffer;
    uint16_t WriteSize;

    uint8_t *ReadBuffer;
    uint16_t ReadSize;

    // -1 = Chip Select is not handled | >0 Chip Select is to be controlled with this GPIO
    int32_t ChipSelect;
};

#if defined(RP_SPI_USE_SPI0) || defined(RP_SPI_USE_SPI1)

// RP2040 SPI pin configuration macro.
// Configure SCK, MOSI, MISO pins with SPI alternate function and CS as GPIO output.
#define SPI_CONFIG_PINS(num, sck_pin, miso_pin, mosi_pin)                                                              \
    void ConfigPins_SPI##num(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig)                                          \
    {                                                                                                                  \
        palSetPadMode(IOPORT1, sck_pin, PAL_MODE_ALTERNATE_SPI);                                                       \
        palSetPadMode(IOPORT1, mosi_pin, PAL_MODE_ALTERNATE_SPI);                                                      \
        if (spiDeviceConfig.BusConfiguration != SpiBusConfiguration_HalfDuplex)                                        \
        {                                                                                                              \
            palSetPadMode(IOPORT1, miso_pin, PAL_MODE_ALTERNATE_SPI);                                                  \
        }                                                                                                              \
        if (spiDeviceConfig.DeviceChipSelect >= 0)                                                                     \
        {                                                                                                              \
            palSetPadMode(IOPORT1, spiDeviceConfig.DeviceChipSelect, PAL_MODE_OUTPUT_PUSHPULL);                        \
            if (spiDeviceConfig.ChipSelectActiveState)                                                                 \
            {                                                                                                          \
                palSetPad(IOPORT1, spiDeviceConfig.DeviceChipSelect);                                                  \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                palClearPad(IOPORT1, spiDeviceConfig.DeviceChipSelect);                                                \
            }                                                                                                          \
        }                                                                                                              \
    }                                                                                                                  \
    void GetPins_SPI##num(GPIO_PIN &clk, GPIO_PIN &miso, GPIO_PIN &mosi)                                               \
    {                                                                                                                  \
        clk = sck_pin;                                                                                                 \
        miso = miso_pin;                                                                                               \
        mosi = mosi_pin;                                                                                               \
    }

void ConfigPins_SPI0(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void ConfigPins_SPI1(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void GetPins_SPI0(GPIO_PIN &clk, GPIO_PIN &miso, GPIO_PIN &mosi);
void GetPins_SPI1(GPIO_PIN &clk, GPIO_PIN &miso, GPIO_PIN &mosi);

#else

// the following macro defines a function that configures the GPIO pins for an STM32 SPI peripheral
// it gets called in the Windows_Devices_SPi_SPiDevice::NativeInit function
// this is required because the SPI peripherals can use multiple GPIO configuration combinations
// configure:
// - SCK, and MOSI pins with alternate
// - MISO pin if this is not half duplex
// - CS pin as GPIO if CS is not manually controlled
#define SPI_CONFIG_PINS(                                                                                               \
    num,                                                                                                               \
    gpio_port_sck,                                                                                                     \
    sck_pin,                                                                                                           \
    gpio_port_miso,                                                                                                    \
    miso_pin,                                                                                                          \
    gpio_port_mosi,                                                                                                    \
    mosi_pin,                                                                                                          \
    alternate_function)                                                                                                \
    void ConfigPins_SPI##num(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig)                                          \
    {                                                                                                                  \
        palSetPadMode(                                                                                                 \
            gpio_port_sck,                                                                                             \
            sck_pin,                                                                                                   \
            (PAL_MODE_ALTERNATE(alternate_function) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING |            \
             PAL_STM32_OTYPE_PUSHPULL));                                                                               \
        palSetPadMode(                                                                                                 \
            gpio_port_mosi,                                                                                            \
            mosi_pin,                                                                                                  \
            (PAL_MODE_ALTERNATE(alternate_function) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING |            \
             PAL_STM32_OTYPE_PUSHPULL));                                                                               \
        if (spiDeviceConfig.BusConfiguration != SpiBusConfiguration_HalfDuplex)                                        \
        {                                                                                                              \
            palSetPadMode(                                                                                             \
                gpio_port_miso,                                                                                        \
                miso_pin,                                                                                              \
                (PAL_MODE_ALTERNATE(alternate_function) | PAL_STM32_OSPEED_HIGHEST | PAL_STM32_PUPDR_FLOATING |        \
                 PAL_STM32_OTYPE_PUSHPULL));                                                                           \
        }                                                                                                              \
        if (spiDeviceConfig.DeviceChipSelect >= 0)                                                                     \
        {                                                                                                              \
            palSetPadMode(                                                                                             \
                GPIO_PORT(spiDeviceConfig.DeviceChipSelect),                                                           \
                spiDeviceConfig.DeviceChipSelect % 16,                                                                 \
                (PAL_STM32_OSPEED_HIGHEST | PAL_MODE_OUTPUT_PUSHPULL));                                                \
            if (spiDeviceConfig.ChipSelectActiveState)                                                                 \
            {                                                                                                          \
                palSetPad(GPIO_PORT(spiDeviceConfig.DeviceChipSelect), spiDeviceConfig.DeviceChipSelect % 16);         \
            }                                                                                                          \
            else                                                                                                       \
            {                                                                                                          \
                palClearPad(GPIO_PORT(spiDeviceConfig.DeviceChipSelect), spiDeviceConfig.DeviceChipSelect % 16);       \
            }                                                                                                          \
        }                                                                                                              \
    }

//////////////////////////////////////////////////////////////////////////////////////////////
// when an SPI is defined the declarations below will have the real function/configuration //
// in the target folder @ target_windows_devices_spi_config.cpp                             //
//////////////////////////////////////////////////////////////////////////////////////////////
void ConfigPins_SPI1(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void ConfigPins_SPI2(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void ConfigPins_SPI3(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void ConfigPins_SPI4(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void ConfigPins_SPI5(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);
void ConfigPins_SPI6(const SPI_DEVICE_CONFIGURATION &spiDeviceConfig);

#endif

#endif // SYS_DEV_SPI_NATIVE_TARGET_H
