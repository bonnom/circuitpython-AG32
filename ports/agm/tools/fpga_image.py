# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""AG32 FPGA configuration images. Needs AGaMEMnon on PYTHONPATH."""

import struct

from agamemnon.engine import lzw_codec, pll_emit

DEVICE_ID = 0x40200001
HEADER = 8
RAW_SIZE = 99936
# Where images are known to be placed in flash.
OFFSETS = (0x8100, 0xF4000, 0xE7000)


def is_image(data, offset=0):
    return len(data) >= offset + HEADER and struct.unpack_from(">I", data, offset)[0] == DEVICE_ID


def _decode(payload):
    """Decompress, or return None if there is something else after the image."""
    try:
        return lzw_codec.decode(payload)
    except (ValueError, TypeError):
        return None


def read_compressed(data, offset):
    """Returns (configuration, size in flash). The format has no length field, but
    the configuration's size is fixed."""
    if not is_image(data, offset):
        raise ValueError(f"no FPGA image at offset {offset:#x}")
    payload = data[offset + HEADER :]
    low, high = 0, min(len(payload), 2 * RAW_SIZE)
    while low < high:
        middle = (low + high) // 2
        raw = _decode(payload[:middle])
        if raw is None or len(raw) >= RAW_SIZE:
            high = middle
        else:
            low = middle + 1
    raw = _decode(payload[:low])
    if raw is None or len(raw) < RAW_SIZE:
        raise ValueError(f"the FPGA image at offset {offset:#x} is damaged")
    return raw[:RAW_SIZE], HEADER + low


def read(data, offset=0):
    """Like read_compressed(), for either kind of image."""
    try:
        return read_compressed(data, offset)
    except ValueError:
        raw = data[offset + HEADER : offset + HEADER + RAW_SIZE]
        if not is_image(data, offset) or len(raw) != RAW_SIZE:
            raise
        return raw, HEADER + RAW_SIZE


def pll_rates(raw):
    """The (SYSCLK, crystal) rates in MHz that match, or None if the PLL is unused."""
    if not any(
        raw[byte] >> bit & 1
        for name in ("CLKFB_HIGH", "CLKFB_LOW")
        for byte, bit in pll_emit.MAP[name]
    ):
        return None
    # A rate matches if writing its settings into the image changes nothing.
    matches = []
    for sysclk, hse in pll_emit.SUPPORTED_RATIOS:
        copy = bytearray(raw)
        pll_emit.apply_ratio(copy, sysclk, hse)
        if copy == raw:
            matches.append((sysclk, hse))
    return matches


def describe_pll(raw):
    rates = pll_rates(raw)
    if rates is None:
        return "not configured, so the firmware will run from HSI"
    if not rates:
        return "no known setting matches"
    return " or ".join(f"{sysclk} MHz from a {hse} MHz crystal" for sysclk, hse in rates)
