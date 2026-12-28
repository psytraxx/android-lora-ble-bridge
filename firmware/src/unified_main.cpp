//! Firmware of the LoRa-BLE bridge, for all platforms
//!
//! Platform differences are resolved at compile time: PlatformTraits.h, BLEManager,
//! Battery and BufferStorage have one implementation per platform in esp32/ and nrf52/.
//!
//! Everything except the BLE stack callbacks and the ISRs runs in loop().

#include <Adafruit_SleepyDog.h>
#include <Arduino.h>
#include "common/Battery.h"
#include "common/ButtonManager.h"
#include "common/FirmwareConfig.h"
#include "common/LEDManager.h"
#include "common/LoRaManager.h"
#include "common/Logging.h"
#include "common/LoopWake.h"
#include "common/MessageBuffer.h"
#include "common/MessageQueue.h"
#include "common/Protocol.h"

#if defined(ARDUINO_ARCH_ESP32)
#include "esp32/PlatformTraits.h"
#elif defined(ARDUINO_ARCH_NRF52)
#include "nrf52/PlatformTraits.h"
#else
#error "Unsupported platform"
#endif

#ifdef ENABLE_OLED_DISPLAY
#include "esp32/DisplayManager.h"
#endif

static const char *TAG = "Main";

static DeviceInfoData provideDeviceInfo();
static void onLoRaReceived(const LoRaPacket &packet);
static void onLoRaTransmitted(bool success);

static MessageQueue bleToLoraQueue;
static MessageBuffer messageBuffer; // Text messages waiting for a BLE client
static Platform::BLEManager bleManager(bleToLoraQueue, provideDeviceInfo);
static LoRaManager loraManager(onLoRaReceived, onLoRaTransmitted);
static LEDManager ledManager;

static uint32_t awakeUntil = 0;     // millis() at which deep sleep is due
static uint32_t bleConnectedAt = 0; // millis() of the last BLE connect
static bool bleWasConnected = false;

// Signal quality of the last received packet
static int lastRssi = 0;
static float lastSnr = 0.0f;

/// Stay awake for at least another durationMs
static void extendAwake(uint32_t durationMs = PowerConstants::INACTIVITY_TIMEOUT_MS)
{
    const uint32_t until = millis() + durationMs;
    if ((int32_t)(until - awakeUntil) > 0)
        awakeUntil = until;
}

static void updateDisplay()
{
#ifdef ENABLE_OLED_DISPLAY
    DisplayManager::update(bleManager.isConnected(), lastRssi, lastSnr, Battery::readLevel());
#endif
}

static DeviceInfoData provideDeviceInfo()
{
    DeviceInfoData info;
    info.batteryLevel = Battery::readLevel();
    info.rssi = static_cast<int16_t>(lastRssi);
    info.snrX100 = static_cast<int16_t>(lastSnr * 100);
    info.txPower = static_cast<int8_t>(LoRaConstants::TX_POWER);
    info.frequencyHz = LoRaConstants::FREQUENCY_HZ;
    info.bandwidthHz = LoRaConstants::BANDWIDTH_HZ;
    info.spreadingFactor = LoRaConstants::SPREADING_FACTOR;
    info.codingRate = LoRaConstants::CODING_RATE;
    return info;
}

static bool transmit(const Message &msg)
{
    uint8_t buf[BufferConstants::MAX_PROTOCOL_MESSAGE];
    const int len = msg.serialize(buf, sizeof(buf));
    return len > 0 && loraManager.queueTransmit(buf, (size_t)len);
}

/// Setup failed for good: the watchdog restarts the device
[[noreturn]] static void halt(const char *reason)
{
    LOG_E(TAG, "%s, restarting", reason);
    while (true)
        delay(1000);
}

static void enterDeepSleep()
{
    LOG_I(TAG, "Inactive, going to sleep");
    loraManager.startReceive(true); // The radio keeps listening and wakes us
    bleManager.stopAdvertising();
#ifdef ENABLE_OLED_DISPLAY
    DisplayManager::shutdown();
#endif
    Platform::enterDeepSleep();
}

void setup()
{
    Serial.begin(115200);
    LOG_I(TAG, "=== LoRa-BLE Bridge (%s) ===", Platform::NAME);

    Watchdog.enable(WatchdogConstants::TIMEOUT_SECONDS * 1000);
    Platform::initializePower();
    ledManager.setup();
    Button::setup();
#ifdef ENABLE_OLED_DISPLAY
    DisplayManager::init();
#endif

    if (!messageBuffer.begin())
        LOG_E(TAG, "Storage initialization failed, messages will not survive a reset");

    char deviceName[32];
    snprintf(deviceName, sizeof(deviceName), "%s-%04X", BASE_DEVICE_NAME, Platform::getMacSuffix());
    LOG_I(TAG, "Device name: %s", deviceName);
    if (!bleManager.setup(deviceName))
        halt("BLE initialization failed");
    bleManager.startAdvertising();

    // A LoRa wake is only worth a full awake window if it brought a text message, in
    // which case onLoRaReceived() extends it
    const bool loraWake = Platform::isLoraWakeUp();
    awakeUntil = millis();
    extendAwake(loraWake ? PowerConstants::EMPTY_WAKE_TIMEOUT_MS : PowerConstants::INACTIVITY_TIMEOUT_MS);
    if (!loraManager.begin(loraWake))
        halt("LoRa initialization failed");

    updateDisplay();
}

void loop()
{
    Watchdog.reset();

    if (Button::wasPressed())
    {
        LOG_I(TAG, "Button pressed");
        extendAwake();
    }

#if defined(ARDUINO_ARCH_NRF52)
    if (Button::isHeld(ButtonConstants::UPDATE_HOLD_MS))
    {
        LOG_I(TAG, "Button held, restarting into BLE update mode");
        Platform::enterBleUpdate();
    }
#endif

    if (bleManager.isConnected() != bleWasConnected)
    {
        bleWasConnected = !bleWasConnected;
        if (bleWasConnected)
        {
            bleConnectedAt = millis();
            bleManager.updateDeviceInfo();
            extendAwake();
        }
        else
        {
            bleManager.startAdvertising();
        }
        updateDisplay();
    }

    // LoRa -> BLE happens in onLoRaReceived()
    loraManager.process();

    // BLE -> LoRa
    Message msg;
    while (bleToLoraQueue.pop(msg))
    {
        if (transmit(msg))
            extendAwake();
        else
            LOG_E(TAG, "Failed to queue message for LoRa");
    }

    // Deliver buffered messages, one per iteration
    const bool delivering = bleManager.canSend() && !messageBuffer.isEmpty();
    if (delivering && millis() - bleConnectedAt >= BLEConstants::GATT_SETTLE_MS &&
        messageBuffer.peek(msg) && bleManager.sendMessage(msg))
    {
        messageBuffer.popFront();
        LOG_I(TAG, "Sent buffered message, %d remaining", messageBuffer.getCount());
        extendAwake();
    }

    // Let pending transmissions (usually an ACK) finish before sleeping, but not forever
    const int32_t overdueMs = (int32_t)(millis() - awakeUntil);
    if (overdueMs >= 0 && (!loraManager.isBusy() || overdueMs >= (int32_t)PowerConstants::MAX_SLEEP_DEFER_MS))
        enterDeepSleep();

    // Idle until an event (LoRa IRQ, BLE, button) or the next thing that is due
    const uint32_t ledMs = ledManager.update();
    LoopWake::wait(min(ledMs, loraManager.needsPolling() || delivering ? PowerConstants::LOOP_ACTIVE_WAIT_MS
                                                                       : PowerConstants::LOOP_IDLE_WAIT_MS));
}

static void onLoRaReceived(const LoRaPacket &packet)
{
    LOG_I(TAG, "LoRa packet received: %u bytes, RSSI %d dBm, SNR %.1f dB",
          (unsigned)packet.len, packet.rssi, packet.snr);
    lastRssi = packet.rssi;
    lastSnr = packet.snr;
    bleManager.updateDeviceInfo();
    updateDisplay();
    ledManager.blink(LEDConstants::RX_BLINKS, LEDManager::Blue);

    Message msg;
    if (!msg.deserialize(packet.buffer, packet.len))
    {
        LOG_W(TAG, "Not a valid message");
        return;
    }

    // CAD handles collision avoidance, so the ACK needs no delay
    const bool isText = msg.type == MessageType::Text;
    if (isText && !transmit(Message::createAck(msg.textData.seq)))
        LOG_E(TAG, "Failed to queue ACK");

    // Text messages wait for a client that can receive them; ACKs are only useful now
    const bool sent = bleManager.sendMessage(msg);
    if (isText && !sent)
        messageBuffer.add(msg);
    if (isText || sent)
        extendAwake();
}

static void onLoRaTransmitted(bool success)
{
    if (success)
    {
        LOG_I(TAG, "LoRa transmission complete");
        ledManager.blink(LEDConstants::TX_BLINKS, LEDManager::Red);
    }
}
