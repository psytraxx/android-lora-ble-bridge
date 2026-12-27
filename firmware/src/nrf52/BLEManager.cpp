#include "nrf52/BLEManager.h"
#include "common/Logging.h"
#include "common/LoopWake.h"

static const char *TAG = "BLE";

BLEManager *BLEManager::instance = nullptr;

bool BLEManager::setup(const char *deviceName)
{
    Bluefruit.autoConnLed(false);                  // Blinks/lights the blue LED while advertising/connected
    Bluefruit.configPrphBandwidth(BANDWIDTH_MAX); // Also sets the maximum MTU
    if (!Bluefruit.begin())
        return false;
    Bluefruit.setTxPower(BLEConstants::TX_POWER_DBM);
    Bluefruit.setName(deviceName);
    Bluefruit.Periph.setConnectCallback(onConnect);
    Bluefruit.Periph.setDisconnectCallback(onDisconnect);

    deviceInformation.setManufacturer("Adafruit Industries");
    deviceInformation.setModel("nRF52840 LoRa");
    deviceInformation.begin();

    service.begin();

    txCharacteristic.setProperties(CHR_PROPS_READ | CHR_PROPS_NOTIFY);
    txCharacteristic.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
    txCharacteristic.setCccdWriteCallback(onSubscribe);
    txCharacteristic.setMaxLen(BufferConstants::MAX_PROTOCOL_MESSAGE);
    txCharacteristic.begin();

    rxCharacteristic.setProperties(CHR_PROPS_WRITE | CHR_PROPS_WRITE_WO_RESP);
    rxCharacteristic.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);
    rxCharacteristic.setWriteCallback(onWrite);
    rxCharacteristic.setMaxLen(BufferConstants::MAX_PROTOCOL_MESSAGE);
    rxCharacteristic.begin();

    // The stack answers reads from the stored value, see updateDeviceInfo()
    infoCharacteristic.setProperties(CHR_PROPS_READ);
    infoCharacteristic.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
    infoCharacteristic.setFixedLen(DeviceInfoData::SIZE);
    infoCharacteristic.begin();
    updateDeviceInfo();

    Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
    Bluefruit.Advertising.addTxPower();
    Bluefruit.Advertising.addService(service);
    Bluefruit.Advertising.addName();
    Bluefruit.ScanResponse.addName();
    Bluefruit.Advertising.restartOnDisconnect(false); // Restarted by the main loop
    Bluefruit.Advertising.setInterval(BLEConstants::ADV_MIN_INTERVAL, BLEConstants::ADV_MAX_INTERVAL);
    Bluefruit.Advertising.setFastTimeout(30); // Seconds at the minimum interval
    return true;
}

void BLEManager::startAdvertising()
{
    if (!Bluefruit.Advertising.start(0)) // 0 = no timeout
        LOG_E(TAG, "Failed to start advertising");
}

void BLEManager::stopAdvertising()
{
    Bluefruit.Advertising.stop();
}

bool BLEManager::sendMessage(const Message &msg)
{
    uint8_t buf[BufferConstants::MAX_PROTOCOL_MESSAGE];
    const int len = msg.serialize(buf, sizeof(buf));
    if (len <= 0 || !canSend() || !txCharacteristic.notify(buf, len))
    {
        LOG_W(TAG, "Message not sent (connected: %d, notifications: %d)", connected, notificationsEnabled);
        return false;
    }
    return true;
}

void BLEManager::updateDeviceInfo()
{
    uint8_t buf[DeviceInfoData::SIZE];
    provideInfo().serialize(buf);
    infoCharacteristic.write(buf, sizeof(buf));
}

void BLEManager::onConnect(uint16_t)
{
    // No getPeerName() here: it is a blocking GATT read that competes with the client's
    // own service discovery. No requestMtuExchange() either: it leaves the client's own
    // MTU request unanswered, which stalls the connection for 30 s. Bluefruit answers it.
    LOG_I(TAG, "Connected");
    instance->notificationsEnabled = false;
    instance->connected = true;
    LoopWake::signal();
}

void BLEManager::onDisconnect(uint16_t, uint8_t reason)
{
    LOG_I(TAG, "Disconnected, reason %d", reason);
    instance->connected = false;
    instance->notificationsEnabled = false;
    LoopWake::signal();
}

void BLEManager::onWrite(uint16_t, BLECharacteristic *, uint8_t *data, uint16_t len)
{
    Message msg;
    if (!msg.deserialize(data, len))
        LOG_E(TAG, "Invalid message, %d bytes", len);
    else if (!instance->queue.push(msg))
        LOG_E(TAG, "Queue full, message dropped");
}

void BLEManager::onSubscribe(uint16_t connection, BLECharacteristic *, uint16_t value)
{
    const bool enabled = value & BLE_GATT_HVX_NOTIFICATION;
    LOG_I(TAG, "Notifications %s", enabled ? "enabled" : "disabled");
    instance->notificationsEnabled = enabled;
    if (enabled)
        Bluefruit.Connection(connection)->requestConnectionParameter(
            BLEConstants::CONN_INTERVAL, BLEConstants::CONN_SLAVE_LATENCY, BLEConstants::SUPERVISION_TIMEOUT);
    LoopWake::signal();
}
