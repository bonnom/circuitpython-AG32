// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdbool.h>
#include <stdint.h>

// Runs SYSCLK from the PLL, starting it if needed. Falls back to HSI if HSE or the PLL doesn't start.
void ag32_clocks_init(void);

bool ag32_clocks_on_pll(void);
uint32_t ag32_sysclk_hz(void);
uint32_t ag32_pbus_hz(void);
uint32_t ag32_mtime_hz(void);
