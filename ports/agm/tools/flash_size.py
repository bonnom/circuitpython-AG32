#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""Ask an AG32's flash how big it is, through the UART boot ROM.

  flash_size.py /dev/ttyUSB0

Needs pyserial, and the chip in its boot ROM: reset with BOOT0 high and BOOT1 low.

Nothing in flash is changed. This loads a small program into RAM, which sends the
flash two read-only commands: read ID (0x9f) and read SFDP (0x5a), the standard table
that includes the size. It then resets the chip, back into the boot ROM.
"""

import argparse
import struct
import sys
import time

import serial

ACK, NACK, BUSY = 0x79, 0x1F, 0x76
GET_ID, READ, GO, WRITE = 0x02, 0x13, 0x21, 0x33
DEVICE_ID = bytes.fromhex("40200001")
RAM = 0x20010000
SFDP_SIZE = 256

# Stores the ID and the first 256 bytes of SFDP in RAM, followed by "done", then resets
# the chip like the boot ROM does. Assembled with
# riscv64-elf-gcc -march=rv32imac_zicsr -mabi=ilp32 -nostdlib from:
"""
    li   s0, 0x40001000
    li   s1, 0x20010100
    lw   t0, 0x10(s0)
    andi t0, t0, 0x80
    beqz t0, 1f
    li   t0, 0x45670123
    sw   t0, 0x04(s0)
    li   t0, 0xcdef89ab
    sw   t0, 0x04(s0)
1:  li   a0, 0x0000039f
    li   a1, 0
    jal  query
    li   s2, 0
2:  li   a0, 0x8001045a
    mv   a1, s2
    jal  query
    addi s2, s2, 4
    li   t0, 256
    bne  s2, t0, 2b
    li   t0, 0x80
    sw   t0, 0x10(s0)
    li   t0, 0x656e6f64
    sw   t0, 0(s1)
    fence
    li   t1, 0x03000000
    lw   t0, 0x04(t1)
    ori  t0, t0, 1
    sw   t0, 0x04(t1)
3:  j    3b
query:
    sw   a0, 0x2c(s0)
    sw   a1, 0x14(s0)
    li   t0, 0x4040
    sw   t0, 0x10(s0)
4:  lw   t0, 0x0c(s0)
    andi t0, t0, 1
    bnez t0, 4b
    lw   a0, 0x30(s0)
    sw   a0, 0(s1)
    addi s1, s1, 4
    ret
"""
PROGRAM = bytes.fromhex("""
37140040b7040120938404108322040193f20208638e0200b70267459382321223225400b792efcd
9382b29a232254001305f039814591200149370501801305a545ca851d28110993020010e31759fe
9302000823285400b7726e65938242f623a054000f00f00f370300038322430093e2120023225300
01a048d44cc8916293820204232854008322c40093f21200e39c02fe085888c091048280
""")
ANSWER = 0x100


class Error(Exception):
    pass


class BootRom:
    def __init__(self, port, baud):
        self.port = serial.Serial(port, baud, parity=serial.PARITY_EVEN, timeout=1)
        self.port.reset_input_buffer()

    def read(self, count):
        data = self.port.read(count)
        if len(data) != count:
            raise Error(f"expected {count} bytes, got {len(data)}: {data.hex()}")
        return data

    def expect_ack(self, what):
        while (reply := self.read(1)[0]) == BUSY:
            pass
        if reply != ACK:
            problem = "refused" if reply == NACK else f"answered {reply:#04x} to"
            raise Error(f"the boot ROM {problem} {what}")

    def connect(self):
        # After a reset, this byte is acknowledged. Later on the ROM takes bytes in pairs,
        # and refuses this one when it completes a pair. Either way it is then ready for
        # a command.
        for _ in range(2):
            self.port.write(b"\x7f")
            if self.port.read(1) in (bytes([ACK]), bytes([NACK])):
                return
        raise Error("no answer from the boot ROM")

    def command(self, code, what):
        self.port.write(bytes([code, code ^ 0xFF]))
        self.expect_ack(what)

    def send(self, data, what):
        checksum = 0
        for byte in data:
            checksum ^= byte
        self.port.write(data + bytes([checksum]))
        self.expect_ack(what)

    def device_id(self):
        self.command(GET_ID, "the ID command")
        device_id = self.read(self.read(1)[0] + 1)
        self.expect_ack("the ID command")
        return device_id

    def read_memory(self, address, count):
        self.command(READ, "the read command")
        self.send(struct.pack(">I", address), "the read address")
        self.send(struct.pack(">H", count - 1), "the read length")
        return self.read(count)

    def run(self, program):
        self.command(WRITE, "the write command")
        self.send(struct.pack(">I", RAM), "the RAM address")
        self.send(struct.pack(">H", len(program) - 1) + program, "the program")
        self.command(GO, "the go command")
        self.send(struct.pack(">I", RAM), "the start address")


def sfdp_size(sfdp):
    """The size in bytes, from the JEDEC basic flash parameter table."""
    if sfdp[:4] != b"SFDP":
        raise Error(f"the flash has no SFDP table: {sfdp[:16].hex()}")
    table = int.from_bytes(sfdp[0x0C:0x0F], "little")
    if table + 8 > len(sfdp):
        raise Error(f"the SFDP table is out of reach, at {table:#x}")
    density = struct.unpack_from("<I", sfdp, table + 4)[0]
    bits = 1 << (density & 0x7FFFFFFF) if density >> 31 else density + 1
    return bits // 8


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("port")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()

    rom = BootRom(args.port, args.baud)
    rom.connect()
    device_id = rom.device_id()
    print(f"chip ID:  {device_id.hex()}")
    if device_id != DEVICE_ID:
        raise Error("this is not an AG32")
    # Zeros where the answer goes, so an old one can't be mistaken for it.
    rom.run(PROGRAM.ljust(ANSWER + 4 + SFDP_SIZE + 4, b"\0"))
    time.sleep(0.5)
    rom.port.reset_input_buffer()
    rom.connect()
    answer = rom.read_memory(RAM + ANSWER, 4 + SFDP_SIZE + 4)
    if answer[-4:] != b"done":
        raise Error(f"the program did not finish: {answer.hex()}")
    jedec, sfdp = answer[:4], answer[4:-4]
    print(f"flash ID: {jedec[:3].hex()}")
    # The third byte is the size as a power of two on most flash chips.
    if 16 <= jedec[2] <= 24:
        print(f"  suggests {(1 << jedec[2]) // 1024} KB")
    print(f"SFDP:     {sfdp_size(sfdp) // 1024} KB")


if __name__ == "__main__":
    try:
        main()
    except (Error, serial.SerialException) as error:
        sys.exit(f"error: {error}")
