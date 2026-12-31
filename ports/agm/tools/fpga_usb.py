#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""Make the FPGA image for ag32vh303_devboard from a flash backup of that board.

  fpga_usb.py factory.bin boards/ag32vh303_devboard/fpga.bin

The factory image runs the chip at 200 MHz and has no USB clock. This changes it to
240 MHz, with 60 MHz for USB, and compresses it. The pins stay as they are. It assumes
the board's 8 MHz crystal.

The settings were found by comparing AGM's example images with and without USB, and
tested on one board. Needs AGaMEMnon on PYTHONPATH: https://github.com/bbenchoff/AGaMEMnon
"""

import struct
import sys

import fpga_image
from agamemnon.engine import lzw_codec, pll_emit

HEADER = fpga_image.HEADER
SIZE = HEADER + fpga_image.RAW_SIZE
FACTORY_OFFSET = 0x7000
PLL = HEADER + 124
# (byte, bit) after the header. On top of the PLL settings, these connect its second output to USB.
USB_CLOCK = (
    (64306, 7),
    (64421, 6),  # tile 1,5: BBMUXS6[7], SeamMUX6[1]
    (67330, 4),
    (68489, 2),  # tile 22,4: CFG_IOMUX3[9]
    (85, 0),
    (93, 4),
    (94, 2),  # set by AGM's tool too, but USB is clocked without them
)


def set_bit(data, position, value):
    mask = 0x80 >> (position % 8)
    data[position // 8] = data[position // 8] & ~mask | (mask if value else 0)


def divider(data, start, value):
    """Low count, odd flag, high count, bypass. Least significant bit first."""
    if value == 1:
        bits = [1] * 8 + [0] + [1] * 9
    else:
        high = (value >> 1) - 1
        low = value - high - 2
        bits = [low >> i & 1 for i in range(8)]
        bits += [low != high] + [high >> i & 1 for i in range(8)] + [0]
    for i, bit in enumerate(bits):
        set_bit(data, PLL * 8 + start + i, bit)


def crc(data):
    return struct.pack(">I", pll_emit.crc32_bzip2(bytes(data[:-4])))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    with open(sys.argv[1], "rb") as f:
        image = bytearray(f.read()[FACTORY_OFFSET : FACTORY_OFFSET + SIZE])
    if len(image) != SIZE or not fpga_image.is_image(image) or image[-4:] != crc(image):
        sys.exit(f"{sys.argv[1]} has no uncompressed FPGA image at {FACTORY_OFFSET:#x}")

    set_bit(image, PLL * 8 + 47, 1)  # second PLL output on
    divider(image, 149, 8)  # USB:     480 / 8   = 60 MHz
    divider(image, 167, 2)  # system:  480 / 2   = 240 MHz
    # Don't divide the crystal: from 4 MHz the clock jitters so much that UART output is garbled.
    divider(image, 185, 60)  # PLL:     8 * 60    = 480 MHz
    divider(image, 203, 1)  # crystal: 8 / 1     = 8 MHz
    for byte, bit in USB_CLOCK:
        image[HEADER + byte] |= 1 << bit
    # Pin settings of the factory image. Bit 5 holds the USB data lines low, whatever the USB
    # controller does. AGM's USB images have both off.
    image[HEADER + 33] &= ~(1 << 5 | 1 << 7)
    image[-4:] = crc(image)

    with open(sys.argv[2], "wb") as f:
        f.write(image[:HEADER] + bytes(lzw_codec.encode(bytes(image[HEADER:]))))


if __name__ == "__main__":
    main()
