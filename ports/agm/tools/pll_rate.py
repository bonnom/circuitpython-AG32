#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""Print the PLL frequency in an AG32 FPGA bitstream, for BOARD_PLL_HZ.

Takes a bitstream, or a full flash backup, where it checks the usual places.
Needs AGaMEMnon on PYTHONPATH: https://github.com/bbenchoff/AGaMEMnon
"""

import sys

import fpga_image

with open(sys.argv[1], "rb") as f:
    data = f.read()
# A bitstream starts with the device ID. In a backup, the reset code is there.
offsets = (0,) if fpga_image.is_image(data) else fpga_image.OFFSETS
found = [offset for offset in offsets if fpga_image.is_image(data, offset)]
if not found:
    sys.exit("no FPGA image found")
for offset in found:
    try:
        raw, _ = fpga_image.read(data, offset)
    except ValueError as error:
        sys.exit(str(error))
    print(f"image at {offset:#x}: PLL {fpga_image.describe_pll(raw)}")
