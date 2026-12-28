
# Android LoRa BLE Bridge

A long-range communication system for sending text messages (up to 50 characters) and GPS coordinates via 433 MHz LoRa using ESP32/ESP32-S3 and Android devices.

## Why Not Meshtastic or MeshCore?

If you need a battle-tested, feature-rich mesh network for off-grid communication, you almost certainly want one of these instead:

- **[Meshtastic](https://meshtastic.org/)** — Open-source, encrypted mesh networking over LoRa. Supports phones, GPS tracking, channels, long-range relaying, and a large hardware ecosystem. Actively maintained with thousands of users worldwide.
- **[MeshCore](https://meshcore.co.uk/)** — Lightweight LoRa mesh protocol focused on minimal overhead and maximum range. Designed for extreme efficiency in low-bandwidth, long-range scenarios.

Both projects are **vastly superior** for general-purpose off-grid communication. They handle routing, encryption, firmware updates, community support, and proven real-world deployments.

**This project exists for one reason only:** to squeeze every last bit of performance out of a raw LoRa link for **direct point-to-point communication** — no mesh overhead, no routing tables, no protocol abstractions. Just the absolute maximum RF power, the tightest possible protocol encoding (6-bit character packing, fixed-size GPS frames), and full control over every timing parameter from preamble length to CAD backoff. Both the ESP32 and nRF52 spend the vast majority of their time in deep sleep — the SX1262 radio manages its own autonomous duty cycle, waking the MCU only on packet reception. If you need to push the physical limits of a single LoRa hop between two nodes with minimum possible power draw, this is the tool. For everything else, use Meshtastic.

## Features

- 📱 **Android App**: Modern Kotlin app with Jetpack Compose, GPS integration, and BLE communication
- 🌐 **Progressive Web App**: Cross-platform PWA with Web Bluetooth support - [Try it now!](https://psytraxx.github.io/android-lora-ble-bridge/)
- 📡 **Long Range**: 10-25 km typical range (SF11 + BW125 balanced for speed and range)
- 🔋 **Power Optimized**: Autonomous duty cycle on SX1262 (~52 days on 2500 mAh battery)
- 📦 **Message Buffering**: Buffers up to 10 messages when phone is disconnected
- ✅ **Reliable**: 64-symbol preamble with CR4/7 error correction
- 🌍 **GPS Precision**: ±1 meter accuracy (GPS sent only when available)
- ⚡ **Balanced Performance**: SF11 + BW125 provides good range with robust error correction
- 📉 **Bandwidth Efficient**: 6-bit character packing (40% smaller than UTF-8)
- 🔧 **Hardware Autonomous**: SX1262 manages duty cycle independently while ESP32 sleeps

## Architecture

### System Overview

The system uses a **unified trait-based architecture** supporting multiple platforms (ESP32 and nRF52) with a single codebase:

```mermaid
graph TD
    A[Android Phone 1<br/>- Internal GPS<br/>- Text Input<br/>- Display<br/>- Kotlin + Compose App] -->|Text + GPS Data| B[BLE]
    B --> C[ESP32/nRF52 Device<br/>LoRa Transmitter<br/>- SX1262 Module<br/>- Unified C++ Firmware]
    C -->|LoRa Transmission| D[LoRa Radio Waves]
    D --> E[ESP32/nRF52 Device<br/>LoRa Receiver<br/>- Same Unified Firmware]
    E -->|Forwarded Data| F[BLE]
    F --> G[Android Phone 2<br/>- Display<br/>- Receives Text + GPS<br/>- Same Kotlin App]

    E -->|ACK| D
    D --> C
    C -->|ACK| B
    B --> A

    subgraph "Sender Side"
        A
        B
        C
    end

    subgraph "Receiver Side"
        E
        F
        G
    end
```

### Firmware Architecture

**Trait-Based Multi-Platform Design (v3.3):**
- **Single unified main.cpp** with `setup()` and `loop()` for all platforms
- **Platform traits** provide compile-time polymorphism
- **Zero runtime overhead** (no virtual functions)
- **Loop-based architecture** - Non-blocking state machines on both platforms
- **Deep sleep support** - Wake-up reason detection to prevent message loops
- **Power optimized** - CPU scales 40-160 MHz, idle BLE links skip events, short wake windows, multiple weeks battery life (SX1262)
- **Supported platforms:** ESP32, nRF52
- **Supported radios:** SX1262 (autonomous duty cycle)

**Key Components:**
- `unified_main.cpp` - Single entry point with setup()/loop() pattern
- `PlatformTraits.h` - Platform-specific power, wake-up and sleep functions
- `BLEManager` - BLE integration (NimBLE on ESP32, Bluefruit on nRF52)
- `LoRaManager` - RadioLib integration with SX1262 support
- `MessageQueue` - Queue from the BLE task to the main loop
- `MessageBuffer` - Persistent buffer for messages waiting for a phone (`BufferStorage`: NVS on ESP32, LittleFS on nRF52)
- `Battery` - Charge level from the battery voltage
- Platform-specific managers with non-blocking operations

## Project Structure

```
android-lora-ble-bridge/
├── android/              # Android application (Kotlin + Jetpack Compose)
├── pwa/                  # Progressive Web App (TypeScript + Lit + Web Bluetooth)
├── firmware/             # Unified C++ firmware (ESP32 & nRF52 support)
│   ├── include/
│   │   ├── common/       # Platform-agnostic code
│   │   ├── esp32/        # ESP32-specific implementations
│   │   └── nrf52/        # nRF52-specific implementations
│   ├── src/
│   │   ├── unified_main.cpp  # Single entry point for all platforms
│   │   ├── common/           # Shared implementations (Protocol, LoRa, etc.)
│   │   ├── esp32/            # ESP32 platform code
│   │   └── nrf52/            # nRF52 platform code
│   ├── platformio.ini    # Build configuration for all platforms
│   └── docs/             # Firmware documentation
├── protocol.md           # Protocol specification
├── CHANGELOG.md          # Project changelog
└── README.md             # This file (you are here)
```

## Building & Installation

### Prerequisites

#### Android App
- [Android Studio](https://developer.android.com/studio) or Android SDK
- JDK 11 or higher (for Kotlin + Compose)
- Gradle (included in Android Studio)

#### ESP32/nRF52 Firmware
- [PlatformIO](https://platformio.org/) (recommended) or Arduino IDE
- USB cable for flashing
- Supported boards:
  - ESP32: Heltec Wireless Stick Lite V3, Heltec Wireless Stick V3 (with 64×32 OLED)
  - nRF52: Seeed XIAO nRF52840

#### Progressive Web App
- [Bun](https://bun.sh/) 1.x or higher

### Progressive Web App Build

#### Live Demo
🌐 **Try it now**: [https://psytraxx.github.io/android-lora-ble-bridge/](https://psytraxx.github.io/android-lora-ble-bridge/)

**Browser Requirements:**
- ✅ Chrome 79+ (Desktop: Windows, macOS, Linux)
- ✅ Chrome 56+ (Android)
- ✅ Edge 79+ (Desktop)
- ❌ iOS/Safari (Web Bluetooth not available)
- ❌ Firefox (Web Bluetooth disabled by default)

**Auto-reconnect:** once paired, the app reconnects to your device on its own whenever it wakes up
— no need to tap Connect again. Turn it off from the settings menu (⋮ icon in the navbar) if you
want to test with a different board without the app racing you for the connection; "Forget device"
there clears the remembered pairing entirely. For zero-tap reconnect across page reloads, enable
`chrome://flags/#enable-web-bluetooth-new-permissions-backend` — without it, reconnect after a wake
still works within the same tab session, it just can't survive a reload.

#### Local Development
```bash
cd pwa
bun install
bun run dev
```

Visit `http://localhost:5173` (Web Bluetooth works on localhost without HTTPS)

#### Production Build
```bash
cd pwa
bun install
bun run build
```

Output will be in `pwa/dist/` directory. Deploy to any static hosting (GitHub Pages, Netlify, etc.).

### ESP32/nRF52 Firmware Build

#### Using PlatformIO (Recommended)

**For Heltec Wireless Stick Lite V3 (no display):**
```bash
cd firmware
~/.platformio/penv/bin/pio run -e heltec-wireless-stick-lite-v3
~/.platformio/penv/bin/pio run -e heltec-wireless-stick-lite-v3 --target upload --target monitor
```

**For Heltec Wireless Stick V3 (64×32 OLED):**
```bash
cd firmware
~/.platformio/penv/bin/pio run -e heltec-wireless-stick-v3
~/.platformio/penv/bin/pio run -e heltec-wireless-stick-v3 --target upload --target monitor
```

**For nRF52 (Seeed XIAO):**
```bash
cd firmware
~/.platformio/penv/bin/pio run -e xiao_nrf52840                    # Build
~/.platformio/penv/bin/pio run -e xiao_nrf52840 --target upload --target monitor
```

#### Updating the nRF52 over Bluetooth

No USB cable needed, but you have to be at the board:

1. Build the firmware. The update package is `firmware/.pio/build/xiao_nrf52840/firmware.zip`.
2. Hold the user button for 5 seconds, also if the board is asleep. It restarts into the bootloader's update mode and advertises under a different name (usually `AdaDFU`).
3. Send the package, after which the board starts the new firmware:
   - **From a computer** with Bluetooth and [uv](https://docs.astral.sh/uv/): `cd firmware && scripts/ble_update.py`. This takes about 1.5 minutes. It sends the last build; pass a path to send another package, or `--address` if several boards are in update mode.
   - **From a phone:** copy the zip over and send it with Nordic's nRF Connect or nRF Device Firmware Update app.

To leave update mode without updating, press the reset button. Update mode has no timeout and accepts unsigned firmware from anyone in Bluetooth range, so don't leave a board in it. The Heltec boards are updated over USB only. The script is confirmed on hardware from Linux; the phone apps are untested.

To follow the serial log of the nRF52 across deep sleep and resets (waits for the board and reconnects):
```bash
cd firmware && scripts/monitor.sh [logfile]
```

### BLE Device Info Characteristic

A read-only BLE characteristic under the custom LoRa service provides on-demand device status (battery, signal quality, radio config). Clients read this characteristic to populate the "Device Info" dialog.

- **UUID**: `0000567A-0000-1000-8000-00805F9B34FB`
- **Properties**: Read-only
- **Size**: 16 bytes (fixed)

**Data Format (16 bytes, little-endian):**
```
[Battery:1][RSSI:2 LE][SNR:2 LE][TxPower:1][Freq:4 LE][BW:4 LE][SF:1][CR:1]
```

| Offset | Size | Type | Field | Description |
|--------|------|------|-------|-------------|
| 0 | 1 | uint8 | Battery | Battery level 0-100% |
| 1 | 2 | int16 LE | RSSI | Last received signal strength (dBm) |
| 3 | 2 | int16 LE | SNR | Last received SNR × 100 (divide by 100 for dB) |
| 5 | 1 | int8 | TX Power | Transmit power (dBm) |
| 6 | 4 | uint32 LE | Frequency | LoRa frequency (Hz), e.g. 433920000 |
| 10 | 4 | uint32 LE | Bandwidth | LoRa bandwidth (Hz), e.g. 125000 |
| 14 | 1 | uint8 | SF | Spreading factor (7-12) |
| 15 | 1 | uint8 | CR | Coding rate denominator (5-8, meaning 4/5 to 4/8) |

On read, the firmware populates fresh battery voltage, last received RSSI/SNR, and compile-time LoRa parameters.

**Configuration:**
- LoRa settings configured in `firmware/include/common/FirmwareConfig.h`
- Default: ESP32 433.92 MHz / nRF52 869.525 MHz (EU868), SF11, BW125 kHz, CR4/7, 22 dBm TX, 64-symbol preamble, 40-160 MHz CPU
- Device name auto-generated from chip ID
- Deep sleep with wake-up reason detection for proper handling

### Android App Build

#### Using Android Studio
1. Open the `android/` folder in Android Studio
2. Wait for Gradle sync to complete
3. Connect Android device or start emulator
4. Click "Run" or press Shift+F10

#### Using Command Line
```bash
cd android
./gradlew assembleDebug           # Build APK
./gradlew installDebug             # Install to connected device
```

### Running Tests

**Android App:**
```bash
cd android
./gradlew test                     # Run unit tests (74 tests)
./gradlew connectedAndroidTest     # Run instrumentation tests
```

### Test Coverage
- **ESP32 (C++)**: Protocol serialization/deserialization, 6-bit packing
- **Android**: 74 comprehensive unit tests covering:
  - Protocol: TextMessage/AckMessage serialization, 6-bit packing/unpacking
  - Domain: Location data, chat messages, round-trip encoding
  - Repository: Message handling, character validation
  - Edge cases and error handling

## Hardware Setup

### Supported Hardware

**ESP32 Boards (ESP32-S3):**
- **Heltec Wireless Stick Lite V3** - SX1262, no display (`heltec-wireless-stick-lite-v3`)
- **Heltec Wireless Stick V3** - SX1262, 64×32 OLED display (`heltec-wireless-stick-v3`)

**nRF52 Boards:**
- **Seeed XIAO nRF52840** - Compact form factor, SX1262 support via Wio-SX1262 module, 869.525 MHz EU868 (`xiao_nrf52840`)

**LoRa Radio:**
- **SX1262** - Autonomous duty cycle, ultra-low power (~1.5-2mA avg)

### Pin Configurations

**Heltec Wireless Stick Lite V3 / Wireless Stick V3 (SX1262):**
| SX1262 Pin | ESP32-S3 Pin | Function |
|------------|--------------|----------|
| SCK | GPIO9 | SPI Clock |
| MISO | GPIO11 | SPI MISO |
| MOSI | GPIO10 | SPI MOSI |
| NSS/CS | GPIO8 | Chip Select |
| RESET | GPIO12 | Reset |
| DIO1 | GPIO14 | Interrupt |
| BUSY | GPIO13 | Busy signal |

**Heltec Wireless Stick V3 OLED (SSD1306, 64×32):**
| OLED Pin | ESP32-S3 Pin |
|----------|--------------|
| SDA | GPIO17 |
| SCL | GPIO18 |
| RST | GPIO21 |
| PWR | GPIO36 (VEXT, active LOW) |

### LoRa Module Configuration

**Current Configuration:**
- **Frequency**: 433.92 MHz (ESP32 boards) / 869.525 MHz (nRF52, EU868)
- **Bandwidth**: 125 kHz
- **Spreading Factor**: 11 (excellent range and reliability)
- **Coding Rate**: 4/7 (strong error correction)
- **TX Power**: 22 dBm (~160 mW)
- **Preamble**: 64 symbols (extended for direct wake-up of duty-cycled receivers)
- **Range**: ~10-25 km typical

**Regional power limits:** check the rules for your region and band, and lower `LORA_TX_POWER` in `platformio.ini` if needed. 22 dBm exceeds what many regions allow on 433 MHz without a license.

**Antenna:** Use an antenna tuned for your board's frequency (quarter-wave: ~17 cm for 433 MHz, ~8.6 cm for 869 MHz)

## Message Buffering

The firmware (ESP32/nRF52) buffers up to 10 messages when your phone is disconnected:

**When Phone is Connected:**
- Messages delivered instantly

**When Phone is Disconnected:**
- Messages buffered (up to 10)
- Device continues receiving via LoRa
- Sender gets ACK immediately

**When You Reconnect:**
- All buffered messages delivered instantly
- Oldest messages first (FIFO)

**If Buffer is Full:**
- Messages 11+ are dropped with warning log
- Device continues receiving (doesn't block)

## Usage

### Android App

1. **Launch app** on both Android devices
2. **Grant permissions**: Bluetooth, Location (GPS)
3. **Wait for BLE connection**: App automatically scans for device (e.g., "HellTecLite-LoRa-XXXX", "WirelessStick-LoRa-XXXX", "nRF52-LoRa-XXXX")
4. **Send message**:
   - Type message (max 50 characters, uppercase A-Z, 0-9, punctuation)
   - GPS is optional - app will send text even without GPS
   - Press "Send"
   - App sends unified message with text and GPS (if available)
5. **Receive message**: Messages appear automatically on receiving device
6. **View GPS location**: Coordinates displayed if GPS coordinates received

### Message Behavior
- **Text message**: Always sent when you press Send
- **GPS coordinates**: Automatically included if GPS is enabled and location available
- **Single message**: Text and GPS sent together in one unified message
- **No GPS?**: App shows "Sent text only (X bytes) - No GPS"
- **With GPS**: App shows "Sent text (X bytes) + GPS (Y bytes)"

### Character Support
- **Supported**: `A-Z 0-9 .,!?-:;'"@#$%&*()[]{}=+/<>_`
- **Auto-converted**: Lowercase → uppercase (e.g., "hello" becomes "HELLO")
- **Not supported**: Emoji, special Unicode, characters outside the 64-char set

## Performance

- **Max text**: 50 characters (38 bytes with 6-bit packing)
- **GPS data**: 8 bytes when included (fixed size)
- **Range**: 10-25 km typical (SF11 balanced configuration)
- **Airtime**: ~2.5-3.5 seconds per message (BW125 kHz, SF11, CR4/7, 64-symbol preamble)
- **Battery Life (SX1262)**: Multiple weeks on 2500 mAh with autonomous duty cycle (~1.5-2mA avg)
- **LoRa Config**: ESP32 433.92 MHz / nRF52 869.525 MHz (EU868), BW125 kHz, SF11, CR4/7, 22 dBm TX, 64-symbol preamble
- **Duty Cycle**: EU requires 1% (36s/hour) - calculate at [LoRa Calculator](https://www.loratools.nl/#/airtime)

**Platform Comparison:**

| Feature | ESP32 | nRF52 |
|---------|-------|-------|
| Architecture | Loop-based (Arduino) | Loop-based (Arduino) |
| BLE Stack | NimBLE | Bluefruit |
| Power Management | Deep sleep support | SoftDevice power modes |
| Radio Support | SX1262 | SX1262 |
| Flash/RAM | 8MB / 327KB | 1MB / 256KB |
| Execution Model | setup() + loop() | setup() + loop() |

See **[protocol.md](protocol.md)** for detailed protocol specifications.

## Deep Sleep & Power Management

The board sleeps after 60 s without BLE or LoRa activity while the SX1262 keeps listening on its own (duty-cycle RX). Two things wake it:

- **LoRa packet (DIO1 HIGH):** the firmware reads the waiting packet from the radio. A text message is acknowledged, stored, and advertised to the phone for another 60 s. Anything else (noise, CRC error, another node's ACK) puts the board back to sleep after 3 s.
- **Button (LOW):** starts normally and advertises for 60 s. On the nRF52, holding it for 5 s starts the Bluetooth update mode.

`Platform::isLoraWakeUp()` tells the two apart: the ESP32 has separate wake sources (EXT0/EXT1), and the nRF52 checks whether the radio still holds DIO1 HIGH.

While awake:

- The ESP32 scales its CPU between 40 and 160 MHz. Light sleep stays off because it disturbs channel detection and packet handling.
- The main loop blocks until an interrupt, a BLE event or the next due action.
- Once the phone has subscribed, the BLE link runs at a 200 ms interval and the board may skip 4 of 5 events while idle. A message from the phone can therefore take up to about 1 s to reach the board.
- Debug logs are compiled out. Add `-DLOG_DEBUG=1` to `build_flags` to get them back.

The timeouts are in `PowerConstants` and the BLE parameters in `BLEConstants` (`firmware/include/common/FirmwareConfig.h`).

## Message Flow & ACK Timing

Understanding the complete message flow and timing is crucial for reliable ACK delivery:

### Complete Message Flow (Android → LoRa → Android)

```mermaid
sequenceDiagram
    participant AS as Android Sender
    participant ES as ESP32 Sender
    participant ER as ESP32 Receiver
    participant AR as Android Receiver

    Note over AS,AR: Unified Text + GPS Message Flow (timing varies by SF/BW)

    AS->>ES: 1. Send Text + GPS (BLE)
    Note right of AS: ~10-50ms

    ES->>ER: 2. Forward to LoRa
    Note right of ES: Airtime varies (SF11+BW125kHz)

    ER->>AR: 3. Forward via BLE
    Note right of ER: ~10-50ms


  Note over ER: 4. CAD check → transmit ACK when channel free

  ER->>ES: 5. Send ACK (LoRa)
  Note left of ER: ACK airtime (SF11+BW125kHz)<br/>+ 50ms mode switch

  ES->>AS: 6. Receive ACK (BLE)
  Note left of ES: ~10-50ms + notify

    Note over AS: ✓ Show checkmark

    Note over AS,AR: Total Time: Varies by configuration
```

### Timing Phases Breakdown

```mermaid
gantt
    title Unified Message Flow Timeline (timing varies by SF/BW config)
    dateFormat x
    axisFormat %L ms

    section Android→ESP32
    BLE Transfer          :a1, 0, 50

    section LoRa TX
    Text+GPS Transmission :a2, 50, 1850

    section Receiver
    Process & Forward     :a3, 1850, 1950
  CAD Check + Backoff    :a4, 1950, 2350


    section LoRa RX
    ACK Transmission      :a5, 4450, 5136
    Mode Switch Settle    :a6, 5136, 5186

    section ESP32→Android
    BLE Notify            :a7, 5186, 5236

    section Result
    Show Checkmark        :crit, a8, 5236, 5286
```

### Critical Timing Parameters

**1. ACK Transmission via CAD (Channel Activity Detection)**
```cpp
// firmware/include/common/FirmwareConfig.h
CAD_MAX_RETRIES       = 5;    // Force-transmit after this many busy detections
CAD_BACKOFF_BASE_MS   = 500;  // Base backoff between retries
CAD_BACKOFF_JITTER_MS = 1000; // Random jitter per retry
```
- **Purpose**: Ensures channel is free before transmitting ACK
- **Collision Avoidance**: Multiple receivers each run `radio->scanChannel()` independently; natural CAD timing staggers simultaneous ACKs
- **Flow**: free → transmit immediately; busy → backoff + retry up to 5×, then force-transmit

**2. RX Mode Settle Time (50ms)**
`LoRaManager` waits `RX_SETTLE_TIME_MS` after a transmission (without blocking) before it starts receiving.
- **Purpose**: Radio hardware needs time to stabilize in receive mode
- **Why 50ms**: SX127x/SX126x mode transitions require 10-30ms, 50ms ensures stability

### Timing Breakdown by Phase

| Phase | Time | Description |
|-------|------|-------------|
| **BLE Transfer** | 10-50ms | Android ↔ ESP32 via Bluetooth LE |
| **LoRa Airtime** | ~2.5-3.5s | Text+GPS packet at SF11, BW125kHz, 64-preamble (typical message) |
| **Preamble** | Included | 64-symbol preamble for duty-cycled receivers |
| **Mode Switch (TX→RX)** | 10-50ms | Radio mode transition |
| **RX Settle** | 50ms | Additional settle time in code |
| **CAD Check** | ~0-1.5s per retry | Channel Activity Detection before ACK TX (backoff if busy) |
| **ACK Airtime** | ~1.4s | ACK packet (2 bytes) at SF11, BW125kHz, 64-preamble |

### Why These Timings Matter

**Problem Without CAD:**
1. Android sends unified text+GPS message via BLE
2. ESP32 transmits via LoRa
3. Multiple receivers all send ACK simultaneously
4. **ACK collision → sender receives nothing ❌**

**Solution With CAD:**
1. Android sends unified message, ESP32 transmits via LoRa
2. Each receiver runs `radio->scanChannel()` independently
3. Natural CAD timing staggers ACKs — busy detection causes backoff
4. First clear-channel receiver transmits ACK ✓
5. Android displays checkmark

### Adjusting CAD Behavior

CAD constants are in `firmware/include/common/FirmwareConfig.h`:

```cpp
constexpr int CAD_MAX_RETRIES       = 5;    // Max busy detections before force-TX
constexpr int CAD_BACKOFF_BASE_MS   = 500;  // Base backoff between retries
constexpr int CAD_BACKOFF_JITTER_MS = 1000; // Random jitter per retry
```

Increase `CAD_MAX_RETRIES` for denser deployments with more simultaneous receivers.

If you change LoRa parameters (SF, BW, CR, preamble), reflash all devices — CAD detection thresholds are handled by RadioLib automatically.

### Debugging Timing Issues

**Symptoms of timing problems:**
- ✗ Message never gets ACK
- ✓ ACKs received inconsistently
- ✗ Messages sent but receiver stays in TX mode

**Log messages to watch:**
```bash
# Sender
"LoRa transmission complete"
# Then should see within a few seconds:
"LoRa packet received: 2 bytes, ..."  # ACK received!

# Receiver
"LoRa packet received: X bytes, ..."
"LoRa transmission complete"          # ACK sent
```

**If ACKs are missing:**
1. Verify LoRa parameters match on all devices (SF, BW, CR must be identical)
2. Check serial logs for `CAD: channel busy` / `CAD: max retries reached`
3. Increase `CAD_MAX_RETRIES` in FirmwareConfig.h if channel is consistently busy
4. Verify `RX_SETTLE_TIME_MS` is sufficient for your hardware (default: 50ms)

## Troubleshooting

### ESP32 Issues

**BLE not advertising:**
- Check serial monitor for "BLE advertising..." message
- Verify Bluetooth is enabled in ESP32 logs
- Restart ESP32 (power cycle)

**LoRa not transmitting:**
- Check SPI wiring (SCK, MISO, MOSI, CS)
- Verify 3.3V power to LoRa module
- Check antenna connection (433/868 MHz antenna, matching board frequency)
- Monitor serial for "LoRa TX successful" messages

**Radio init failed:**
- Check RESET and DIO0 pin connections
- Verify SX1262 module matches the board's configured frequency (433.92 MHz for ESP32, 869.525 MHz for nRF52)
- Check power supply (some modules need more current)

### Android Issues

**App can't find ESP32:**
- Grant Bluetooth and Location permissions
- Enable Bluetooth on phone
- Ensure ESP32 is powered and advertising
- Check that device name matches board (e.g., "HellTecLite-LoRa-XXXX") in logs
- Try restarting both phone and ESP32

**No GPS fix:**
- Text messages can still be sent without GPS
- GPS coordinates only included when location is available
- Check app shows "Sent text only - No GPS" when GPS unavailable
- For GPS-required scenarios:
  - Go outdoors or near window
  - Wait 30-60 seconds for GPS acquisition
  - Check Location permission is granted
  - Enable "High accuracy" in phone location settings

**Messages not received:**
- Check both ESP32 devices are powered
- Verify LoRa range (start close, then test distance)
- Check serial monitor for "LoRa RX: received X bytes"
- Ensure devices are on same frequency (433 MHz)

### Debug Tips

**ESP32 Serial Monitor:**
```bash
espflash monitor
# Look for:
# - "BLE advertising..."
# - "LoRa radio ready for RX/TX"
# - "Message forwarded from BLE to LoRa"
# - "LoRa TX successful"
# - "LoRa RX: received X bytes"
```

**Android Logcat:**
```bash
adb logcat -s LoRaApp
# Or use Android Studio's Logcat viewer
```

## External Resources
- [ESP32-S3 Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/)
- [SX1262 Datasheet](https://www.semtech.com/products/wireless-rf/lora-core/sx1262)
- [LoRa Calculator](https://www.loratools.nl/#/airtime) - Time on Air calculator

## License

[Add your license here]

## Contributing

See [AGENTS.md](AGENTS.md) for architecture, build commands, and coding conventions. Open an issue or PR against `main`.


## Acknowledgments

Built with:
- [ESP-IDF](https://github.com/espressif/esp-idf) - ESP32 framework for ESP32 firmware
- [Arduino Core](https://github.com/espressif/arduino-esp32) - ESP32 Arduino framework
- [RadioLib](https://github.com/jgromes/RadioLib) - Universal radio library supporting SX1262
- [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) - Lightweight BLE stack for Arduino/ESP32

---

**Ready for long-range adventures!** 📡🌍
