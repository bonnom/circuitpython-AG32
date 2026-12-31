// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include "py/obj.h"

// The unique ID of the flash chip inside the package.
#define COMMON_HAL_MCU_PROCESSOR_UID_LENGTH 16

typedef struct {
    mp_obj_base_t base;
} mcu_processor_obj_t;
