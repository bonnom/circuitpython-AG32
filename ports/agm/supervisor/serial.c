// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#include "supervisor/shared/serial.h"

#include "py/mpconfig.h"
#include "py/ringbuf.h"
#include "py/runtime.h"
#include "peripherals/ag32.h"
#include "peripherals/ag32_clocks.h"
#include "peripherals/ag32_interrupts.h"
#include "shared-bindings/microcontroller/__init__.h"
#include "shared/runtime/interrupt_char.h"

// UART0 at 115200 8N1. The FPGA bitstream has to route GPIO7.6 (TX) and
// GPIO6.1 (RX) to pads for this to be visible.
#define CONSOLE_BAUD (115200)

static uint8_t rx_storage[128];
static ringbuf_t rx_buffer;

// Characters are taken as they arrive so that ctrl-C can stop running code.
void ag32_console_uart_handler(void) {
    UART_ICR(AG32_CONSOLE_UART) = UART_INT_RX | UART_INT_RX_TIMEOUT;
    while (!(UART_FR(AG32_CONSOLE_UART) & UART_FR_RXFE)) {
        uint8_t c = UART_DR(AG32_CONSOLE_UART) & 0xff;
        if (c == mp_interrupt_char) {
            mp_sched_keyboard_interrupt();
        } else {
            // Dropped if the buffer is full.
            ringbuf_put(&rx_buffer, c);
        }
    }
}

void port_serial_early_init(void) {
}

void port_serial_init(void) {
    ringbuf_init(&rx_buffer, rx_storage, sizeof(rx_storage));

    SYS_APB_ENABLE |= SYS_APB_UART(AG32_CONSOLE_UART) | SYS_APB_GPIO(6) | SYS_APB_GPIO(7);
    GPIO_AFSEL(6) |= 1u << 1;
    GPIO_AFSEL(7) |= 1u << 6;

    UART_CR(AG32_CONSOLE_UART) = 0;
    UART_IMSC(AG32_CONSOLE_UART) = 0;
    UART_ECR(AG32_CONSOLE_UART) = 0;
    // The divisor is in 1/64ths of clock / (16 * baud).
    uint32_t divisor = (ag32_pbus_hz() * 4 + CONSOLE_BAUD / 2) / CONSOLE_BAUD;
    UART_IBRD(AG32_CONSOLE_UART) = divisor >> 6;
    UART_FBRD(AG32_CONSOLE_UART) = divisor & 0x3f;
    // Writing LCR_H latches the divisor.
    UART_LCR_H(AG32_CONSOLE_UART) = UART_LCR_H_WLEN_8 | UART_LCR_H_FEN;
    UART_CR(AG32_CONSOLE_UART) = UART_CR_UARTEN | UART_CR_TXE | UART_CR_RXE;
    UART_IMSC(AG32_CONSOLE_UART) = UART_INT_RX | UART_INT_RX_TIMEOUT;
    ag32_irq_enable(AG32_IRQ_UART(AG32_CONSOLE_UART));
}

bool port_serial_connected(void) {
    return true;
}

uint32_t port_serial_bytes_available(void) {
    common_hal_mcu_disable_interrupts();
    uint32_t available = ringbuf_num_filled(&rx_buffer);
    common_hal_mcu_enable_interrupts();
    return available;
}

char port_serial_read(void) {
    common_hal_mcu_disable_interrupts();
    int c = ringbuf_get(&rx_buffer);
    common_hal_mcu_enable_interrupts();
    return c;
}

void port_serial_write_substring(const char *text, uint32_t length) {
    while (length-- > 0) {
        while (UART_FR(AG32_CONSOLE_UART) & UART_FR_TXFF) {
        }
        UART_DR(AG32_CONSOLE_UART) = (uint8_t)*text++;
    }
}
