## Changelog

### 2026-12-28

**Added**
- The nRF52 board can be updated over Bluetooth, without a USB cable: hold its button for 5 seconds and send the new firmware from your computer with the included script, or with Nordic's phone app. Update mode is off until you hold the button, so it doesn't cost any battery life.

**Changed**
- The nRF52 board announces itself about seven times a second for the first 30 seconds after waking up or losing its connection, so phones should find it faster. This uses slightly more power while it waits for a phone.

**Fixed**
- PWA: auto-reconnect gave up after 5 seconds, which was too short for a slow connection, so it could keep starting over without ever connecting. It now waits 20 seconds.

### 2026-12-27

**Added**
- A serial monitor script for the nRF52 board that waits while the board sleeps and reconnects by itself when it wakes up.

**Fixed**
- Connecting to the nRF52 board could hang for 30 seconds and then drop, even though the app briefly showed it as connected. It now connects within a few seconds.

### 2026-12-22

**Changed**
- Longer battery life on the boards: the ESP32 clocks its processor down further when idle, idle Bluetooth links wake the board about once a second instead of five times, and the board goes back to sleep after 3 seconds when it was woken by something other than a text message.
- A message sent from the phone can take up to a second longer to reach the board, a side effect of the idle Bluetooth savings.
- On the nRF52 board the blue LED no longer blinks while waiting for a phone or stays lit while connected.
- Updated all dependencies, including the radio library (RadioLib 8), and removed a lot of duplicate and unused code in the firmware, the Android app and the PWA.
- ESP32 boards store waiting messages in a new format. Messages still waiting on a board when it is updated are lost, so connect a phone first.

**Fixed**
- Waking the nRF52 board with its button could deliver and acknowledge the previous message a second time.
- A message that arrived while the phone was connecting could be lost; it is now stored and delivered once the phone is ready.
- Android: messages were marked as failed after 5 seconds although the confirmation can take longer. It now waits 10 seconds, like the PWA.
- Android: device info was never shown on Android 10 to 12.
- Android: the app could no longer connect after it was closed and reopened, until it was force-stopped.
- Android: sending stayed blocked after a message could not be handed to the board.
- PWA: after 256 messages, a confirmation could be shown on an old message instead of the new one.

### 2026-09-12

**Changed**
- Switched the radio config to favor range and reliability over speed: messages now take longer to send but are more resistant to interference and travel further at the edge of range.
- The nRF52 board now transmits on a different radio frequency (869.525 MHz instead of 433.92 MHz), matching the European frequency band its new LoRa module is built for.
- Increased transmit power slightly across all boards for a small range boost.
- Brought the documentation back in line with how the radio is actually configured, and removed mentions of a radio module the project never actually supported.

### 2026-08-01

**Added**
- A settings menu in the PWA lets you turn auto-reconnect on or off and forget a previously paired device, so switching to a different board for testing no longer means losing the existing pairing.

**Fixed**
- Reconnecting to a device could get stuck with no way to cancel; a "Stop waiting" option is now always available during reconnect.
- A stuck reconnect attempt no longer hangs indefinitely — it now gives up and reports an error after a reasonable wait, and retries sooner when you switch back to the app or turn Bluetooth back on.
- Auto-reconnect no longer mistakenly latches onto a different device than the one you actually paired.

### 2026-06-01

**Added**
- Support for a new ESP32 board variant with a built-in display, showing connection status, signal strength, and battery level.

**Changed**
- Renamed a firmware build target to match the actual hardware it targets, to avoid confusion when flashing.
- Hardened the default ESP32 build settings so new boards work out of the box without manual configuration steps.

### 2026-03-01

**Changed**
- The radio now switches into receive mode without pausing the rest of the firmware, so the device stays responsive during that brief window.
- Reconnecting over Bluetooth no longer causes a noticeable pause while the app catches up.

**Fixed**
- Malformed incoming messages are now rejected safely instead of risking a crash.
- A rare corruption in the on-device message buffer could previously cause a crash; it now recovers gracefully instead.

### 2026-02-15

**Changed**
- Acknowledgment messages now wait for a genuinely free radio channel before sending, instead of a fixed random delay — this avoids collisions more reliably when multiple devices reply at once.
- Removed an older, simpler collision-avoidance delay that's no longer needed with the new channel-sensing approach.
- Fixed a bug in low-power mode where log messages could be cut off before the device went to sleep.

### 2026-02-01

**Changed**
- Updated Android app dependencies (Kotlin, Compose, and related libraries) to their latest versions.

### 2026-01-15

**Changed**
- Simplified the message protocol down to just text messages and acknowledgments, removing a separate wake-up message type that was no longer needed.
- Extended the radio preamble so an incoming text message can directly wake a sleeping receiver, without needing a dedicated wake-up message first.
- Simplified how acknowledgment timing works, replacing a more complex calculation with a short fixed delay.

### 2025-11-29

**Changed**
- Reconfigured the radio settings to prioritize range, roughly tripling the usable distance between devices in dense urban environments.

### 2025-11-24

**Changed**
- Renamed the sleep function for clarity.
- The firmware now distinguishes between being woken up by an incoming radio message versus a button press, and handles each correctly.
- Fixed the status LED using the wrong color.
- Reduced CPU speed while awake to save 30-40% more battery.

**Fixed**
- Fixed a bug where sending a message didn't correctly report whether it succeeded.

### 2025-11-21

**Added**
- Support for a second, smaller hardware platform (Seeed XIAO nRF52840), running the same firmware as the ESP32 boards.
- The firmware can now buffer up to 10 messages when the phone is disconnected, instead of dropping them.

**Changed**
- Rebuilt the firmware around a single shared codebase for both supported platforms, instead of maintaining separate versions.

### 2025-10-15

**Added**
- Rewrote the Android app from Java to Kotlin with a modern UI framework, along with a much larger automated test suite.
- The app can now send text messages together with GPS location in a single message, and tapping a message with a location opens it in Google Maps.
- Introduced a more compact way of encoding text that uses noticeably less radio airtime than plain text.

**Changed**
- Simplified the message format so text and location travel together as one message instead of two separate ones.
