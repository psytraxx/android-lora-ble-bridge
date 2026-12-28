#ifndef NRF52_PLATFORM_TRAITS_H
#define NRF52_PLATFORM_TRAITS_H

#include "nrf52/BLEManager.h"

/// Compile-time platform interface for unified_main.cpp (no virtual functions)
struct Platform
{
    static constexpr const char *NAME = "nRF52";
    using BLEManager = ::BLEManager;

    /// Log the wake-up reason, enable the DC/DC regulator and battery charging
    static void initializePower();

    /// True if a LoRa packet (DIO1) woke us from deep sleep, false for button and reset
    static bool isLoraWakeUp();

    /// Does not return: the device resets on wake-up by LoRa DIO1 or the button
    static void enterDeepSleep();

    /// Does not return: restarts into the bootloader's BLE update (DFU) mode
    static void enterBleUpdate();

    /// Last two bytes of the MAC address, makes the device name unique
    static uint16_t getMacSuffix();
};

#endif // NRF52_PLATFORM_TRAITS_H
