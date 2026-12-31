// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

#pragma once

// What TinyUSB's ci_hs_rw61x.h expects from NXP's device header, for the AG32.
// The controllers are the same ChipIdea HS core.

#include "peripherals/ag32.h"
#include "peripherals/ag32_interrupts.h"

#define USBOTG_BASE             AG32_USB0_BASE
#define USB_IRQn                AG32_IRQ_USB0
#define NVIC_EnableIRQ(irq)     ag32_irq_enable(irq)
#define NVIC_DisableIRQ(irq)    ag32_irq_disable(irq)
