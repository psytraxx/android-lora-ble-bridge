#include "common/MessageBuffer.h"
#include "common/Logging.h"
#include <cstring>

static const char *TAG = "MsgBuf";

bool MessageBuffer::begin()
{
    if (!BufferStorage::begin())
        return false;

    // Keep the valid prefix of the stored image; anything after a bad record is lost
    const size_t stored = BufferStorage::load(data, sizeof(data));
    used = stored;
    size_t offset = 0;
    while (count < BufferConstants::MAX_BUFFERED_MESSAGES)
    {
        const uint16_t len = recordLength(offset);
        if (len == 0)
            break;
        offset += sizeof(uint16_t) + len;
        count++;
    }
    used = offset;

    if (used != stored)
        LOG_W(TAG, "Dropped %u corrupt bytes from the stored buffer", (unsigned)(stored - used));
    LOG_I(TAG, "%d buffered messages", count);
    return true;
}

bool MessageBuffer::add(const Message &msg)
{
    if (count >= BufferConstants::MAX_BUFFERED_MESSAGES)
    {
        LOG_W(TAG, "Buffer full, dropping oldest message");
        removeFront();
    }

    const int len = msg.serialize(data + used + sizeof(uint16_t), BufferConstants::MAX_PROTOCOL_MESSAGE);
    if (len <= 0)
    {
        LOG_E(TAG, "Failed to serialize message");
        return false;
    }
    const uint16_t recordLen = (uint16_t)len;
    std::memcpy(data + used, &recordLen, sizeof(recordLen));
    used += sizeof(recordLen) + recordLen;
    count++;

    LOG_I(TAG, "Message buffered (%d total)", count);
    if (!BufferStorage::save(data, used))
    {
        LOG_E(TAG, "Failed to persist buffer");
        return false;
    }
    return true;
}

bool MessageBuffer::peek(Message &msg)
{
    while (count > 0)
    {
        if (msg.deserialize(data + sizeof(uint16_t), recordLength(0)))
            return true;
        LOG_W(TAG, "Skipping corrupt message");
        popFront();
    }
    return false;
}

void MessageBuffer::popFront()
{
    if (count == 0)
        return;
    removeFront();
    if (!BufferStorage::save(data, used))
        LOG_E(TAG, "Failed to persist buffer");
}

uint16_t MessageBuffer::recordLength(size_t offset) const
{
    uint16_t len = 0;
    if (offset + sizeof(len) > used)
        return 0;
    std::memcpy(&len, data + offset, sizeof(len));
    if (len > BufferConstants::MAX_PROTOCOL_MESSAGE || offset + sizeof(len) + len > used)
        return 0;
    return len;
}

void MessageBuffer::removeFront()
{
    const size_t size = sizeof(uint16_t) + recordLength(0);
    used -= size;
    std::memmove(data, data + size, used);
    count--;
}
