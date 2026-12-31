// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#define MICROPY_HW_BOARD_NAME       "AG32VH303 Dev Board"
#define MICROPY_HW_MCU_NAME         "AG32VH303RCT6"

// Both measured on this board. The PLL rate is part of FPGA_IMAGE.
#define BOARD_PLL_HZ                (240000000)
#define BOARD_HSI_HZ                (12600000)
