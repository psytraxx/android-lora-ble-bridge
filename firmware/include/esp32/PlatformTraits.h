#ifndef ESP32_PLATFORM_TRAITS_H
#define ESP32_PLATFORM_TRAITS_H

#include "esp32/BLEManager.h"

/// Compile-time platform interface for unified_main.cpp (no virtual functions)
struct Platform
{
    static constexpr const char *NAME = "ESP32";
    using BLEManager = ::BLEManager;

    /// Log the wake-up reason, configure frequency scaling and release deep sleep holds
    static void initializePower();

    /// True if a LoRa packet (DIO1) woke us from deep sleep, false for button and reset
    static bool isLoraWakeUp();

    /// Does not return: the device resets on wake-up by LoRa DIO1 or the button
    static void enterDeepSleep();

    /// Last two bytes of the MAC address, makes the device name unique
    static uint16_t getMacSuffix();
};

#endif // ESP32_PLATFORM_TRAITS_H
