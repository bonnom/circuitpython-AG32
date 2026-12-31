// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

    .section .rodata.fpga_image, "a", @progbits
    .global ag32_fpga_image
    .global ag32_fpga_image_end
ag32_fpga_image:
    .incbin FPGA_IMAGE
ag32_fpga_image_end:
