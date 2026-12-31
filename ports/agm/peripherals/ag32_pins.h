// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdint.h>

#include "py/obj.h"

// A GPIO signal, not a package pin. The FPGA bitstream decides which pad, if
// any, each GPIO reaches.
typedef struct {
    mp_obj_base_t base;
    uint8_t port;
    uint8_t number;
} mcu_pin_obj_t;

// X(port, number) for every GPIO.
#define AG32_FOR_EACH_PIN_IN_PORT(X, port) \
    X(port, 0) X(port, 1) X(port, 2) X(port, 3) X(port, 4) X(port, 5) X(port, 6) X(port, 7)
#define AG32_FOR_EACH_PIN(X) \
    AG32_FOR_EACH_PIN_IN_PORT(X, 0) AG32_FOR_EACH_PIN_IN_PORT(X, 1) \
    AG32_FOR_EACH_PIN_IN_PORT(X, 2) AG32_FOR_EACH_PIN_IN_PORT(X, 3) \
    AG32_FOR_EACH_PIN_IN_PORT(X, 4) AG32_FOR_EACH_PIN_IN_PORT(X, 5) \
    AG32_FOR_EACH_PIN_IN_PORT(X, 6) AG32_FOR_EACH_PIN_IN_PORT(X, 7) \
    AG32_FOR_EACH_PIN_IN_PORT(X, 8) AG32_FOR_EACH_PIN_IN_PORT(X, 9)

#define AG32_DECLARE_PIN(p, n) extern const mcu_pin_obj_t pin_GPIO##p##_##n;
AG32_FOR_EACH_PIN(AG32_DECLARE_PIN)
