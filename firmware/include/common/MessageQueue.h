#ifndef MESSAGE_QUEUE_H
#define MESSAGE_QUEUE_H

#include "common/LoopWake.h"
#include "common/Protocol.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#else
#include <FreeRTOS.h>
#include <queue.h>
#endif

/**
 * @brief Thread-safe, non-blocking message queue between the BLE task and the main loop
 */
class MessageQueue
{
public:
    /// Returns false if the queue is full; otherwise wakes the main loop
    bool push(const Message &msg)
    {
        if (xQueueSend(handle, &msg, 0) != pdTRUE)
            return false;
        LoopWake::signal();
        return true;
    }

    /// Returns false if the queue is empty
    bool pop(Message &msg) { return xQueueReceive(handle, &msg, 0) == pdTRUE; }

private:
    static constexpr int QUEUE_SIZE = 10;
    QueueHandle_t handle = xQueueCreate(QUEUE_SIZE, sizeof(Message));
};

#endif // MESSAGE_QUEUE_H
