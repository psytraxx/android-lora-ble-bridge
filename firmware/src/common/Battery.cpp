#include "common/Battery.h"
#include "common/Logging.h"

static const char *TAG = "Battery";

static constexpr uint32_t MIN_READ_INTERVAL_MS = 5000;

/// Open circuit voltage of a single Li-ion cell in millivolts, 100% down to 0% in 10%
/// steps (source: Meshtastic, validated across many devices)
static constexpr uint16_t OCV[] = {4200, 4050, 3900, 3800, 3730, 3680, 3630, 3570, 3500, 3400, 3100};
static constexpr int OCV_STEPS = sizeof(OCV) / sizeof(OCV[0]) - 1;

static uint8_t toPercent(float mv)
{
    if (mv >= OCV[0])
        return 100;
    for (int i = 1; i <= OCV_STEPS; i++)
    {
        if (mv >= OCV[i])
            return (uint8_t)(100.0f / OCV_STEPS * (OCV_STEPS - i + (mv - OCV[i]) / (OCV[i - 1] - OCV[i])));
    }
    return 0;
}

uint8_t Battery::readLevel()
{
    static float filteredMv = 0;
    static uint32_t lastReadMs = 0;

    if (filteredMv == 0 || millis() - lastReadMs >= MIN_READ_INTERVAL_MS)
    {
        lastReadMs = millis();
        const float mv = sampleMillivolts();
        filteredMv = filteredMv == 0 ? mv : (filteredMv + mv) / 2; // Low-pass filter
        LOG_D(TAG, "%.0f mV, filtered %.0f mV", mv, filteredMv);
    }
    return toPercent(filteredMv);
}
