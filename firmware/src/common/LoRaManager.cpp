#include "common/LoRaManager.h"
#include "common/Logging.h"
#include "common/LoopWake.h"
#include <Arduino.h>
#include <SPI.h>

static const char *TAG = "LoRa";

bool LoRaManager::begin(bool loraWake)
{
#if defined(ARDUINO_ARCH_ESP32)
    SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
#else
    SPI.begin(); // Pins are fixed by the board variant
#endif

    // Fetch the packet that woke us before initRadio() resets the chip
    LoRaPacket packet;
    bool hasPacket = false;
    if (loraWake)
    {
        // Only the SPI side of radio.begin(): without it RadioLib sends malformed commands
        module.init();
        pinMode(LORA_DIO0, INPUT);
        module.spiConfig.widths[RADIOLIB_MODULE_SPI_WIDTH_ADDR] = Module::BITS_16;
        module.spiConfig.widths[RADIOLIB_MODULE_SPI_WIDTH_CMD] = Module::BITS_8;
        module.spiConfig.statusPos = 1;
        module.spiConfig.cmds[RADIOLIB_MODULE_SPI_COMMAND_READ] = RADIOLIB_SX126X_CMD_READ_REGISTER;
        module.spiConfig.cmds[RADIOLIB_MODULE_SPI_COMMAND_WRITE] = RADIOLIB_SX126X_CMD_WRITE_REGISTER;
        module.spiConfig.cmds[RADIOLIB_MODULE_SPI_COMMAND_NOP] = RADIOLIB_SX126X_CMD_NOP;
        module.spiConfig.cmds[RADIOLIB_MODULE_SPI_COMMAND_STATUS] = RADIOLIB_SX126X_CMD_GET_STATUS;
        module.spiConfig.stream = true;
        hasPacket = readPacket(packet);
    }

    bool ok = initRadio();
    for (int attempt = 1; !ok && attempt < LoRaConstants::INIT_RETRY_COUNT; attempt++)
    {
        delay(LoRaConstants::INIT_RETRY_DELAY_MS);
        ok = initRadio();
    }
    if (!ok)
        return false;

    // Seed random() from radio noise so that CAD backoff differs between nodes
    // (it is otherwise unseeded on nRF52)
    uint32_t seed = 0;
    for (int i = 0; i < 4; i++)
        seed = (seed << 8) | radio.randomByte();
    randomSeed(seed);

    radio.setDio1Action(LoopWake::signalFromISR);
    ok = startReceive(true);

    if (hasPacket)
        receiveCallback(packet);
    return ok;
}

bool LoRaManager::initRadio()
{
    ConfigLoRa_t config;
    config.frequency = LoRaConstants::FREQUENCY_HZ;
    config.bandwidth = LoRaConstants::BANDWIDTH_HZ;
    config.spreadingFactor = LoRaConstants::SPREADING_FACTOR;
    config.codingRate = LoRaConstants::CODING_RATE;
    config.syncWord = LoRaConstants::SYNC_WORD;
    config.power = LoRaConstants::TX_POWER;
    config.preambleLength = LoRaConstants::PREAMBLE_LENGTH;

    // begin() also enables the CRC, the DC-DC regulator and DIO2 as RF switch
    radio.tcxoVoltage = Voltage1V8;
    int16_t result = radio.begin(config);
    if (result != RADIOLIB_ERR_NONE)
    {
        LOG_E(TAG, "Init failed, code %d", result);
        return false;
    }

#if defined(LORA_RF_SWITCH)
    // External RXEN line, in addition to DIO2 (Wio-SX1262)
    radio.setRfSwitchPins(LORA_RF_SWITCH, RADIOLIB_NC);
#endif

    // Boosted gain: +2-3 dB sensitivity. Optional, RX also works without it.
    result = radio.setRxBoostedGainMode(true);
    if (result != RADIOLIB_ERR_NONE)
        LOG_W(TAG, "Failed to enable boosted RX gain, code %d", result);

    // Protects the PA from over-current
    result = radio.setCurrentLimit(LORA_MAX_CURRENT);
    if (result != RADIOLIB_ERR_NONE)
    {
        LOG_E(TAG, "Failed to set current limit, code %d", result);
        return false;
    }

    LOG_I(TAG, "Ready: %lu Hz, BW %lu Hz, SF%d, CR 4/%d, %d dBm", (unsigned long)LoRaConstants::FREQUENCY_HZ,
          (unsigned long)LoRaConstants::BANDWIDTH_HZ, LoRaConstants::SPREADING_FACTOR,
          LoRaConstants::CODING_RATE, LoRaConstants::TX_POWER);
    return true;
}

bool LoRaManager::startReceive(bool dutyCycle)
{
    state = State::Receiving;
    const int16_t result = dutyCycle ? radio.startReceiveDutyCycleAuto(LoRaConstants::PREAMBLE_LENGTH)
                                     : radio.startReceive();
    if (result != RADIOLIB_ERR_NONE)
    {
        LOG_E(TAG, "Failed to start RX, code %d", result);
        return false;
    }
    LOG_D(TAG, "RX started (duty cycle: %d)", dutyCycle);
    return true;
}

bool LoRaManager::readPacket(LoRaPacket &packet)
{
    packet.len = radio.getPacketLength();
    if (packet.len == 0 || packet.len > sizeof(packet.buffer))
    {
        LOG_W(TAG, "No valid packet, length %u", (unsigned)packet.len);
        return false;
    }

    const int16_t result = radio.readData(packet.buffer, packet.len);
    if (result != RADIOLIB_ERR_NONE)
    {
        LOG_W(TAG, "Read failed, code %d%s", result, result == RADIOLIB_ERR_CRC_MISMATCH ? " (CRC)" : "");
        return false;
    }
    packet.rssi = radio.getRSSI();
    packet.snr = radio.getSNR();
    return true;
}

bool LoRaManager::queueTransmit(const uint8_t *data, size_t len)
{
    if (len == 0 || len > sizeof(TxPacket::data) || txQueueCount >= TX_QUEUE_SIZE)
    {
        LOG_E(TAG, "Cannot queue %u bytes, queue depth %d", (unsigned)len, txQueueCount);
        return false;
    }

    TxPacket &packet = txQueue[(txQueueHead + txQueueCount) % TX_QUEUE_SIZE];
    memcpy(packet.data, data, len);
    packet.len = len;
    txQueueCount++;
    return true;
}

void LoRaManager::transmitQueueHead()
{
    TxPacket &packet = txQueue[txQueueHead];
    txQueueHead = (txQueueHead + 1) % TX_QUEUE_SIZE;
    txQueueCount--;
    cadRetries = 0;

    state = State::Transmitting;
    const int16_t result = radio.startTransmit(packet.data, packet.len);
    if (result != RADIOLIB_ERR_NONE)
    {
        LOG_E(TAG, "Failed to start TX, code %d", result);
        startReceive(true);
        transmitCallback(false);
        return;
    }

    // Recovers from a lost TX_DONE
    deadline = millis() + (uint32_t)(radio.getTimeOnAir(packet.len) / 1000) + LoRaConstants::TIMING_MARGIN_MS;
}

void LoRaManager::processTxQueue()
{
    // Still backing off after a busy channel: keep listening, the other node's packet
    // may be arriving right now
    if (cadRetries > 0 && !deadlinePassed())
        return;

    const int16_t result = radio.scanChannel();
    if (result == RADIOLIB_CHANNEL_FREE)
    {
        transmitQueueHead();
        return;
    }
    if (result != RADIOLIB_LORA_DETECTED)
    {
        LOG_E(TAG, "CAD failed, code %d", result);
        startReceive(true);
        return;
    }

    cadRetries++;
    LOG_I(TAG, "CAD: channel busy (%d/%d)", cadRetries, LoRaConstants::CAD_MAX_RETRIES);
    if (cadRetries >= LoRaConstants::CAD_MAX_RETRIES)
    {
        LOG_W(TAG, "CAD: max retries reached, transmitting anyway");
        transmitQueueHead();
        return;
    }

    // Back off long enough for the detected packet to finish, and receive it meanwhile
    deadline = millis() + LoRaConstants::CAD_BACKOFF_BASE_MS + random(LoRaConstants::CAD_BACKOFF_JITTER_MS);
    startReceive(false);
}

void LoRaManager::process()
{
    const bool irqPending = digitalRead(LORA_DIO0) == HIGH;

    switch (state)
    {
    case State::Receiving:
        if (irqPending)
        {
            LoRaPacket packet;
            const bool received = readPacket(packet);
            startReceive(true);
            if (received)
                receiveCallback(packet);
        }
        else if (txQueueCount > 0)
        {
            processTxQueue();
        }
        break;

    case State::Transmitting:
        if (irqPending)
        {
            state = State::TxSettling;
            deadline = millis() + LoRaConstants::RX_SETTLE_TIME_MS;
            transmitCallback(true);
        }
        else if (deadlinePassed())
        {
            LOG_E(TAG, "TX timeout, returning to RX");
            radio.finishTransmit();
            startReceive(true);
            transmitCallback(false);
        }
        break;

    case State::TxSettling:
        if (deadlinePassed())
            startReceive(true);
        break;
    }
}
