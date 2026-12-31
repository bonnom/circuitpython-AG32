// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "shared-bindings/board/__init__.h"

// No LED or button is named, because it isn't known which GPIOs this board's FPGA
// image connects them to. Every GPIO is in microcontroller.pin.
static const mp_rom_map_elem_t board_module_globals_table[] = {
    CIRCUITPYTHON_BOARD_DICT_STANDARD_ITEMS
};
MP_DEFINE_CONST_DICT(board_module_globals, board_module_globals_table);
