#include "esp32/BLEManager.h"
#include "common/Logging.h"
#include "common/LoopWake.h"

static const char *TAG = "BLE";

bool BLEManager::setup(const char *deviceName)
{
    if (!NimBLEDevice::init(deviceName))
        return false;
    NimBLEDevice::setPower(BLEConstants::TX_POWER_LEVEL);
    LOG_I(TAG, "MAC address: %s", NimBLEDevice::getAddress().toString().c_str());

    NimBLEServer *server = NimBLEDevice::createServer();
    server->setCallbacks(this, false);

    NimBLEService *service = server->createService(BLEConstants::SERVICE_UUID);
    txCharacteristic = service->createCharacteristic(
        BLEConstants::TX_CHARACTERISTIC_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY);
    rxCharacteristic = service->createCharacteristic(
        BLEConstants::RX_CHARACTERISTIC_UUID,
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::NOTIFY);
    infoCharacteristic = service->createCharacteristic(
        BLEConstants::INFO_CHARACTERISTIC_UUID,
        NIMBLE_PROPERTY::READ);
    for (NimBLECharacteristic *characteristic : {txCharacteristic, rxCharacteristic, infoCharacteristic})
        characteristic->setCallbacks(this);

    NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
    advertising->addServiceUUID(BLEConstants::SERVICE_UUID);
    advertising->enableScanResponse(true);
    advertising->setMinInterval(BLEConstants::ADV_MIN_INTERVAL);
    advertising->setMaxInterval(BLEConstants::ADV_MAX_INTERVAL);
    advertising->setName(deviceName);
    return true;
}

void BLEManager::startAdvertising()
{
    if (!NimBLEDevice::startAdvertising())
        LOG_E(TAG, "Failed to start advertising");
}

void BLEManager::stopAdvertising()
{
    NimBLEDevice::stopAdvertising();
}

bool BLEManager::sendMessage(const Message &msg)
{
    uint8_t buf[BufferConstants::MAX_PROTOCOL_MESSAGE];
    const int len = msg.serialize(buf, sizeof(buf));
    if (len <= 0 || !canSend() || !txCharacteristic->notify(buf, len))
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
    infoCharacteristic->setValue(buf, sizeof(buf));
}

void BLEManager::onConnect(NimBLEServer *, NimBLEConnInfo &info)
{
    LOG_I(TAG, "Connected: %s", info.getAddress().toString().c_str());
    notificationsEnabled = false;
    connected = true;
    LoopWake::signal();
}

void BLEManager::onDisconnect(NimBLEServer *, NimBLEConnInfo &, int reason)
{
    LOG_I(TAG, "Disconnected, reason %d", reason);
    connected = false;
    notificationsEnabled = false;
    LoopWake::signal();
}

void BLEManager::onRead(NimBLECharacteristic *characteristic, NimBLEConnInfo &)
{
    if (characteristic == infoCharacteristic)
        updateDeviceInfo();
}

void BLEManager::onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &)
{
    if (characteristic != rxCharacteristic)
        return;
    const NimBLEAttValue value = characteristic->getValue();
    Message msg;
    if (!msg.deserialize(value.data(), value.length()))
        LOG_E(TAG, "Invalid message, %d bytes", (int)value.length());
    else if (!queue.push(msg))
        LOG_E(TAG, "Queue full, message dropped");
}

void BLEManager::onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &info, uint16_t value)
{
    if (characteristic != txCharacteristic)
        return;
    notificationsEnabled = value & 0x0001;
    LOG_I(TAG, "Notifications %s", notificationsEnabled ? "enabled" : "disabled");
    if (notificationsEnabled)
        NimBLEDevice::getServer()->updateConnParams(info.getConnHandle(), BLEConstants::CONN_INTERVAL,
                                                    BLEConstants::CONN_INTERVAL, BLEConstants::CONN_SLAVE_LATENCY,
                                                    BLEConstants::SUPERVISION_TIMEOUT);
    LoopWake::signal();
}
