// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#define MICROPY_HW_BOARD_NAME       "AG32VF407 Dev Board"
#define MICROPY_HW_MCU_NAME         "AG32VF407"

#define MICROPY_HW_LED_STATUS       (&pin_GPIO4_1)

// Must match the FPGA bitstream in flash. See ports/agm/README.md. This is the
// default for AGM's 407 boards.
#define BOARD_PLL_HZ                (240000000)
