// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/microcontroller/__init__.h"

#include "py/runtime.h"
#include "peripherals/ag32.h"
#include "peripherals/ag32_clocks.h"
#include "shared-bindings/microcontroller/Pin.h"
#include "shared-bindings/microcontroller/Processor.h"
#include "supervisor/port.h"
#include "supervisor/shared/safe_mode.h"

void common_hal_mcu_delay_us(uint32_t delay) {
    uint64_t start = ag32_mtime();
    uint64_t length = ((uint64_t)delay * ag32_mtime_hz() + 999999) / 1000000;
    while (ag32_mtime() - start < length) {
    }
}

static volatile uint32_t nesting_count = 0;
static uint32_t saved_mie;

void common_hal_mcu_disable_interrupts(void) {
    uint32_t mstatus;
    __asm volatile ("csrrci %0, mstatus, 8" : "=r" (mstatus));
    if (nesting_count == 0) {
        // Clear inside an interrupt handler, where it has to stay that way.
        saved_mie = mstatus & 8;
    }
    nesting_count++;
}

void common_hal_mcu_enable_interrupts(void) {
    if (nesting_count == 0) {
        // This is very very bad because it means there was mismatched disable/enables.
        reset_into_safe_mode(SAFE_MODE_INTERRUPT_ERROR);
    }
    nesting_count--;
    if (nesting_count == 0) {
        __asm volatile ("csrs mstatus, %0" : : "r" (saved_mie));
    }
}

void common_hal_mcu_on_next_reset(mcu_runmode_t runmode) {
    if (runmode == RUNMODE_SAFE_MODE) {
        safe_mode_on_next_reset(SAFE_MODE_PROGRAMMATIC);
    } else if (runmode != RUNMODE_NORMAL) {
        mp_arg_error_invalid(MP_QSTR_run_mode);
    }
}

void common_hal_mcu_reset(void) {
    reset_cpu();
}

const mcu_processor_obj_t common_hal_mcu_processor_obj = {
    .base = {
        .type = &mcu_processor_type,
    },
};

#define PIN_ENTRY(p, n) { MP_ROM_QSTR(MP_QSTR_GPIO##p##_##n), MP_ROM_PTR(&pin_GPIO##p##_##n) },

static const mp_rom_map_elem_t mcu_pin_globals_table[] = {
    AG32_FOR_EACH_PIN(PIN_ENTRY)
};
MP_DEFINE_CONST_DICT(mcu_pin_globals, mcu_pin_globals_table);
