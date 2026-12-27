#ifndef BUTTON_MANAGER_H
#define BUTTON_MANAGER_H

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
}

#endif // BUTTON_MANAGER_H
