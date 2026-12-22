#include "esp32/PlatformTraits.h"
#include "common/Battery.h"
#include "common/Logging.h"
#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_pm.h>
#include <esp_sleep.h>

static const char *TAG = "Power";

static constexpr gpio_num_t PIN_BUTTON = (gpio_num_t)WAKE_BUTTON;
static constexpr gpio_num_t PIN_DIO1 = (gpio_num_t)LORA_DIO0;
static constexpr gpio_num_t PIN_SS = (gpio_num_t)LORA_SS;

void Platform::initializePower()
{
    LOG_I(TAG, "Wakeup cause: %d (%d=LoRa, %d=button, 0=reset)", (int)esp_sleep_get_wakeup_cause(),
          (int)ESP_SLEEP_WAKEUP_EXT0, (int)ESP_SLEEP_WAKEUP_EXT1);

    // Scale from 160 MHz down to the 40 MHz crystal whenever both cores idle. The BLE
    // controller holds a PM lock while its radio is active; UART runs from the crystal and
    // SPI transfers busy-wait at full speed, so neither sees the lower clock.
    // Auto light sleep is intentionally OFF: it gates APB mid-SPI, which skews CAD channel
    // assessment and delays DIO1 RX-done servicing.
    const esp_pm_config_t config = {.max_freq_mhz = 160, .min_freq_mhz = 40, .light_sleep_enable = false};
    const esp_err_t err = esp_pm_configure(&config);
    if (err != ESP_OK)
    {
        LOG_W(TAG, "Frequency scaling unavailable (err=%d), fixed 80 MHz", err);
        setCpuFrequencyMhz(80);
    }

    // Release the holds left over from deep sleep. Wake sources are armed only in
    // enterDeepSleep(): ext0 would switch DIO1 to the RTC mux and break its GPIO interrupt.
    gpio_hold_dis(PIN_SS);
    gpio_hold_dis(PIN_DIO1);

    analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_2_5db);
}

uint16_t Battery::sampleMillivolts()
{
    static constexpr int SAMPLES = 15;

    pinMode(BATTERY_ADC_CTRL, OUTPUT);
    digitalWrite(BATTERY_ADC_CTRL, BATTERY_ADC_CTRL_ENABLED);
    delay(10); // Let the voltage divider settle

    uint32_t sum = 0;
    for (int i = 0; i < SAMPLES; i++)
        sum += analogReadMilliVolts(BATTERY_ADC_PIN);

    pinMode(BATTERY_ADC_CTRL, INPUT_PULLDOWN); // Divider off
    return (uint16_t)(sum * BATTERY_VOLTAGE_DIVIDER / SAMPLES);
}

bool Platform::isLoraWakeUp()
{
    return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;
}

void Platform::enterDeepSleep()
{
    // Wake on DIO1 HIGH (packet received) or button LOW
    esp_sleep_enable_ext0_wakeup(PIN_DIO1, HIGH);
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_BUTTON, ESP_EXT1_WAKEUP_ANY_LOW);
    rtc_gpio_pullup_en(PIN_BUTTON);
    rtc_gpio_pulldown_dis(PIN_BUTTON);
    rtc_gpio_pulldown_en(PIN_DIO1);
    rtc_gpio_pullup_dis(PIN_DIO1);

    pinMode(VEXT_PIN, INPUT); // High-Z cuts power to external peripherals

    // Keep the radio deselected and DIO1 from floating
    pinMode(LORA_SS, OUTPUT);
    digitalWrite(LORA_SS, HIGH);
    gpio_hold_en(PIN_SS);
    pinMode(LORA_DIO0, INPUT_PULLDOWN);
    gpio_hold_en(PIN_DIO1);

    LOG_I(TAG, "Entering deep sleep");
    Serial.flush();
    Serial.end();

    esp_deep_sleep_start();
}

uint16_t Platform::getMacSuffix()
{
    const uint64_t mac = ESP.getEfuseMac();
    return ((mac >> 24) & 0xFF00) | ((mac >> 40) & 0xFF);
}
