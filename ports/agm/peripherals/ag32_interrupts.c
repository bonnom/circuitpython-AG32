// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "peripherals/ag32_interrupts.h"

#include "py/mpconfig.h"
#include "peripherals/ag32.h"
#include "supervisor/shared/safe_mode.h"

#if CIRCUITPY_USB_DEVICE
#include "supervisor/usb.h"
#endif

#define MIE_MTIE (1u << 7)
#define MIE_MEIE (1u << 11)

#define MCAUSE_MACHINE_TIMER    (0x80000007u)
#define MCAUSE_MACHINE_EXTERNAL (0x8000000bu)

void ag32_interrupts_init(void) {
    for (uint32_t irq = 1; irq < PLIC_IRQ_COUNT; irq++) {
        PLIC_PRIORITY(irq) = 0;
    }
    PLIC_ENABLE(0) = 0;
    PLIC_ENABLE(32) = 0;
    PLIC_THRESHOLD = 0;
    CLINT_MTIMECMP_HI = UINT32_MAX;
    __asm volatile ("csrs mie, %0" : : "r" (MIE_MTIE | MIE_MEIE));
}

void ag32_irq_enable(uint32_t irq) {
    PLIC_PRIORITY(irq) = 1;
    PLIC_ENABLE(irq) |= 1u << (irq % 32);
}

void ag32_irq_disable(uint32_t irq) {
    PLIC_ENABLE(irq) &= ~(1u << (irq % 32));
    __asm volatile ("fence");
}

static void external_handler(void) {
    uint32_t irq;
    while ((irq = PLIC_CLAIM) != 0) {
        switch (irq) {
            case AG32_IRQ_UART(AG32_CONSOLE_UART):
                ag32_console_uart_handler();
                break;
            #if CIRCUITPY_USB_DEVICE
            case AG32_IRQ_USB0:
                usb_irq_handler(0);
                break;
            #endif
            default:
                // Nobody will clear the cause, so don't let it fire forever.
                PLIC_CLAIM = irq;
                ag32_irq_disable(irq);
                continue;
        }
        PLIC_CLAIM = irq;
    }
}

// The attribute saves every caller-saved register, including the FPU's.
__attribute__((interrupt("machine"), aligned(4))) void ag32_trap_entry(void) {
    uint32_t cause;
    __asm volatile ("csrr %0, mcause" : "=r" (cause));

    if (cause == MCAUSE_MACHINE_TIMER) {
        ag32_timer_handler();
    } else if (cause == MCAUSE_MACHINE_EXTERNAL) {
        external_handler();
    } else {
        reset_into_safe_mode(SAFE_MODE_HARD_FAULT);
    }
}
