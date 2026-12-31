// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/microcontroller/Pin.h"

#define DEFINE_PIN(p, n) const mcu_pin_obj_t pin_GPIO##p##_##n = { { &mcu_pin_type }, .port = p, .number = n };

AG32_FOR_EACH_PIN(DEFINE_PIN)
