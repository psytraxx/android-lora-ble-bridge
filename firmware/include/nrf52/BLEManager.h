#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <bluefruit.h>
#include "common/FirmwareConfig.h"
#include "common/MessageQueue.h"

/**
 * @brief GATT server for one phone, based on Bluefruit
 *
 * Same interface as the ESP32 version. Bluefruit calls the static callbacks in its own
 * task. They only set flags, fill the queue and wake the main loop.
 */
class BLEManager
{
public:
    using InfoProvider = DeviceInfoData (*)();

    /// Messages written by the phone go to rxQueue; infoProvider supplies the device info
    BLEManager(MessageQueue &rxQueue, InfoProvider infoProvider)
        : queue(rxQueue), provideInfo(infoProvider) { instance = this; }

    bool setup(const char *deviceName);

    void startAdvertising();
    void stopAdvertising();

    bool isConnected() const { return connected; }

    /// True once the client has enabled notifications, i.e. is ready to receive
    bool canSend() const { return connected && notificationsEnabled; }

    /// Send a message as notification; false if it could not be sent
    bool sendMessage(const Message &msg);

    /// Refresh the device info characteristic
    void updateDeviceInfo();

private:
    static void onConnect(uint16_t connection);
    static void onDisconnect(uint16_t connection, uint8_t reason);
    static void onWrite(uint16_t connection, BLECharacteristic *characteristic, uint8_t *data, uint16_t len);
    static void onSubscribe(uint16_t connection, BLECharacteristic *characteristic, uint16_t value);

    static BLEManager *instance; // Bluefruit callbacks carry no user argument

    MessageQueue &queue;
    InfoProvider provideInfo;
    BLEDis deviceInformation;
    BLEService service{BLEConstants::SERVICE_UUID};
    BLECharacteristic txCharacteristic{BLEConstants::TX_CHARACTERISTIC_UUID};
    BLECharacteristic rxCharacteristic{BLEConstants::RX_CHARACTERISTIC_UUID};
    BLECharacteristic infoCharacteristic{BLEConstants::INFO_CHARACTERISTIC_UUID};
    volatile bool connected = false;
    volatile bool notificationsEnabled = false;
};

#endif // BLE_MANAGER_H
