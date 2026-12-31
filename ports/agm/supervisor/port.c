// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "supervisor/port.h"

#include "py/misc.h"
#include "py/mpconfig.h"
#include "common-hal/microcontroller/Pin.h"
#include "peripherals/ag32.h"
#include "peripherals/ag32_clocks.h"
#include "peripherals/ag32_fpga.h"
#include "peripherals/ag32_interrupts.h"
#include "shared-bindings/microcontroller/__init__.h"
#include "supervisor/background_callback.h"
#include "supervisor/shared/tick.h"

#define NEVER (UINT64_MAX)

extern uint32_t _saved_word;

// One comparator serves both the 1/1024 s tick and idle wakeups.
// These are MTIME values.
static volatile uint64_t next_tick = NEVER;
static volatile uint64_t next_wake = NEVER;

static void update_mtimecmp(void) {
    uint64_t deadline = MIN(next_tick, next_wake);
    // Park the high half so a half written value can't match.
    CLINT_MTIMECMP_HI = UINT32_MAX;
    CLINT_MTIMECMP_LO = (uint32_t)deadline;
    CLINT_MTIMECMP_HI = (uint32_t)(deadline >> 32);
}

void ag32_timer_handler(void) {
    uint64_t now = ag32_mtime();
    if (now >= next_wake) {
        next_wake = NEVER;
    }
    bool tick = now >= next_tick;
    if (tick) {
        // Skip ticks missed while interrupts were off, for example during a
        // flash erase. Time itself comes from MTIME, so none is lost.
        uint32_t period = ag32_mtime_hz() / 1024;
        next_tick += period;
        if (next_tick <= now) {
            next_tick = now + period;
        }
    }
    update_mtimecmp();
    if (tick) {
        supervisor_tick();
    }
}

safe_mode_t port_init(void) {
    #if AG32_FLASH_256K
    // The heap doesn't exist yet, so borrow its memory. If this fails, there is no PLL
    // and probably no console, but nothing better to do than carry on.
    ag32_fpga_load(ag32_fpga_image, ag32_fpga_image_end - ag32_fpga_image,
        (ag32_fpga_workspace_t *)port_heap_get_bottom());
    #endif
    ag32_clocks_init();
    ag32_interrupts_init();
    reset_all_pins();
    __asm volatile ("csrsi mstatus, 8");
    return SAFE_MODE_NONE;
}

void reset_port(void) {
    reset_all_pins();
}

void reset_cpu(void) {
    // The software reset bits in RST_CNTL aren't documented, but the watchdog
    // reset is known to work. It resets on the second timeout.
    __asm volatile ("csrci mstatus, 8");
    SYS_APB_ENABLE |= SYS_APB_WATCHDOG0;
    WDOG_LOCK = WDOG_UNLOCK_KEY;
    WDOG_CONTROL = 0;
    WDOG_LOAD = 1000;
    WDOG_CONTROL = WDOG_CONTROL_INT | WDOG_CONTROL_RESET;
    while (true) {
    }
}

void reset_to_bootloader(void) {
    // The ROM bootloader is selected by the BOOT0 pin, not by software.
    reset_cpu();
}

uint32_t *port_stack_get_top(void) {
    return &_estack;
}

uint32_t *port_stack_get_limit(void) {
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Warray-bounds"
    return port_stack_get_top() - (CIRCUITPY_DEFAULT_STACK_SIZE + CIRCUITPY_EXCEPTION_STACK_SIZE) / sizeof(uint32_t);
    #pragma GCC diagnostic pop
}

uint32_t *port_heap_get_bottom(void) {
    return &_ebss;
}

uint32_t *port_heap_get_top(void) {
    return port_stack_get_limit();
}

void port_set_saved_word(uint32_t value) {
    _saved_word = value;
}

uint32_t port_get_saved_word(void) {
    return _saved_word;
}

uint64_t port_get_raw_ticks(uint8_t *subticks) {
    uint32_t hz = ag32_mtime_hz();
    uint64_t now = ag32_mtime();
    // Split off whole seconds so the multiplication can't overflow.
    uint64_t seconds = now / hz;
    uint32_t remainder = now % hz;
    uint32_t ticks_32k = ((uint64_t)remainder * 32768) / hz;
    if (subticks != NULL) {
        *subticks = ticks_32k % 32;
    }
    return seconds * 1024 + ticks_32k / 32;
}

void port_enable_tick(void) {
    common_hal_mcu_disable_interrupts();
    next_tick = ag32_mtime() + ag32_mtime_hz() / 1024;
    update_mtimecmp();
    common_hal_mcu_enable_interrupts();
}

void port_disable_tick(void) {
    common_hal_mcu_disable_interrupts();
    next_tick = NEVER;
    update_mtimecmp();
    common_hal_mcu_enable_interrupts();
}

void port_interrupt_after_ticks(uint32_t ticks) {
    common_hal_mcu_disable_interrupts();
    next_wake = ag32_mtime() + ((uint64_t)ticks * ag32_mtime_hz()) / 1024;
    update_mtimecmp();
    common_hal_mcu_enable_interrupts();
}

void port_idle_until_interrupt(void) {
    // wfi returns for a pending interrupt even with MIE clear, so nothing that
    // arrives between the check and the wfi is missed.
    common_hal_mcu_disable_interrupts();
    if (!background_callback_pending() && next_wake != NEVER) {
        __asm volatile ("wfi");
    }
    common_hal_mcu_enable_interrupts();
}
