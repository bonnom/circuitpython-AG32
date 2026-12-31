// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/os/__init__.h"

bool common_hal_os_urandom(uint8_t *buffer, mp_uint_t length) {
    // There is no documented random number generator.
    return false;
}
