// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "peripherals/ag32_fpga.h"

#include "peripherals/ag32.h"

// An image is 8 bytes of header, then LZW: 9 bit codes at first, most significant bit
// first, and a dictionary that is cleared before it passes 1024 entries.
#define HEADER_SIZE     8
#define RAW_SIZE        99936
#define CODE_CLEAR      256
#define CODE_FIRST      258

typedef struct {
    uint32_t word;
    uint32_t sent;
} output_t;

static inline __attribute__((always_inline)) void send_byte(output_t *output, uint8_t byte) {
    output->word |= (uint32_t)byte << (8 * (output->sent % 4));
    if (++output->sent % 4 == 0) {
        FCB_AUTO = output->word;
        output->word = 0;
    }
}

// In SRAM for speed: flash is slow before the PLL is on.
AG32_RAMFUNC bool ag32_fpga_load(const uint8_t *image, size_t length, ag32_fpga_workspace_t *workspace) {
    uint16_t *prefix = workspace->prefix;
    uint8_t *last = workspace->last;
    uint8_t *string = workspace->string;
    output_t output = { 0, 0 };

    // The current source must never be turned off, so change it first.
    SYS_CLK_CNTL = SYS_CLK_CNTL & ~SYS_CLK_SOURCE_MASK;
    SYS_CLK_CNTL = SYS_CLK_CNTL & ~(SYS_CLK_HSE_ON | SYS_CLK_PLL_ON);

    SYS_APB_ENABLE |= SYS_APB_FCB0;
    FCB_CTRL = FCB_CTRL_AUTO;
    for (size_t i = 0; i < HEADER_SIZE; i++) {
        send_byte(&output, image[i]);
    }

    uint32_t bits = 0;
    uint32_t bit_count = 0;
    uint32_t width = 9;
    uint32_t next = CODE_FIRST;
    uint32_t previous = CODE_CLEAR;
    uint8_t first = 0;
    size_t position = HEADER_SIZE;
    while (output.sent < HEADER_SIZE + RAW_SIZE) {
        while (bit_count < width) {
            if (position == length) {
                return false;
            }
            bits = bits << 8 | image[position++];
            bit_count += 8;
        }
        bit_count -= width;
        uint32_t code = bits >> bit_count & ((1u << width) - 1);

        if (code == CODE_CLEAR) {
            width = 9;
            next = CODE_FIRST;
            previous = CODE_CLEAR;
            continue;
        }
        // Only the entry that is about to be added can be used before it exists.
        if (code > next || (code == next && previous == CODE_CLEAR) || code == CODE_CLEAR + 1) {
            return false;
        }
        size_t count = 0;
        uint32_t entry = code;
        if (code == next) {
            string[count++] = first;
            entry = previous;
        }
        while (entry >= CODE_FIRST) {
            string[count++] = last[entry];
            entry = prefix[entry];
        }
        first = entry;
        string[count++] = first;
        if (previous != CODE_CLEAR) {
            if (next == AG32_FPGA_DICTIONARY_SIZE) {
                return false;
            }
            prefix[next] = previous;
            last[next] = first;
            next++;
            if (next == 1u << width) {
                width++;
            }
        }
        previous = code;
        while (count > 0) {
            send_byte(&output, string[--count]);
        }
    }
    return FCB_STAT == FCB_STAT_OK;
}
