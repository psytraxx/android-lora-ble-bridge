#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["bleak>=1.0"]
# ///
"""Update the XIAO nRF52840 over Bluetooth (Nordic legacy DFU).

Build the firmware, hold the board's button for 5 seconds, then run this script.
"""

import argparse
import asyncio
import json
import struct
import sys
import time
import zipfile
from pathlib import Path

from bleak import BleakClient, BleakScanner
from bleak.exc import BleakError

DEFAULT_PACKAGE = Path(__file__).resolve().parent.parent / ".pio/build/xiao_nrf52840/firmware.zip"

DFU_SERVICE = "00001530-1212-efde-1523-785feabcd123"
DFU_CONTROL = "00001531-1212-efde-1523-785feabcd123"
DFU_PACKET = "00001532-1212-efde-1523-785feabcd123"

START, INIT, RECEIVE, VALIDATE, ACTIVATE, RESET, REQUEST_RECEIPTS = 1, 2, 3, 4, 5, 6, 8
RESPONSE, RECEIPT = 16, 17
MODE_APPLICATION = 4
SUCCESS, INVALID_STATE = 1, 2
RESULTS = {2: "invalid state", 3: "not supported", 4: "image too large",
           5: "checksum error", 6: "operation failed"}

PACKET_SIZE = 20      # Fits the default MTU; must be a multiple of 4
PACKETS_PER_RECEIPT = 8  # Wait for the board this often, so its buffers can't overflow
TIMEOUT_S = 30        # Erasing the flash is the slowest step


class UpdateError(Exception):
    pass


class RejectedError(UpdateError):
    def __init__(self, step, result):
        super().__init__(f"The board rejected the update ({step}): {RESULTS.get(result, result)}")
        self.result = result


def load_package(path):
    """Return (init packet, firmware) of an application-only update package"""
    try:
        with zipfile.ZipFile(path) as package:
            manifest = json.loads(package.read("manifest.json"))["manifest"]
            if set(manifest) - {"dfu_version"} != {"application"}:
                raise UpdateError("Only packages that contain just an application are supported")
            app = manifest["application"]
            init, firmware = package.read(app["dat_file"]), package.read(app["bin_file"])
    except FileNotFoundError:
        raise UpdateError(f"{path} not found, build the firmware first") from None
    except (zipfile.BadZipFile, KeyError, ValueError) as error:
        raise UpdateError(f"{path} is not a valid update package: {error}") from None
    if not firmware or len(firmware) % 4 or not 0 < len(init) <= PACKET_SIZE:
        raise UpdateError(f"{path}: unexpected firmware or init packet size")
    return init, firmware


class Updater:
    def __init__(self, client, events):
        self.client = client
        self.events = events  # Notifications; None = disconnected

    async def control(self, *data):
        await self.client.write_gatt_char(DFU_CONTROL, bytes(data), response=True)

    async def packet(self, data):
        await self.client.write_gatt_char(DFU_PACKET, data, response=False)

    async def next_event(self):
        try:
            event = await asyncio.wait_for(self.events.get(), TIMEOUT_S)
        except asyncio.TimeoutError:
            raise UpdateError("The board stopped responding") from None
        if event is None:
            raise UpdateError("The board disconnected")
        if len(event) >= 3 and event[0] == RESPONSE and event[2] != SUCCESS:
            raise RejectedError(f"step {event[1]}", event[2])
        return event

    async def expect_response(self, step):
        event = await self.next_event()
        if event[:2] != bytes((RESPONSE, step)):
            raise UpdateError(f"Unexpected answer from the board: {event.hex()}")

    async def run(self, init, firmware):
        await self.client.start_notify(DFU_CONTROL, lambda _, data: self.events.put_nowait(bytes(data)))

        print("Preparing the board")
        await self.control(START, MODE_APPLICATION)
        await self.packet(struct.pack("<III", 0, 0, len(firmware)))  # SoftDevice, bootloader, app
        try:
            await self.expect_response(START)
        except RejectedError as error:
            if error.result == INVALID_STATE:
                await self.command_with_disconnect(RESET)
                raise UpdateError("The board was stuck in an earlier update and is restarting. "
                                  "Hold its button again if needed, then retry") from None
            raise

        await self.control(INIT, 0)
        await self.packet(init)
        await self.control(INIT, 1)
        await self.expect_response(INIT)

        await self.control(REQUEST_RECEIPTS, *struct.pack("<H", PACKETS_PER_RECEIPT))
        await self.control(RECEIVE)
        await self.send_firmware(firmware)
        await self.expect_response(RECEIVE)

        await self.control(VALIDATE)
        await self.expect_response(VALIDATE)
        await self.command_with_disconnect(ACTIVATE)

    async def send_firmware(self, firmware):
        started = time.monotonic()
        total = len(firmware)
        for number, offset in enumerate(range(0, total, PACKET_SIZE), start=1):
            await self.packet(firmware[offset:offset + PACKET_SIZE])
            sent = min(offset + PACKET_SIZE, total)
            # The last packet is answered with the final response instead of a receipt
            if number % PACKETS_PER_RECEIPT == 0 and sent < total:
                event = await self.next_event()
                if len(event) != 5 or event[0] != RECEIPT:
                    raise UpdateError(f"Unexpected answer from the board: {event.hex()}")
                received = struct.unpack("<I", event[1:])[0]
                if received != sent:
                    raise UpdateError(f"Data was lost: sent {sent} bytes, the board got {received}")
                rate = sent / (time.monotonic() - started) / 1024
                print(f"\rSending {sent * 100 // total:3d}% ({rate:.1f} KiB/s)", end="", flush=True)
        print(f"\rSent {total} bytes in {time.monotonic() - started:.0f} s   ")

    async def command_with_disconnect(self, command):
        """The board may restart before it confirms these commands"""
        try:
            await self.control(command)
        except (BleakError, EOFError, OSError):
            if self.client.is_connected:
                raise


async def find_board(address, timeout):
    print("Looking for a board in update mode (hold its button for 5 seconds)")
    found = {}
    done = asyncio.Event()

    def on_advertisement(device, advertisement):
        if DFU_SERVICE not in (uuid.lower() for uuid in advertisement.service_uuids):
            return
        if address and device.address.lower() != address.lower():
            return
        found[device.address] = device
        done.set()

    async with BleakScanner(on_advertisement):
        try:
            await asyncio.wait_for(done.wait(), timeout)
        except asyncio.TimeoutError:
            raise UpdateError("No board in update mode found") from None
        if not address:
            await asyncio.sleep(2)  # Is there a second one?
    if len(found) > 1:
        raise UpdateError(f"Several boards are in update mode, pick one with --address: {', '.join(found)}")
    return next(iter(found.values()))


async def update(args):
    init, firmware = load_package(args.package)
    print(f"Firmware: {args.package} ({len(firmware)} bytes)")
    device = await find_board(args.address, args.timeout)
    print(f"Connecting to {device.name} ({device.address})")
    events = asyncio.Queue()
    async with BleakClient(device, disconnected_callback=lambda _: events.put_nowait(None)) as client:
        await Updater(client, events).run(init, firmware)
    print("The board accepted the firmware and is restarting")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("package", nargs="?", type=Path, default=DEFAULT_PACKAGE,
                        help="update package (default: the last xiao_nrf52840 build)")
    parser.add_argument("--address", help="Bluetooth address, if several boards are in update mode")
    parser.add_argument("--timeout", type=float, default=60, help="seconds to look for the board (default: 60)")
    try:
        asyncio.run(update(parser.parse_args()))
    except (UpdateError, BleakError, OSError, EOFError) as error:
        sys.exit(f"\nUpdate failed: {error}")
    except KeyboardInterrupt:
        sys.exit("\nCancelled")


if __name__ == "__main__":
    main()
