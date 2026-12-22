#ifndef LED_MANAGER_H
#define LED_MANAGER_H

#include <Arduino.h>
#include <initializer_list>
#include "common/FirmwareConfig.h"

// Boards with an RGB LED add red and blue; other boards show every color on LED_PIN
#ifndef LED_RED_PIN
#define LED_RED_PIN LED_PIN
#endif
#ifndef LED_BLUE_PIN
#define LED_BLUE_PIN LED_PIN
#endif
#ifndef LED_ACTIVE_LOW
#define LED_ACTIVE_LOW 0
#endif

/**
 * @brief Non-blocking status LED: blink sequences plus a periodic heartbeat flash
 */
class LEDManager
{
public:
    enum Color : int
    {
        Green = LED_PIN,
        Red = LED_RED_PIN,
        Blue = LED_BLUE_PIN
    };

    void setup()
    {
        for (int ledPin : {Green, Red, Blue})
        {
            pinMode(ledPin, OUTPUT);
            write(ledPin, false);
        }
    }

    /// Start a blink sequence, replacing the current one
    void blink(int times, Color color, uint32_t durationMs = LEDConstants::BLINK_DURATION_MS)
    {
        write(pin, false); // Don't leave a previous color lit
        pin = color;
        onMs = durationMs;
        blinksLeft = times;
        set(true);
    }

    /// Advance the state machine; returns the time in ms until the next call is due
    uint32_t update()
    {
        const uint32_t phaseMs = lit ? onMs : blinksLeft > 0 ? LEDConstants::BLINK_PAUSE_MS
                                                             : LEDConstants::HEARTBEAT_INTERVAL_MS;
        const uint32_t elapsed = millis() - lastChange;
        if (elapsed < phaseMs)
            return phaseMs - elapsed;

        if (lit)
        {
            blinksLeft--;
            set(false);
        }
        else if (blinksLeft > 0)
        {
            set(true);
        }
        else
        {
            blink(1, Green, LEDConstants::HEARTBEAT_DURATION_MS);
        }
        return update();
    }

private:
    static void write(int ledPin, bool on) { digitalWrite(ledPin, on != (bool)LED_ACTIVE_LOW ? HIGH : LOW); }

    void set(bool on)
    {
        write(pin, on);
        lit = on;
        lastChange = millis();
    }

    int pin = Green;
    bool lit = false;
    int blinksLeft = 0;
    uint32_t onMs = 0;
    uint32_t lastChange = 0;
};

#endif // LED_MANAGER_H
