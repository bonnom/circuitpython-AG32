// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <stdint.h>

void ag32_interrupts_init(void);
void ag32_irq_enable(uint32_t irq);
void ag32_irq_disable(uint32_t irq);

// Machine trap vector, installed by startup.S.
void ag32_trap_entry(void);

// Provided by supervisor/port.c.
void ag32_timer_handler(void);

// Provided by supervisor/serial.c.
#define AG32_CONSOLE_UART (0)
void ag32_console_uart_handler(void);
