#include "common/ButtonManager.h"
#include "common/LoopWake.h"
#include <Arduino.h>

static constexpr uint32_t DEBOUNCE_MS = 200;
static volatile bool pressed = false;
static volatile uint32_t lastEdgeMs = 0; // 0 = not pressed since boot

static void LOOP_WAKE_ISR_ATTR onPress()
{
    pressed = true;
    lastEdgeMs = millis();
    LoopWake::signalFromISR();
}

void Button::setup()
{
    pinMode(WAKE_BUTTON, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(WAKE_BUTTON), onPress, FALLING);
}

bool Button::wasPressed()
{
    static uint32_t lastPressMs = 0;

    if (!pressed)
        return false;
    pressed = false;
    if (millis() - lastPressMs < DEBOUNCE_MS)
        return false;
    lastPressMs = millis();
    return true;
}

bool Button::isHeld(uint32_t durationMs)
{
    // Every new press restarts the time, so quick repeated presses don't add up
    return digitalRead(WAKE_BUTTON) == LOW && millis() - lastEdgeMs >= durationMs;
}
