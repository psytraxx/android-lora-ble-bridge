#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <NimBLEDevice.h>
#include "common/FirmwareConfig.h"
#include "common/MessageQueue.h"

/**
 * @brief GATT server for one phone, based on NimBLE
 *
 * NimBLE calls the overridden callbacks in its own task. They only set flags, fill the
 * queue and wake the main loop.
 */
class BLEManager : private NimBLEServerCallbacks, private NimBLECharacteristicCallbacks
{
public:
    using InfoProvider = DeviceInfoData (*)();

    /// Messages written by the phone go to rxQueue; infoProvider supplies the device info
    BLEManager(MessageQueue &rxQueue, InfoProvider infoProvider)
        : queue(rxQueue), provideInfo(infoProvider) {}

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
    void onConnect(NimBLEServer *server, NimBLEConnInfo &info) override;
    void onDisconnect(NimBLEServer *server, NimBLEConnInfo &info, int reason) override;
    void onRead(NimBLECharacteristic *characteristic, NimBLEConnInfo &info) override;
    void onWrite(NimBLECharacteristic *characteristic, NimBLEConnInfo &info) override;
    void onSubscribe(NimBLECharacteristic *characteristic, NimBLEConnInfo &info, uint16_t value) override;

    MessageQueue &queue;
    InfoProvider provideInfo;
    NimBLECharacteristic *txCharacteristic = nullptr;
    NimBLECharacteristic *rxCharacteristic = nullptr;
    NimBLECharacteristic *infoCharacteristic = nullptr;
    volatile bool connected = false;
    volatile bool notificationsEnabled = false;
};

#endif // BLE_MANAGER_H
