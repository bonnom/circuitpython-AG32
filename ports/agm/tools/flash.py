#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""Back up and flash 1 MiB AG32 parts over a debug probe.

  flash.py backup factory.bin          save all of flash
  flash.py write BUILD_DIR BACKUP      save all of flash, then write the firmware
  flash.py restore factory.bin         write a whole backup back

`agamemnon backup` and `agamemnon flash` only cover the first 256 KiB. This uses
their flash routines on the whole chip, and refuses to write if the FPGA image is
somewhere the firmware or CIRCUITPY would erase it.

Needs AGaMEMnon on PYTHONPATH, and its OpenOCD (`agamemnon install-openocd`).
"""

import argparse
import os
import sys
import tempfile

import fpga_image
from agamemnon import program

FLASH = 0x80000000
FLASH_SIZE = 1024 * 1024
# What the firmware uses, including CIRCUITPY. See linking/ag32vf407xg.ld.
USED = ((0x80000000, 0x80007000), (0x80010000, 0x800E7000))
PARTS = (("firmware-low.bin", 0x80000000), ("firmware-main.bin", 0x80010000))
# Option bytes that tell the boot ROM what to load, each followed by its complement.
POINTERS = {
    0x81000030: "uncompressed FPGA image",
    0x81000038: "compressed FPGA image",
    0x81000040: "decompressor",
}
# The space it has on the factory board that was examined.
DECOMPRESSOR_SIZE = 0x1100


def fail(message):
    sys.exit(f"error: {message}")


def read_pointers():
    result = program._oocd(["reset halt", "mdw 0x81000030 6", "reset", "shutdown"])
    words = program._mem(result.stdout + result.stderr)
    pointers = []
    for address, name in POINTERS.items():
        value, complement = words.get(address), words.get(address + 4)
        if result.returncode or value is None or complement is None:
            fail("could not read the option bytes")
        if value == complement == 0xFFFFFFFF:
            continue
        if value ^ complement != 0xFFFFFFFF:
            fail(f"the {name} pointer is damaged: {value:#010x}, {complement:#010x}")
        if not FLASH <= value < FLASH + FLASH_SIZE:
            fail(f"the {name} pointer is not in flash: {value:#010x}")
        pointers.append((name, value))
    return pointers


def check_layout(pointers, flash):
    """Stop if writing the firmware or using CIRCUITPY would erase FPGA configuration."""
    if not pointers:
        print("The option bytes don't name an FPGA image: LEDs, console and USB may not work.")
    for name, start in pointers:
        if name == "decompressor":
            size = DECOMPRESSOR_SIZE
        else:
            reader = fpga_image.read if name.startswith("un") else fpga_image.read_compressed
            try:
                raw, size = reader(flash, start - FLASH)
            except ValueError as error:
                fail(f"{error}, nothing written")
            print(f"PLL: {fpga_image.describe_pll(raw)}. BOARD_PLL_HZ must match.")
        print(f"{name}: {start:#010x}-{start + size:#010x}")
        for used_start, used_end in USED:
            if start < used_end and start + size > used_start:
                fail(f"the {name} is where CircuitPython goes, nothing written")


def read(path, address, size):
    """Read flash into a file, and check that all of it arrived."""
    dump = f"dump_image {program._tcl_path(path)} {address:#x} {size}"
    result = program._oocd(["reset halt", dump, "reset", "shutdown"], timeout=1800)
    return result.returncode == 0 and os.path.exists(path) and os.path.getsize(path) == size


def backup(path):
    if os.path.exists(path):
        fail(f"{path} already exists")
    if not read(path, FLASH, FLASH_SIZE):
        fail("backup failed, nothing written")
    print(f"backup: {path}")


def write(path, address):
    size = os.path.getsize(path)
    program._validate_flash_span(address, size, path)
    print(f"writing {size} bytes at {address:#010x}")
    commands = ["reset halt", *program._fc_config()]
    for sector in program._sectors_for(address, size):
        commands += program._fc_erase(sector)
    commands += [*program._fc_program(address, path), "reset halt", "shutdown"]
    if program._oocd(commands, timeout=1800).returncode:
        fail("programming failed, restore your backup")
    with tempfile.TemporaryDirectory() as directory:
        check = os.path.join(directory, "check.bin")
        if not read(check, address, size):
            fail("could not read back what was written, restore your backup")
        with open(path, "rb") as wanted, open(check, "rb") as got:
            if wanted.read() != got.read():
                fail("what was written doesn't match, restore your backup")
    print("verified")


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("backup").add_argument("file")
    command = commands.add_parser("write")
    command.add_argument("build_dir")
    command.add_argument("backup")
    commands.add_parser("restore").add_argument("file")
    args = parser.parse_args()

    # AGaMEMnon's limit is for the 256 KiB parts it supports.
    program.FLASH_SIZE = FLASH_SIZE
    program._require_ag32()
    if args.command == "backup":
        backup(args.file)
    elif args.command == "restore":
        if os.path.getsize(args.file) != FLASH_SIZE:
            fail(f"{args.file} is not a full 1 MiB backup")
        write(args.file, FLASH)
    else:
        parts = [(os.path.join(args.build_dir, name), address) for name, address in PARTS]
        for path, address in parts:
            if not os.path.isfile(path):
                fail(f"{path} is missing")
        pointers = read_pointers()
        backup(args.backup)
        with open(args.backup, "rb") as file:
            check_layout(pointers, file.read())
        # The reset vector goes last, so an interrupted write can't half boot.
        for path, address in reversed(parts):
            write(path, address)


if __name__ == "__main__":
    main()
