// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "peripherals/ag32_clocks.h"

#include "py/mpconfig.h"
#include "py/misc.h"
#include "peripherals/ag32.h"

// The PLL output frequency is part of the FPGA bitstream. There is no register
// to read it back from, so the board has to state it.
#ifndef BOARD_PLL_HZ
#error "BOARD_PLL_HZ must match the PLL frequency in the board's FPGA bitstream"
#endif

// HSI is an untrimmed RC oscillator. AGaMEMnon measured 14.1-14.5 MHz on one
// board, so UART baud rates are only approximate when running from it.
#ifndef BOARD_HSI_HZ
#define BOARD_HSI_HZ (14300000)
#endif

// The flash takes up to 100 MHz. With a divider above 4, programming it became 80 times
// slower (measured at 240 MHz): the controller then writes every word as a page of its own.
#define FLASH_SCLK_MAX_HZ (62000000)
#define PLL_FLASH_DIV MIN(16, ((BOARD_PLL_HZ) + FLASH_SCLK_MAX_HZ - 1) / FLASH_SCLK_MAX_HZ)

#define READY_SPINS (200000)
#define PLL_ATTEMPTS (5)

static uint32_t sysclk_hz = BOARD_HSI_HZ;

static inline __attribute__((always_inline)) bool wait_ready(uint32_t flag) {
    for (uint32_t i = 0; i < READY_SPINS; i++) {
        if (SYS_CLK_CNTL & flag) {
            return true;
        }
    }
    return false;
}

// Changes flash timing, so it must not run from flash.
static AG32_RAMFUNC bool switch_to_pll(void) {
    // Leave a working PLL alone. On the one AG32VF407 it was tried on, the PLL
    // was running out of reset but didn't lock again after being turned off.
    uint32_t running = SYS_CLK_SOURCE_PLL | SYS_CLK_PLL_ON | SYS_CLK_PLL_READY;
    if ((SYS_CLK_CNTL & (SYS_CLK_SOURCE_MASK | SYS_CLK_PLL_ON | SYS_CLK_PLL_READY)) == running) {
        return true;
    }

    // Return to HSI first: the current source must never be turned off.
    SYS_CLK_CNTL = SYS_CLK_CNTL & ~SYS_CLK_SOURCE_MASK;

    // Both flash divider fields must be safe for the new clock before switching.
    uint32_t clk = SYS_CLK_CNTL & ~(SYS_CLK_FLASH_DIV_MASK | SYS_CLK_HSE_BYPASS);
    clk |= SYS_CLK_FLASH_DIV(PLL_FLASH_DIV) | SYS_CLK_HSE_ON;
    SYS_CLK_CNTL = clk;
    if (!wait_ready(SYS_CLK_HSE_READY)) {
        return false;
    }

    // Re-pulse the enable if it doesn't lock.
    for (uint32_t i = 0; i < PLL_ATTEMPTS; i++) {
        SYS_CLK_CNTL = clk & ~SYS_CLK_PLL_ON;
        SYS_CLK_CNTL = clk | SYS_CLK_PLL_ON;
        if (wait_ready(SYS_CLK_PLL_READY)) {
            SYS_CLK_CNTL = clk | SYS_CLK_PLL_ON | SYS_CLK_SOURCE_PLL;
            return true;
        }
    }
    return false;
}

void ag32_clocks_init(void) {
    sysclk_hz = switch_to_pll() ? BOARD_PLL_HZ : BOARD_HSI_HZ;
}

bool ag32_clocks_on_pll(void) {
    return (SYS_CLK_CNTL & SYS_CLK_SOURCE_MASK) == SYS_CLK_SOURCE_PLL;
}

uint32_t ag32_sysclk_hz(void) {
    return sysclk_hz;
}

uint32_t ag32_pbus_hz(void) {
    return sysclk_hz / ((SYS_PBUS_DIVIDER & 0xf) + 1);
}

uint32_t ag32_mtime_hz(void) {
    return sysclk_hz / ((SYS_MTIME_PSC & 0xffff) + 1);
}
