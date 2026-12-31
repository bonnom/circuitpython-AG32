# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT

CHIP_FAMILY ?= ag32

INTERNAL_LIBM = 1
LONGINT_IMPL ?= MPZ
INTERNAL_FLASH_FILESYSTEM = 1

ifeq ($(AG32_FLASH), 256K)
CIRCUITPY_FULL_BUILD ?= 0
CIRCUITPY_LTO ?= 1
CIRCUITPY_LTO_PARTITION ?= one
CIRCUITPY_COMPUTED_GOTO_SAVE_SPACE ?= 1
CIRCUITPY_KEYPAD ?= 0
CIRCUITPY_PIXELBUF ?= 0
# Of no use without neopixel_write.
CIRCUITPY_RAINBOWIO ?= 0
endif

# The linker script has the sections this needs.
CIRCUITPY_OPTIMIZE_PROPERTY_FLASH_SIZE ?= 1
CIRCUITPY_PORT_SERIAL = 1

# EP0, CDC notification, CDC data and MSC.
USB_NUM_ENDPOINT_PAIRS = 4

# Implemented in common-hal so far: board, digitalio, microcontroller, os.
# These still need a common-hal implementation.
CIRCUITPY_ANALOGIO = 0
CIRCUITPY_AUDIOBUSIO = 0
CIRCUITPY_AUDIOIO = 0
CIRCUITPY_BUSIO = 0
CIRCUITPY_COUNTIO = 0
CIRCUITPY_FREQUENCYIO = 0
CIRCUITPY_I2CTARGET = 0
CIRCUITPY_NEOPIXEL_WRITE = 0
CIRCUITPY_NVM = 0
CIRCUITPY_PULSEIO = 0
CIRCUITPY_PWMIO = 0
CIRCUITPY_ROTARYIO = 0
CIRCUITPY_RTC = 0

# These need busio.
CIRCUITPY_BLEIO_HCI = 0
CIRCUITPY_BUSDEVICE = 0
CIRCUITPY_DISPLAYIO = 0
CIRCUITPY_SDCARDIO = 0
# This needs analogio.
CIRCUITPY_TOUCHIO = 0

# Not enough endpoint pairs are known to exist.
CIRCUITPY_USB_HID = 0
CIRCUITPY_USB_MIDI = 0

CIRCUITPY_BUILD_EXTENSIONS ?= hex
