#ifndef BUTTON_MANAGER_H
#define BUTTON_MANAGER_H

#include <stdint.h>

/**
 * @brief Interrupt-driven, debounced user button on WAKE_BUTTON (active LOW)
 *
 * The ISR only sets a flag and wakes the main loop, which handles the press.
 */
namespace Button
{
    void setup();

    /// True exactly once per debounced press; call from loop()
    bool wasPressed();

    /// True while the button has been held down for at least durationMs, also if it was
    /// already down at boot (wake from deep sleep)
    bool isHeld(uint32_t durationMs);
}

#endif // BUTTON_MANAGER_H
