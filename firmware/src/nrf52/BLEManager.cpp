#include "nrf52/BLEManager.h"
#include "nrf52/PowerManager.h"
#include "common/Logging.h"

static const char *TAG = "BLE";

// Static instance for callbacks
BLEManager *BLEManager::instance = nullptr;

BLEManager::BLEManager(MessageQueue *bleToLoraQueue)
    : dataService(BLEConstants::SERVICE_UUID),
      txCharacteristic(BLEConstants::TX_CHARACTERISTIC_UUID),
      rxCharacteristic(BLEConstants::RX_CHARACTERISTIC_UUID),
      infoCharacteristic(BLEConstants::INFO_CHARACTERISTIC_UUID),
      bleToLoraQueue(bleToLoraQueue)
{
    instance = this;
}

bool BLEManager::setup(const char *deviceName)
{
    deviceNameStr = String(deviceName);
    LOG_I(TAG, "Initializing BLE: %s", deviceName);

    // Initialize Bluefruit with max bandwidth (which also sets max MTU)
    Bluefruit.configPrphBandwidth(BANDWIDTH_MAX);
    if (!Bluefruit.begin())
    {
        LOG_E(TAG, "Failed to initialize Bluefruit");
        return false;
    }
    Bluefruit.setTxPower(BLEConstants::TX_POWER_DBM);
    Bluefruit.setName(deviceName);

    // Log MAC address for debugging
    uint8_t mac[6];
    Bluefruit.getAddr(mac);
    LOG_I(TAG, "BLE MAC Address: %02X:%02X:%02X:%02X:%02X:%02X",
          mac[5], mac[4], mac[3], mac[2], mac[1], mac[0]);

    // Set connection callbacks
    Bluefruit.Periph.setConnectCallback(BLEManager::connectCallback);
    Bluefruit.Periph.setDisconnectCallback(BLEManager::disconnectCallback);

    // Configure Device Information Service
    bledis.setManufacturer("Adafruit Industries");
    bledis.setModel("nRF52840 LoRa");
    bledis.begin();

    // Configure custom LoRa Service
    dataService.begin();

    // Configure TX Characteristic (ESP32 -> Android)
    txCharacteristic.setProperties(CHR_PROPS_READ | CHR_PROPS_NOTIFY);
    txCharacteristic.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
    txCharacteristic.setCccdWriteCallback(BLEManager::cccdCallback);
    txCharacteristic.setMaxLen(BufferConstants::MAX_PROTOCOL_MESSAGE);
    txCharacteristic.begin();

    // Configure RX Characteristic (Android -> ESP32)
    rxCharacteristic.setProperties(CHR_PROPS_WRITE | CHR_PROPS_WRITE_WO_RESP);
    rxCharacteristic.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);
    rxCharacteristic.setWriteCallback(BLEManager::rxWriteCallback);
    rxCharacteristic.setMaxLen(BufferConstants::MAX_PROTOCOL_MESSAGE);
    rxCharacteristic.begin();

    // Configure Device Info Characteristic (read-only, 16 bytes)
    // Note: We set the value directly rather than using a read authorize callback,
    // as Bluefruit's authorize callback has different semantics than ESP32's NimBLE.
    infoCharacteristic.setProperties(CHR_PROPS_READ);
    infoCharacteristic.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);
    infoCharacteristic.setFixedLen(16);
    infoCharacteristic.begin();

    // Set initial device info value (will be updated periodically)
    updateDeviceInfo();

    LOG_I(TAG, "Initialized successfully");
    return true;
}

void BLEManager::startAdvertising()
{
    LOG_I(TAG, "Starting advertising");

    // Advertising packet
    Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
    Bluefruit.Advertising.addTxPower();
    Bluefruit.Advertising.addService(dataService);
    Bluefruit.Advertising.addName();

    // Secondary Scan Response packet (optional)
    Bluefruit.ScanResponse.addName();

    // Start advertising - restart handled manually in onBleDisconnected callback
    Bluefruit.Advertising.restartOnDisconnect(false);
    Bluefruit.Advertising.setInterval(BLEConstants::ADV_MIN_INTERVAL, BLEConstants::ADV_MAX_INTERVAL);
    Bluefruit.Advertising.setFastTimeout(30); // Fast advertising for 30 seconds
    Bluefruit.Advertising.start(0);           // 0 = Don't stop advertising after n seconds
}

void BLEManager::stopAdvertising()
{
    LOG_I(TAG, "Stopping advertising");
    Bluefruit.Advertising.stop();
}

void BLEManager::disconnect()
{
    if (Bluefruit.connected())
    {
        LOG_I(TAG, "Disconnecting client");
        Bluefruit.disconnect(Bluefruit.connHandle());
    }
}

bool BLEManager::isConnected() const
{
    return isConnectedFlag;
}

bool BLEManager::sendMessage(const Message &msg)
{
    if (!isConnected() || !notificationsEnabled)
    {
        LOG_W(TAG, "Cannot send: not connected or notifications disabled");
        return false;
    }

    // Serialize message
    uint8_t buffer[BufferConstants::MAX_PROTOCOL_MESSAGE];
    int length = msg.serialize(buffer, sizeof(buffer));

    if (length <= 0)
    {
        LOG_E(TAG, "Failed to serialize message");
        return false;
    }

    // Send notification
    bool success = txCharacteristic.notify(buffer, length);

    if (success)
    {
        int seq = (msg.type == MessageType::Ack) ? msg.ackData.seq : msg.textData.seq;
        LOG_D(TAG, "Sent message, type: %d, seq: %d, size: %d", (int)msg.type, seq, length);
    }
    else
    {
        LOG_E(TAG, "Failed to send notification");
    }

    return success;
}

void BLEManager::setConnectionCallbacks(void (*onConnect)(), void (*onDisconnect)())
{
    connectCallback_user = onConnect;
    disconnectCallback_user = onDisconnect;
}

// Static callback implementations
void BLEManager::connectCallback(uint16_t conn_handle)
{
    if (instance)
    {
        BLEConnection *connection = Bluefruit.Connection(conn_handle);

        // No getPeerName() here: it is a blocking GATT read against the
        // central that competes with the central's own service discovery.
        LOG_I(TAG, "Connected (conn=%d)", conn_handle);

        instance->isConnectedFlag = true;

        // Update device info characteristic with fresh data
        instance->updateDeviceInfo();

        // Power-optimized connection parameters are requested only once the
        // client enables notifications (see handleCccdWrite). Requesting a
        // 200ms interval here slows the central's GATT discovery to a crawl -
        // Chrome on Android needs dozens of round trips and times out.
        if (connection)
        {
            // Request MTU exchange for larger packets
            connection->requestMtuExchange(BufferConstants::MAX_PROTOCOL_MESSAGE + 3);
            LOG_I(TAG, "Requested MTU exchange to %d", BufferConstants::MAX_PROTOCOL_MESSAGE + 3);
        }

        if (instance->connectCallback_user)
        {
            instance->connectCallback_user();
        }
    }
}

void BLEManager::disconnectCallback(uint16_t conn_handle, uint8_t reason)
{
    (void)conn_handle;

    if (instance)
    {
        LOG_I(TAG, "Disconnected, reason: %d", reason);

        instance->isConnectedFlag = false;
        instance->notificationsEnabled = false;

        if (instance->disconnectCallback_user)
        {
            instance->disconnectCallback_user();
        }
    }
}

void BLEManager::rxWriteCallback(uint16_t conn_hdl, BLECharacteristic *chr, uint8_t *data, uint16_t len)
{
    (void)conn_hdl;
    (void)chr;

    if (instance)
    {
        instance->handleRxWrite(data, len);
    }
}

void BLEManager::cccdCallback(uint16_t conn_hdl, BLECharacteristic *chr, uint16_t value)
{
    (void)chr;

    if (instance)
    {
        instance->handleCccdWrite(value);

        // Enabling notifications is the client's last setup step, so discovery
        // is done: now it is safe to drop to the power-optimized interval.
        if (value & BLE_GATT_HVX_NOTIFICATION)
        {
            BLEConnection *connection = Bluefruit.Connection(conn_hdl);
            if (connection)
            {
                connection->requestConnectionParameter(160, 0, 400);
                LOG_I(TAG, "Requested power-optimized connection params (200ms interval)");
            }
        }
    }
}

// Internal handlers
void BLEManager::handleRxWrite(uint8_t *data, uint16_t len)
{
    LOG_D(TAG, "RX received %d bytes", len);

    if (len == 0 || len > BufferConstants::MAX_PROTOCOL_MESSAGE)
    {
        LOG_E(TAG, "Invalid message length");
        return;
    }

    // Deserialize message
    Message msg;
    if (!msg.deserialize(data, len))
    {
        LOG_E(TAG, "Failed to deserialize message");
        return;
    }

    // Send to LoRa queue
    if (bleToLoraQueue != nullptr)
    {
        if (!bleToLoraQueue->push(msg))
        {
            LOG_E(TAG, "Queue full");
        }
        else
        {
            LOG_D(TAG, "Message queued for LoRa, type: %d", (int)msg.type);
        }
    }
}

void BLEManager::handleCccdWrite(uint16_t value)
{
    if (value & BLE_GATT_HVX_NOTIFICATION)
    {
        LOG_I(TAG, "TX notifications enabled by client");
        notificationsEnabled = true;
    }
    else
    {
        LOG_I(TAG, "TX notifications disabled by client");
        notificationsEnabled = false;
    }
}

void BLEManager::updateDeviceInfo()
{
    DeviceInfoData info;
    if (infoProvider)
    {
        info = infoProvider();
    }
    // Set the characteristic value - BLE stack will return this on reads
    uint8_t buf[16];
    info.serialize(buf);
    infoCharacteristic.write(buf, sizeof(buf));
    LOG_D(TAG, "Device info updated: battery=%d%%, rssi=%d, snr=%d", info.batteryLevel, info.rssi, info.snrX100);
}
