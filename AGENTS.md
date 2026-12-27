# android-lora-ble-bridge

Long-range text messaging: phone (Android app or PWA) ↔ BLE ↔ board ↔ LoRa ↔ board ↔ BLE ↔ phone. Three independent parts: `firmware/` (C++17, PlatformIO, RadioLib, ESP32-S3 and nRF52840 + SX1262), `android/` (Kotlin, Compose), `pwa/` (TypeScript, Lit, Vite, Web Bluetooth). The wire format is in `protocol.md`, and hardware and usage are in `README.md`.

## Commands
```bash
cd firmware && ~/.platformio/penv/bin/pio run -e <env> [--target upload --target monitor]
#   envs: heltec-wireless-stick-lite-v3, heltec-wireless-stick-v3 (OLED), xiao_nrf52840
cd android && ./gradlew test          # protocol + packing unit tests
cd android && ./gradlew assembleDebug installDebug && adb logcat -s LoRaApp
cd pwa && bun install && bun run dev  # bun run build, bun run test (vitest)
```

## Must stay in sync
- **The protocol exists three times**: `firmware/include/common/Protocol.h` + `firmware/src/common/Protocol.cpp`, `android/.../data/protocol/LoRaProtocol.kt`, `pwa/src/protocol/`. A message-type, field or 6-bit charset change goes into all three, with tests.
- **LoRa parameters** (`firmware/include/common/FirmwareConfig.h` + `platformio.ini`) must match on every device. A change means reflashing all boards. The ESP32 boards use 433.92 MHz and the nRF52 uses 869.525 MHz, so they can't talk to each other.
- When you add a board, env or command, update the README too.

## Firmware rules
- TX goes only through `LoRaManager::queueTransmit()`. Collision avoidance is CAD with backoff (`CAD_*` in `FirmwareConfig.h`). Never `delay()` before an ACK or call `startTransmit()` directly.
- Don't block in the main loop: everything is a non-blocking state machine.
- After deep sleep, check the wake source: a LoRa wake must go back to receive the packet, and a button wake must not. On the nRF52 both look the same in the reset reason, so `isLoraWakeUp()` also checks that DIO1 is HIGH.
- `PlatformTraits.h` per platform are compile-time traits: no virtual functions.

## Ask first
Changing LoRa parameters, the protocol wire format, BLE UUIDs (they break paired apps), power management, or adding dependencies.

## CHANGELOG format
Dated `### YYYY-MM-DD` sections, newest on top, with `**Added**` / `**Changed**` / `**Fixed**` (leave out empty ones). No version numbers. If today already has a section, add to it.
