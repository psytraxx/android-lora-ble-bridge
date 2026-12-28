#ifndef FIRMWARE_CONFIG_H
#define FIRMWARE_CONFIG_H

#include <cstddef>
#include <cstdint>
#include <cstring>

//==============================================================================
// LoRa Radio Configuration
//==============================================================================

namespace LoRaConstants
{
    /// Carrier frequency in Hz (region-specific, set in MHz via build flag)
    constexpr uint32_t FREQUENCY_HZ = static_cast<uint32_t>(LORA_FREQUENCY * 1e6 + 0.5);

    /// Bandwidth in Hz (lower = longer range, slower)
    constexpr uint32_t BANDWIDTH_HZ = 125000;

    constexpr uint8_t SPREADING_FACTOR = 11; ///< LoRa spreading factor (7-12, higher = longer range, slower)

    constexpr uint8_t CODING_RATE = 7; ///< LoRa coding rate (5=4/5, 6=4/6, 7=4/7, 8=4/8, higher = better error correction)

    /// Default LoRa sync word (0x12 = private network, 0x34 = public LoRaWAN)
    constexpr uint8_t SYNC_WORD = 0x12;

    /// Time to wait for radio hardware to settle after mode change (TX/RX switch)
    constexpr int RX_SETTLE_TIME_MS = 50;

    /// Safety margin added to Time-on-Air calculations to ensure reliability
    constexpr int TIMING_MARGIN_MS = 300;

    /// Preamble length for all LoRa transmissions
    /// Set to 64 symbols (~1050ms at SF11/BW125) to ensure reliable duty-cycle RX detection
    /// and allow the text message itself to wake sleeping receivers (no separate WakeUp needed)
    constexpr int PREAMBLE_LENGTH = 64;

    /// CAD (Channel Activity Detection) configuration
    /// Used to check if the channel is free before transmitting
    constexpr int CAD_MAX_RETRIES = 5;        ///< Max CAD attempts before force-transmitting
    /// Backoff after a busy CAD. Must be on the scale of a packet's airtime (~1.6 s with the
    /// 64-symbol preamble at SF11/BW125), otherwise all retries land inside one foreign
    /// packet and we force-transmit into it.
    constexpr int CAD_BACKOFF_BASE_MS = 500;    ///< Base backoff between CAD retries
    constexpr int CAD_BACKOFF_JITTER_MS = 1000; ///< Random jitter added to backoff

    /// Number of retry attempts for LoRa initialization
    constexpr int INIT_RETRY_COUNT = 3;

    /// Delay between LoRa initialization retries (milliseconds)
    constexpr int INIT_RETRY_DELAY_MS = 200;

    /// LoRa TX power from build flags (dBm)
    constexpr int TX_POWER = LORA_TX_POWER;
}

//==============================================================================
// Device Info BLE Characteristic Data (16 bytes)
//==============================================================================

/// Data structure for the Device Info BLE characteristic
/// Populated on-demand when the client reads the characteristic
struct DeviceInfoData
{
    static constexpr size_t SIZE = 16;

    uint8_t batteryLevel;    // 0-100%
    int16_t rssi;            // Last LoRa RSSI in dBm
    int16_t snrX100;         // Last LoRa SNR × 100 (e.g., 975 = 9.75 dB)
    int8_t txPower;          // LoRa TX power in dBm
    uint32_t frequencyHz;    // LoRa frequency in Hz
    uint32_t bandwidthHz;    // LoRa bandwidth in Hz
    uint8_t spreadingFactor; // 7-12
    uint8_t codingRate;      // 5-8

    /// Serialize to 16-byte little-endian buffer for BLE characteristic
    void serialize(uint8_t *buf) const
    {
        buf[0] = batteryLevel;
        std::memcpy(buf + 1, &rssi, 2);
        std::memcpy(buf + 3, &snrX100, 2);
        buf[5] = static_cast<uint8_t>(txPower);
        std::memcpy(buf + 6, &frequencyHz, 4);
        std::memcpy(buf + 10, &bandwidthHz, 4);
        buf[14] = spreadingFactor;
        buf[15] = codingRate;
    }
};

//==============================================================================
// BLE Configuration
//==============================================================================

namespace BLEConstants
{
    /// BLE service UUID (application-specific)
    constexpr const char *SERVICE_UUID = "00001234-0000-1000-8000-00805f9b34fb";

    /// BLE TX characteristic UUID (Device -> Android notifications)
    constexpr const char *TX_CHARACTERISTIC_UUID = "00005678-0000-1000-8000-00805f9b34fb";

    /// BLE RX characteristic UUID (Android -> Device writes)
    constexpr const char *RX_CHARACTERISTIC_UUID = "00005679-0000-1000-8000-00805f9b34fb";

    /// BLE Device Info characteristic UUID (read-only, 16 bytes)
    /// Returns: [Battery:1][RSSI:2 LE][SNR:2 LE][TxPower:1][Freq:4 LE][BW:4 LE][SF:1][CR:1]
    constexpr const char *INFO_CHARACTERISTIC_UUID = "0000567a-0000-1000-8000-00805f9b34fb";

#if defined(ARDUINO_ARCH_NRF52)
    /// Advertising intervals (0.625 ms units): fast right after waking up or losing the
    /// connection, when a phone is most likely to connect, then slow until deep sleep
    constexpr uint16_t ADV_FAST_INTERVAL = 244;  ///< 152.5 ms
    constexpr uint16_t ADV_SLOW_INTERVAL = 1636; ///< 1022.5 ms
    constexpr uint16_t ADV_FAST_SECONDS = 30;
#else
    /// Minimum BLE advertising interval (in 0.625ms units)
    /// 1600 * 0.625ms = 1000ms (1 second)
    constexpr int ADV_MIN_INTERVAL = 1600;

    /// Maximum BLE advertising interval (in 0.625ms units)
    /// 3200 * 0.625ms = 2000ms (2 seconds)
    constexpr int ADV_MAX_INTERVAL = 3200;
#endif

    /// Connection parameters requested once the client has enabled notifications, i.e.
    /// after GATT discovery (slower intervals make discovery on Android time out).
    /// The peripheral may skip SLAVE_LATENCY events while it has nothing to send, so an
    /// idle link costs about one radio wake-up per second instead of five. Notifications
    /// still go out at the next interval; writes from the phone can take up to ~1 s.
    constexpr uint16_t CONN_INTERVAL = 160;       ///< 200 ms (1.25 ms units)
    constexpr uint16_t CONN_SLAVE_LATENCY = 4;    ///< Skippable events: (4 + 1) * 200 ms = 1 s
    constexpr uint16_t SUPERVISION_TIMEOUT = 600; ///< 6 s (10 ms units); must exceed 2 * 1 s

    /// Wait after connecting before sending buffered messages, so that Android can
    /// complete MTU negotiation
    constexpr uint32_t GATT_SETTLE_MS = 500;

#if defined(ARDUINO_ARCH_ESP32)
    /// BLE TX power level for balance of range (~10m) vs power consumption
    /// ESP32 options: P9 (+9dBm max), P6 (+6dBm), P3 (+3dBm balanced), P0 (0dBm), N3 (-3dBm min)
    constexpr int TX_POWER_LEVEL = 6; // ESP_PWR_LVL_P6
#elif defined(ARDUINO_ARCH_NRF52)
    /// BLE TX power level (nRF52: -40, -20, -16, -12, -8, -4, 0, +3, +4 dBm)
    constexpr int TX_POWER_DBM = 0; // 0 dBm for balanced range/power
#endif
}

//==============================================================================
// Message Buffer Configuration
//==============================================================================

namespace BufferConstants
{
    /// Maximum messages to buffer when BLE disconnected
    /// (serialized, at most 66 bytes each)
    constexpr int MAX_BUFFERED_MESSAGES = 10;

    /// Maximum protocol message size (ACK=2, Text+GPS=52)
    constexpr int MAX_PROTOCOL_MESSAGE = 64;
}

//==============================================================================
// Power Management Configuration
//==============================================================================

namespace PowerConstants
{
    /// Inactivity timeout before entering deep sleep (milliseconds)
    /// Device enters deep sleep after this duration with no BLE or LoRa activity
    /// BLE advertising continues until device is connected or enters deep sleep
    constexpr uint32_t INACTIVITY_TIMEOUT_MS = 60000;

    /// Awake time after a LoRa wake that brought no text message for us (noise, CRC
    /// error, overheard ACK): there is nothing to hand to a phone, so sleep again soon
    constexpr uint32_t EMPTY_WAKE_TIMEOUT_MS = 3000;

    /// Longest time an overdue sleep is held back by pending radio work
    constexpr uint32_t MAX_SLEEP_DEFER_MS = 30000;

    /// Main loop wait while radio/LED/BLE work needs fine-grained timing
    constexpr uint32_t LOOP_ACTIVE_WAIT_MS = 20;

    /// Main loop wait when idle; LoRa, BLE and button events wake the loop early
    constexpr uint32_t LOOP_IDLE_WAIT_MS = 500;
}

//==============================================================================
// Button Configuration
//==============================================================================

namespace ButtonConstants
{
    /// Hold time that starts the BLE firmware update mode (nRF52 only)
    constexpr uint32_t UPDATE_HOLD_MS = 5000;
}

//==============================================================================
// Watchdog Timer Configuration
//==============================================================================

namespace WatchdogConstants
{
    /// Watchdog timeout in seconds
    /// LoRa TX at SF11/BW125 can take ~3s, so 10s provides safe margin
    constexpr int TIMEOUT_SECONDS = 10;
}

//==============================================================================
// LED Configuration
//==============================================================================

namespace LEDConstants
{
    /// Number of blinks for TX event
    constexpr int TX_BLINKS = 2;

    /// Number of blinks for RX event
    constexpr int RX_BLINKS = 1;

    /// Length of a blink and pause between blinks (milliseconds)
    constexpr uint32_t BLINK_DURATION_MS = 50;
    constexpr uint32_t BLINK_PAUSE_MS = 200;

    /// Heartbeat interval (milliseconds) - regular status indication
    constexpr uint32_t HEARTBEAT_INTERVAL_MS = 2000;

    /// Heartbeat blink duration (milliseconds) - brief flash
    constexpr uint32_t HEARTBEAT_DURATION_MS = 5;
}

#endif // FIRMWARE_CONFIG_H
