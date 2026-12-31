#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""Back up and flash 256 KiB AG32 parts through the boot ROM, with a USB serial adapter.

  uart_flash.py PORT backup FILE            save all of flash
  uart_flash.py PORT write FIRMWARE FILE    save all of flash to FILE, then write the firmware
  uart_flash.py PORT restore FILE           write a whole backup back

Connect the adapter to UART0, with BOOT0 high and BOOT1 low, and reset the chip. When
it's done, pull BOOT0 low and reset again to start the firmware.

Only sectors that the firmware uses are erased, so CIRCUITPY survives an update.
Needs: pip install pyserial
"""

import argparse
import os
import struct
import sys

import serial
from flash_size import DEVICE_ID, WRITE, BootRom, Error

ERASE = 0x44
FLASH = 0x80000000
FLASH_SIZE = 256 * 1024
SECTOR = 4096
READ_SIZE = 1024


def progress(what, done, total):
    end = "\n" if done == total else ""
    print(f"\r{what}: {100 * done // total}%", end=end, flush=True)


def read_flash(rom, offset, count, what):
    data = bytearray()
    while len(data) < count:
        data += rom.read_memory(FLASH + offset + len(data), min(READ_SIZE, count - len(data)))
        progress(what, len(data), count)
    return bytes(data)


def erase_sector(rom, sector):
    rom.command(ERASE, "the erase command")
    rom.send(struct.pack(">HH", 0, sector), "the sector number")  # one sector


def write_sector(rom, sector, data):
    rom.command(WRITE, "the write command")
    rom.send(struct.pack(">I", FLASH + sector * SECTOR), "the flash address")
    rom.send(struct.pack(">H", len(data) - 1) + data, "the data")


def backup(rom, path):
    if os.path.exists(path):
        raise Error(f"{path} already exists")
    data = read_flash(rom, 0, FLASH_SIZE, "backing up")
    with open(path, "xb") as f:
        f.write(data)
    return data


def program(rom, new, old=None):
    """Write new to the start of flash. Sectors that are the same in old are skipped."""
    new += b"\xff" * (-len(new) % SECTOR)
    count = len(new) // SECTOR
    todo = [
        i
        for i in range(count)
        if old is None or new[i * SECTOR : (i + 1) * SECTOR] != old[i * SECTOR : (i + 1) * SECTOR]
    ]
    if todo:
        # The chip starts from sector 0. Blank it first and fill it last, so that it doesn't
        # start something incomplete if this is interrupted.
        order = [i for i in todo if i] + [0]
        erase_sector(rom, 0)
        for done, i in enumerate(order, 1):
            data = new[i * SECTOR : (i + 1) * SECTOR]
            if i:
                erase_sector(rom, i)
            if data.strip(b"\xff"):
                write_sector(rom, i, data)
            progress("writing", done, len(order))
    if read_flash(rom, 0, len(new), "checking") != new:
        raise Error("what was written doesn't match. Try again, or restore your backup")


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("port")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("backup").add_argument("file")
    command = commands.add_parser("write")
    command.add_argument("firmware")
    command.add_argument("file")
    commands.add_parser("restore").add_argument("file")
    args = parser.parse_args()

    new = None
    if args.command != "backup":
        with open(args.firmware if args.command == "write" else args.file, "rb") as f:
            new = f.read()
        if args.command == "restore":
            # A 1 MiB backup of a 256 KiB chip has everything four times.
            if len(new) == 4 * FLASH_SIZE and new == new[:FLASH_SIZE] * 4:
                new = new[:FLASH_SIZE]
            if len(new) != FLASH_SIZE:
                raise Error(f"{args.file} is not a full backup of a 256 KiB chip")
        elif not 0 < len(new) <= FLASH_SIZE or new[:4] == b"\xff" * 4:
            raise Error(f"{args.firmware} is not firmware for a 256 KiB chip")

    rom = BootRom(args.port, 115200)
    rom.connect()
    # Erasing or writing a sector takes the chip a moment.
    rom.port.timeout = 5
    if rom.device_id() != DEVICE_ID:
        raise Error("this is not an AG32")
    old = None
    if args.command != "restore":
        old = backup(rom, args.file)
    if new:
        program(rom, new, old)
        print("Done. Pull BOOT0 low and reset the chip to start it.")


if __name__ == "__main__":
    try:
        main()
    except (Error, OSError, serial.SerialException) as error:
        sys.exit(f"\nerror: {error}")
