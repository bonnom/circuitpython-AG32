// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "py/mphal.h"
#include "shared-bindings/microcontroller/__init__.h"

void mp_hal_delay_us(mp_uint_t delay) {
    common_hal_mcu_delay_us(delay);
}
