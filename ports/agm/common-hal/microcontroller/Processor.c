// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/microcontroller/Processor.h"

#include <math.h>
#include <string.h>

#include "peripherals/ag32.h"
#include "peripherals/ag32_clocks.h"
#include "supervisor/internal_flash.h"

float common_hal_mcu_processor_get_temperature(void) {
    return NAN;
}

float common_hal_mcu_processor_get_voltage(void) {
    return NAN;
}

uint32_t common_hal_mcu_processor_get_frequency(void) {
    return ag32_sysclk_hz();
}

void common_hal_mcu_processor_get_uid(uint8_t raw_id[]) {
    uint32_t id[COMMON_HAL_MCU_PROCESSOR_UID_LENGTH / sizeof(uint32_t)];
    internal_flash_unique_id(id);
    memcpy(raw_id, id, COMMON_HAL_MCU_PROCESSOR_UID_LENGTH);
}

mcu_reset_reason_t common_hal_mcu_processor_get_reset_reason(void) {
    // reset_cpu() uses the watchdog and nothing else does.
    if (SYS_RST_CNTL & SYS_RST_CNTL_WDOG) {
        return MCU_RESET_REASON_SOFTWARE;
    }
    return MCU_RESET_REASON_UNKNOWN;
}
