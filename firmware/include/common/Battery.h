#ifndef BATTERY_H
#define BATTERY_H

#include <cstdint>

namespace Battery
{
    /// Charge level in percent (0-100), or 0 without a battery. Cached for a few seconds.
    uint8_t readLevel();

    /// Battery voltage in millivolts; implemented once per platform
    uint16_t sampleMillivolts();
}

#endif // BATTERY_H
