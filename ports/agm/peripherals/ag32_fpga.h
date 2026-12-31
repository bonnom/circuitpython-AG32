// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AG32_FPGA_DICTIONARY_SIZE 1024

typedef struct {
    uint16_t prefix[AG32_FPGA_DICTIONARY_SIZE];
    uint8_t last[AG32_FPGA_DICTIONARY_SIZE];
    uint8_t string[AG32_FPGA_DICTIONARY_SIZE];
} ag32_fpga_workspace_t;

// The compressed image that is built into the firmware.
extern const uint8_t ag32_fpga_image[];
extern const uint8_t ag32_fpga_image_end[];

// Unpacks a compressed FPGA image and loads it into the FPGA. Leaves SYSCLK running from
// HSI, with the PLL off, because the PLL is part of what gets configured. The workspace
// is only used during the call.
bool ag32_fpga_load(const uint8_t *image, size_t length, ag32_fpga_workspace_t *workspace);
