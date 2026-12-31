// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

// Registers used by this port. Addresses come from the AG32 MCU Reference Manual
// and AGaMEMnon's docs/HAL_MCU_REFERENCE.md, which also records what has been
// confirmed on silicon.

#include <stdbool.h>
#include <stdint.h>

#define AG32_REG(addr) (*(volatile uint32_t *)(uintptr_t)(addr))

// Runs from SRAM, so it works while flash is busy or being reclocked.
#define AG32_RAMFUNC __attribute__((noinline, section(".ramfunc")))

// CLINT. MTIME counts SYSCLK / (MTIME_PSC + 1).
#define CLINT_MTIMECMP_LO       AG32_REG(0x02004000)
#define CLINT_MTIMECMP_HI       AG32_REG(0x02004004)
#define CLINT_MTIME_LO          AG32_REG(0x0200bff8)
#define CLINT_MTIME_HI          AG32_REG(0x0200bffc)

// PLIC
#define PLIC_PRIORITY(irq)      AG32_REG(0x0c000000 + 4 * (irq))
#define PLIC_ENABLE(irq)        AG32_REG(0x0c002000 + 4 * ((irq) / 32))
#define PLIC_THRESHOLD          AG32_REG(0x0c200000)
#define PLIC_CLAIM              AG32_REG(0x0c200004)
#define PLIC_IRQ_COUNT          (45)
#define AG32_IRQ_UART(n)        (24 + (n))
#define AG32_IRQ_USB0           (35)

// System control
#define SYS_RST_CNTL            AG32_REG(0x03000004)
#define SYS_RST_CNTL_WDOG       (1u << 30)
#define SYS_CLK_CNTL            AG32_REG(0x0300000c)
#define SYS_CLK_SOURCE_MASK     (3u)
#define SYS_CLK_SOURCE_HSI      (0u)
#define SYS_CLK_SOURCE_PLL      (2u)
#define SYS_CLK_HSE_ON          (1u << 2)
#define SYS_CLK_HSE_BYPASS      (1u << 3)
#define SYS_CLK_HSE_READY       (1u << 4)
#define SYS_CLK_PLL_ON          (1u << 5)
#define SYS_CLK_PLL_READY       (1u << 6)
#define SYS_CLK_FLASH_DIV_MASK  (0xff00u)
#define SYS_CLK_FLASH_DIV(div)  ((((div) - 1) << 8) | (((div) - 1) << 12))
#define SYS_MTIME_PSC           AG32_REG(0x03000030)
#define SYS_PBUS_DIVIDER        AG32_REG(0x03000038)
#define SYS_AHB_RESET           AG32_REG(0x03000050)
#define SYS_APB_ENABLE          AG32_REG(0x03000060)
#define SYS_AHB_ENABLE          AG32_REG(0x03000070)
#define SYS_DEVICE_ID           AG32_REG(0x03000100)

#define SYS_APB_FCB0            (1u << 0)
#define SYS_APB_WATCHDOG0       (1u << 1)
#define SYS_APB_GPIO(n)         (1u << (4 + (n)))
#define SYS_APB_UART(n)         (1u << (21 + (n)))
#define SYS_AHB_USB0            (1u << 1)

// FPGA configuration
#define FCB_CTRL                AG32_REG(0x40010000)
#define FCB_CTRL_AUTO           (1u << 6)
#define FCB_AUTO                AG32_REG(0x4001000c)
#define FCB_STAT                AG32_REG(0x40010010)
#define FCB_STAT_OK             (0x000f0002u)

// Flash controller
#define FLASH_KEYR              AG32_REG(0x40001004)
#define FLASH_SR                AG32_REG(0x4000100c)
#define FLASH_SR_BUSY           (1u << 0)
#define FLASH_CR                AG32_REG(0x40001010)
#define FLASH_AR                AG32_REG(0x40001014)
#define FLASH_READ_CTRL         AG32_REG(0x4000102c)
#define FLASH_READ_DATA         AG32_REG(0x40001030)

// Watchdog (SP805 style)
#define WDOG_LOAD               AG32_REG(0x40011000)
#define WDOG_CONTROL            AG32_REG(0x40011008)
#define WDOG_CONTROL_INT        (1u << 0)
#define WDOG_CONTROL_RESET      (1u << 1)
#define WDOG_LOCK               AG32_REG(0x40011c00)
#define WDOG_UNLOCK_KEY         (0x1acce551u)

// GPIO (PL061 style). Address bits [9:2] of DATA select the pins to access.
#define AG32_GPIO_PORTS         (10)
#define GPIO_BASE(port)         (0x40014000u + 0x1000u * (port))
#define GPIO_DATA(port, mask)   AG32_REG(GPIO_BASE(port) + ((uint32_t)(mask) << 2))
#define GPIO_DIR(port)          AG32_REG(GPIO_BASE(port) + 0x400)
#define GPIO_IE(port)           AG32_REG(GPIO_BASE(port) + 0x410)
#define GPIO_AFSEL(port)        AG32_REG(GPIO_BASE(port) + 0x420)

// UART (PL011 style)
#define UART_BASE(n)            (0x40025000u + 0x1000u * (n))
#define UART_DR(n)              AG32_REG(UART_BASE(n) + 0x00)
#define UART_ECR(n)             AG32_REG(UART_BASE(n) + 0x04)
#define UART_FR(n)              AG32_REG(UART_BASE(n) + 0x18)
#define UART_FR_RXFE            (1u << 4)
#define UART_FR_TXFF            (1u << 5)
#define UART_IBRD(n)            AG32_REG(UART_BASE(n) + 0x24)
#define UART_FBRD(n)            AG32_REG(UART_BASE(n) + 0x28)
#define UART_LCR_H(n)           AG32_REG(UART_BASE(n) + 0x2c)
#define UART_LCR_H_FEN          (1u << 4)
#define UART_LCR_H_WLEN_8       (3u << 5)
#define UART_CR(n)              AG32_REG(UART_BASE(n) + 0x30)
#define UART_CR_UARTEN          (1u << 0)
#define UART_CR_TXE             (1u << 8)
#define UART_CR_RXE             (1u << 9)
#define UART_IMSC(n)            AG32_REG(UART_BASE(n) + 0x38)
#define UART_INT_RX             (1u << 4)
#define UART_INT_RX_TIMEOUT     (1u << 6)
#define UART_ICR(n)             AG32_REG(UART_BASE(n) + 0x44)

#define AG32_USB0_BASE          (0x41001000u)

static inline __attribute__((always_inline)) uint64_t ag32_mtime(void) {
    uint32_t hi, lo;
    do {
        hi = CLINT_MTIME_HI;
        lo = CLINT_MTIME_LO;
    } while (hi != CLINT_MTIME_HI);
    return ((uint64_t)hi << 32) | lo;
}
