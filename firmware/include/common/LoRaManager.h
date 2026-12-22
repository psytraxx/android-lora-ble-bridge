#ifndef LORA_MANAGER_H
#define LORA_MANAGER_H

#include <RadioLib.h>
#include "common/FirmwareConfig.h"

/// Received LoRa packet with signal quality
struct LoRaPacket
{
    uint8_t buffer[RADIOLIB_SX126X_MAX_PACKET_LENGTH];
    size_t len;
    int rssi;  // dBm
    float snr; // dB
};

/**
 * @brief Non-blocking SX1262 driver: duty-cycle RX, and TX with channel activity detection
 *
 * The SX126x holds DIO1 HIGH until its interrupt flags are cleared, so process() works
 * from the pin level and the ISR only has to wake the main loop.
 */
class LoRaManager
{
public:
    /// Both callbacks run in the main loop, from process() or begin()
    using ReceiveCallback = void (*)(const LoRaPacket &packet);
    using TransmitCallback = void (*)(bool success);

    LoRaManager(ReceiveCallback onReceive, TransmitCallback onTransmit)
        : receiveCallback(onReceive), transmitCallback(onTransmit) {}

    LoRaManager(const LoRaManager &) = delete;
    LoRaManager &operator=(const LoRaManager &) = delete;

    /**
     * @brief Initialize the radio and start duty-cycle RX
     * @param loraWake True after a deep sleep wake by DIO1: delivers the packet that the
     *                 radio is still holding, before resetting it
     */
    bool begin(bool loraWake);

    /// Enqueue a packet; it is sent once CAD finds the channel free
    bool queueTransmit(const uint8_t *data, size_t len);

    /// Call regularly from the main loop
    void process();

    /// True while a transmission is queued or in progress
    bool isBusy() const { return state != State::Receiving || txQueueCount > 0; }

    /// True while process() must run at a finer grain than the radio interrupts
    bool needsPolling() const { return state == State::TxSettling || (state == State::Receiving && txQueueCount > 0); }

    /// Start RX. Duty-cycle RX saves power; continuous RX also catches a packet whose
    /// preamble is already in flight.
    bool startReceive(bool dutyCycle);

private:
    enum class State : uint8_t
    {
        Receiving,
        Transmitting,
        TxSettling // Brief settle period between TX and RX
    };

    struct TxPacket
    {
        uint8_t data[BufferConstants::MAX_PROTOCOL_MESSAGE];
        size_t len;
    };

    bool initRadio();
    bool readPacket(LoRaPacket &packet);
    void processTxQueue();
    void transmitQueueHead();

    Module module{LORA_SS, LORA_DIO0, LORA_RST, LORA_BUSY};
    SX1262 radio{&module};
    State state = State::Receiving;
    ReceiveCallback receiveCallback;
    TransmitCallback transmitCallback;

    static constexpr int TX_QUEUE_SIZE = 5;
    TxPacket txQueue[TX_QUEUE_SIZE];
    int txQueueHead = 0;
    int txQueueCount = 0;

    int cadRetries = 0;

    /// millis() of the current wait: CAD backoff, lost TX_DONE recovery or TX settling
    uint32_t deadline = 0;
    bool deadlinePassed() const { return (int32_t)(millis() - deadline) >= 0; }
};

#endif // LORA_MANAGER_H
