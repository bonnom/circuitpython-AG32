// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#define CIRCUITPY_INTERNAL_NVM_SIZE         (0)

// The RV32 assembly NLR saves only integer registers. With the ilp32f ABI,
// fs0-fs11 are callee saved too, so exceptions would corrupt live floats.
// newlib's setjmp saves both.
#define MICROPY_NLR_SETJMP                  (1)

#define CIRCUITPY_DEFAULT_STACK_SIZE        (0x3000)

// No register is known for this; see common-hal/digitalio/DigitalInOut.c.
#define CIRCUITPY_DIGITALIO_HAVE_INVALID_PULL (1)

#include "py/circuitpy_mpconfig.h"
