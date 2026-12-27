#!/usr/bin/env bash
# Serial monitor for the XIAO nRF52840. The USB port disappears in deep sleep and can
# come back under another name, so this waits for the board and reconnects on its own.
# Usage: scripts/monitor.sh [logfile]     Ctrl+C quits
exec "${PLATFORMIO_PYTHON:-$HOME/.platformio/penv/bin/python}" -u /dev/fd/3 "$@" 3<<'PY'
import sys
import time

import serial
from serial.tools import list_ports

APP_ID = (0x2886, 0x8044)  # USB ID of the running firmware; the bootloader has another
log = open(sys.argv[1], "a", encoding="utf-8") if len(sys.argv) > 1 else None


def show(text):
    line = time.strftime("%H:%M:%S ") + text
    print(line, flush=True)
    if log:
        print(line, file=log, flush=True)


def find_port():
    return next((p.device for p in list_ports.comports() if (p.vid, p.pid) == APP_ID), None)


try:
    waiting = False
    while True:
        device = find_port()
        if device is None:
            if not waiting:
                show("-- waiting for the board (asleep? press the user button)")
                waiting = True
            time.sleep(0.1)
            continue
        try:
            with serial.Serial(device, 115200, timeout=0.5) as port:
                show(f"-- connected to {device}")
                waiting = False
                pending = b""
                while True:
                    pending += port.read(port.in_waiting or 1)
                    *lines, pending = pending.split(b"\n")
                    for line in lines:
                        show(line.decode(errors="replace").rstrip())
        except PermissionError:
            sys.exit(f"No permission for {device}: add your user to its group (ls -l {device})")
        except (OSError, serial.SerialException) as error:
            if getattr(error, "errno", None) == 13:
                sys.exit(f"No permission for {device}: add your user to its group (ls -l {device})")
            time.sleep(0.1)  # Unplugged, asleep or still enumerating
except KeyboardInterrupt:
    print()
PY
