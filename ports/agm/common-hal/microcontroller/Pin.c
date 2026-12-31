// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/microcontroller/Pin.h"

#include "peripherals/ag32.h"

static uint8_t claimed_pins[AG32_GPIO_PORTS];

// Only pins we claimed are touched: the rest may be carrying peripheral signals
// or FPGA inputs.
static void reset_pins(uint8_t port, uint8_t mask) {
    if (mask == 0) {
        return;
    }
    SYS_APB_ENABLE |= SYS_APB_GPIO(port);
    GPIO_IE(port) &= ~mask;
    GPIO_DIR(port) &= ~mask;
    claimed_pins[port] &= ~mask;
}

void reset_all_pins(void) {
    for (uint8_t port = 0; port < AG32_GPIO_PORTS; port++) {
        reset_pins(port, claimed_pins[port]);
    }
}

void common_hal_reset_pin(const mcu_pin_obj_t *pin) {
    if (pin != NULL) {
        reset_pins(pin->port, 1u << pin->number);
    }
}

void common_hal_mcu_pin_claim(const mcu_pin_obj_t *pin) {
    if (pin != NULL) {
        claimed_pins[pin->port] |= 1u << pin->number;
    }
}

bool common_hal_mcu_pin_is_free(const mcu_pin_obj_t *pin) {
    return (claimed_pins[pin->port] & (1u << pin->number)) == 0;
}

uint8_t common_hal_mcu_pin_number(const mcu_pin_obj_t *pin) {
    return pin->port * 8 + pin->number;
}

void common_hal_mcu_pin_reset_number(uint8_t pin_no) {
    if (pin_no < AG32_GPIO_PORTS * 8) {
        reset_pins(pin_no / 8, 1u << (pin_no % 8));
    }
}
