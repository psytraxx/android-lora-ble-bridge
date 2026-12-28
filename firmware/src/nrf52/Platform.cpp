#include "nrf52/PlatformTraits.h"
#include "common/Battery.h"
#include "common/Logging.h"
#include <Arduino.h>
#include <nrf_gpio.h>
#include <nrf_power.h>
#include <nrf_soc.h>
#include <initializer_list>

static const char *TAG = "Power";

/// Reads the reset reason in a static constructor, before the Arduino core clears it
static const uint32_t resetReason = []
{
    const uint32_t reason = NRF_POWER->RESETREAS;
    NRF_POWER->RESETREAS = 0xFFFFFFFF; // Cleared by writing 1s
    return reason;
}();

void Platform::initializePower()
{
    LOG_I(TAG, "Reset reason: 0x%08lX (0x%lX=deep sleep wake)", (unsigned long)resetReason,
          (unsigned long)POWER_RESETREAS_OFF_Msk);

    // AR_INTERNAL: 0.6 V reference x 6 = 3.6 V full scale (same as Meshtastic)
    analogReadResolution(BATTERY_SENSE_RESOLUTION_BITS);
    analogReference(AR_INTERNAL);
    pinMode(BATTERY_ADC_CTRL, OUTPUT);
    digitalWrite(BATTERY_ADC_CTRL, !BATTERY_ADC_CTRL_ENABLED);

    // DC/DC converter instead of LDO: 20-30% less active current
    nrf_power_dcdcen_set(NRF_POWER, true);

    // BQ25101 charge current: LOW = 100 mA, floating = 50 mA
    pinMode(PIN_CHARGING_CURRENT, OUTPUT);
    digitalWrite(PIN_CHARGING_CURRENT, LOW);
}

uint16_t Battery::sampleMillivolts()
{
    static constexpr int SAMPLES = 15;
    static constexpr float FULL_SCALE_MV = 3600.0f;

    digitalWrite(BATTERY_ADC_CTRL, BATTERY_ADC_CTRL_ENABLED);
    delay(10); // Let the voltage divider settle

    uint32_t sum = 0;
    for (int i = 0; i < SAMPLES; i++)
        sum += analogRead(BATTERY_ADC_PIN);

    digitalWrite(BATTERY_ADC_CTRL, !BATTERY_ADC_CTRL_ENABLED);
    return (uint16_t)(sum * (BATTERY_VOLTAGE_DIVIDER * FULL_SCALE_MV / SAMPLES) / (1 << BATTERY_SENSE_RESOLUTION_BITS));
}

bool Platform::isLoraWakeUp()
{
    // The reset reason does not tell LoRa from button wakes, but the SX126x holds DIO1
    // HIGH until the packet has been read
    pinMode(LORA_DIO0, INPUT);
    return (resetReason & POWER_RESETREAS_OFF_Msk) && digitalRead(LORA_DIO0) == HIGH;
}

void Platform::enterDeepSleep()
{
    for (int pin : {LED_RED, LED_GREEN, LED_BLUE})
    {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, HIGH); // Off: active LOW, although the variant sets LED_STATE_ON 1
    }

    // Wake on DIO1 HIGH (packet received) or button LOW. The HAL expects physical pins.
    nrf_gpio_cfg_sense_input(g_ADigitalPinMap[LORA_DIO0], NRF_GPIO_PIN_PULLDOWN, NRF_GPIO_PIN_SENSE_HIGH);
    nrf_gpio_cfg_sense_input(g_ADigitalPinMap[WAKE_BUTTON], NRF_GPIO_PIN_PULLUP, NRF_GPIO_PIN_SENSE_LOW);

    LOG_I(TAG, "Entering deep sleep (System OFF)");
    Serial.flush();
    delay(100); // USB CDC needs time to drain
    Serial.end();

    sd_power_system_off();
}

void Platform::enterBleUpdate()
{
    static constexpr uint32_t DFU_MAGIC_OTA_RESET = 0xA8; // Defined by the Adafruit bootloader

    Serial.flush();
    delay(100); // USB CDC needs time to drain

    // Not the core's enterOTADfu(): it writes GPREGRET directly, which is not allowed
    // while the SoftDevice is enabled. The bootloader keeps feeding the watchdog.
    sd_power_gpregret_clr(0, 0xFF);
    sd_power_gpregret_set(0, DFU_MAGIC_OTA_RESET);
    NVIC_SystemReset();
}

uint16_t Platform::getMacSuffix()
{
    return NRF_FICR->DEVICEADDR[0] & 0xFFFF;
}
