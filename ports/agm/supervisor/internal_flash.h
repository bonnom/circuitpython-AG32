// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include "py/mpconfig.h"

// Must match FLASH_FS in the linker script.
#if AG32_FLASH_256K
#define INTERNAL_FLASH_FILESYSTEM_START_ADDR    (0x80030000u)
#define INTERNAL_FLASH_FILESYSTEM_SIZE          (64 * 1024)
#else
#define INTERNAL_FLASH_FILESYSTEM_START_ADDR    (0x80090000u)
#define INTERNAL_FLASH_FILESYSTEM_SIZE          (348 * 1024)
#endif
#define INTERNAL_FLASH_FILESYSTEM_NUM_BLOCKS    (INTERNAL_FLASH_FILESYSTEM_SIZE / FILESYSTEM_BLOCK_SIZE)

// Reads the flash chip's 16-byte unique ID.
void internal_flash_unique_id(uint32_t id[4]);
