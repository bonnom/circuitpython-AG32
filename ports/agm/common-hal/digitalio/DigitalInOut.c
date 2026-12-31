// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/digitalio/DigitalInOut.h"

#include "peripherals/ag32.h"
#include "shared-bindings/microcontroller/Pin.h"
#include "shared-bindings/microcontroller/__init__.h"

static void set_dir(const mcu_pin_obj_t *pin, bool output) {
    uint32_t mask = 1u << pin->number;
    common_hal_mcu_disable_interrupts();
    if (output) {
        GPIO_DIR(pin->port) |= mask;
    } else {
        GPIO_DIR(pin->port) &= ~mask;
    }
    common_hal_mcu_enable_interrupts();
}

digitalinout_result_t common_hal_digitalio_digitalinout_construct(
    digitalio_digitalinout_obj_t *self, const mcu_pin_obj_t *pin) {
    common_hal_mcu_pin_claim(pin);
    self->pin = pin;
    SYS_APB_ENABLE |= SYS_APB_GPIO(pin->port);
    GPIO_AFSEL(pin->port) &= ~(1u << pin->number);
    return common_hal_digitalio_digitalinout_switch_to_input(self, PULL_NONE);
}

bool common_hal_digitalio_digitalinout_deinited(digitalio_digitalinout_obj_t *self) {
    return self->pin == NULL;
}

void common_hal_digitalio_digitalinout_deinit(digitalio_digitalinout_obj_t *self) {
    if (common_hal_digitalio_digitalinout_deinited(self)) {
        return;
    }
    common_hal_reset_pin(self->pin);
    self->pin = NULL;
}

bool common_hal_digitalio_digitalinout_is_moveable(digitalio_digitalinout_obj_t *self) {
    return !common_hal_digitalio_digitalinout_deinited(self);
}

bool common_hal_digitalio_digitalinout_move(digitalio_digitalinout_obj_t *self,
    digitalio_digitalinout_obj_t *destination) {
    if (!common_hal_digitalio_digitalinout_is_moveable(self)) {
        return false;
    }
    *destination = *self;
    self->pin = NULL;
    return true;
}

digitalinout_result_t common_hal_digitalio_digitalinout_switch_to_input(
    digitalio_digitalinout_obj_t *self, digitalio_pull_t pull) {
    self->output = false;
    self->open_drain = false;
    set_dir(self->pin, false);
    return common_hal_digitalio_digitalinout_set_pull(self, pull);
}

digitalinout_result_t common_hal_digitalio_digitalinout_switch_to_output(
    digitalio_digitalinout_obj_t *self, bool value, digitalio_drive_mode_t drive_mode) {
    self->output = true;
    self->open_drain = drive_mode == DRIVE_MODE_OPEN_DRAIN;
    common_hal_digitalio_digitalinout_set_value(self, value);
    if (!self->open_drain) {
        set_dir(self->pin, true);
        // PL061 ignores data writes to inputs, so the first write may be lost.
        common_hal_digitalio_digitalinout_set_value(self, value);
    }
    return DIGITALINOUT_OK;
}

digitalio_direction_t common_hal_digitalio_digitalinout_get_direction(
    digitalio_digitalinout_obj_t *self) {
    return self->output ? DIRECTION_OUTPUT : DIRECTION_INPUT;
}

void common_hal_digitalio_digitalinout_set_value(
    digitalio_digitalinout_obj_t *self, bool value) {
    uint8_t port = self->pin->port;
    uint32_t mask = 1u << self->pin->number;
    if (self->open_drain) {
        // Drive low or let go.
        set_dir(self->pin, !value);
        GPIO_DATA(port, mask) = 0;
    } else {
        GPIO_DATA(port, mask) = value ? mask : 0;
    }
}

bool common_hal_digitalio_digitalinout_get_value(digitalio_digitalinout_obj_t *self) {
    return GPIO_DATA(self->pin->port, 1u << self->pin->number) != 0;
}

digitalinout_result_t common_hal_digitalio_digitalinout_set_drive_mode(
    digitalio_digitalinout_obj_t *self, digitalio_drive_mode_t drive_mode) {
    bool value = common_hal_digitalio_digitalinout_get_value(self);
    return common_hal_digitalio_digitalinout_switch_to_output(self, value, drive_mode);
}

digitalio_drive_mode_t common_hal_digitalio_digitalinout_get_drive_mode(
    digitalio_digitalinout_obj_t *self) {
    return self->open_drain ? DRIVE_MODE_OPEN_DRAIN : DRIVE_MODE_PUSH_PULL;
}

digitalinout_result_t common_hal_digitalio_digitalinout_set_pull(
    digitalio_digitalinout_obj_t *self, digitalio_pull_t pull) {
    // Pulls are a property of the pad and are fixed by the FPGA bitstream.
    return pull == PULL_NONE ? DIGITALINOUT_OK : DIGITALINOUT_INVALID_PULL;
}

digitalio_pull_t common_hal_digitalio_digitalinout_get_pull(
    digitalio_digitalinout_obj_t *self) {
    return PULL_NONE;
}
