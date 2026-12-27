#ifndef MESSAGE_BUFFER_H
#define MESSAGE_BUFFER_H

#include "common/FirmwareConfig.h"
#include "common/Protocol.h"

/**
 * @brief Persistent storage for the buffer image, implemented once per platform
 *        (ESP32: NVS, nRF52: LittleFS)
 */
namespace BufferStorage
{
    bool begin();

    /// Read the stored image into data; returns its size, or 0 if there is none
    size_t load(uint8_t *data, size_t maxLen);

    /// Atomically replace the stored image (len 0 removes it)
    bool save(const uint8_t *data, size_t len);
}

/**
 * @brief FIFO of text messages waiting for a BLE client; survives deep sleep and resets
 *
 * The RAM image is a sequence of [length:2][serialized message] records, oldest first,
 * and is written to flash as a whole on every change. Drops the oldest when full.
 */
class MessageBuffer
{
public:
    bool begin();
    bool add(const Message &msg);
    bool peek(Message &msg);
    void popFront();
    int getCount() const { return count; }
    bool isEmpty() const { return count == 0; }

private:
    static constexpr size_t MAX_RECORD = sizeof(uint16_t) + BufferConstants::MAX_PROTOCOL_MESSAGE;

    uint8_t data[BufferConstants::MAX_BUFFERED_MESSAGES * MAX_RECORD];
    size_t used = 0;
    int count = 0;

    /// Payload length of the record at offset, or 0 if it is invalid or truncated
    uint16_t recordLength(size_t offset) const;
    void removeFront();
};

#endif // MESSAGE_BUFFER_H
