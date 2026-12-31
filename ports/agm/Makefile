# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT

include ../../py/circuitpy_mkenv.mk

# Arch/Manjaro ship riscv64-elf-, most other distributions riscv64-unknown-elf-.
ifeq ($(origin CROSS_COMPILE), undefined)
CROSS_COMPILE := $(firstword $(foreach p,riscv64-unknown-elf- riscv32-unknown-elf- riscv64-elf- riscv-none-elf-,$(if $(shell command -v $(p)gcc 2>/dev/null),$(p))) riscv64-unknown-elf-)
endif

INC += \
	-I. \
	-I../.. \
	-I$(BUILD) \
	-I$(BUILD)/genhdr \
	-I./boards \
	-I./boards/$(BOARD) \
	-I./peripherals \
	-I../../lib/mp-readline \
	-I../../lib/tinyusb/src \
	-I../../supervisor/shared/usb

ifeq ($(DEBUG), 1)
  OPTIMIZATION_FLAGS ?= -Og
  CFLAGS += -ggdb3
else
  CFLAGS += -DNDEBUG -ggdb3
  ifeq ($(AG32_FLASH), 256K)
    OPTIMIZATION_FLAGS ?= -Os -msave-restore -fno-jump-tables
    # BASE_CFLAGS allows very large inlined functions, so this has to follow it.
    INLINE_FLAGS ?= -finline-limit=20 --param max-inline-insns-single=20
  else
    OPTIMIZATION_FLAGS ?= -O2
  endif
endif

ARCH_FLAGS = -march=rv32imafc_zicsr_zifencei -mabi=ilp32f

# .s files bypass the compiler driver, and the assembler may default to rv64.
AFLAGS += $(ARCH_FLAGS)

CFLAGS += $(OPTIMIZATION_FLAGS) $(ARCH_FLAGS)
CFLAGS += $(INC) -Werror -Wall -std=gnu11 -fshort-enums --specs=nano.specs $(BASE_CFLAGS) $(CFLAGS_MOD) $(INLINE_FLAGS) $(COPT) \
	-Werror=missing-prototypes -Werror=old-style-definition

# The USB controller is a ChipIdea HS core. TinyUSB has a driver for it but no
# AG32 entry, so borrow the RW61x one, which needs nothing chip specific beyond
# peripherals/tinyusb/fsl_device_registers.h. The speed has to be explicit, because
# TinyUSB otherwise assumes that core has a high speed PHY.
ifneq ($(CIRCUITPY_USB_DEVICE),0)
INC += -I./peripherals/tinyusb
CFLAGS += \
	-DCFG_TUSB_MCU=OPT_MCU_RW61X \
	-DCFG_TUD_MAX_SPEED=OPT_MODE_FULL_SPEED \
	-DCFG_TUD_CDC_RX_BUFSIZE=256 \
	-DCFG_TUD_CDC_TX_BUFSIZE=256 \
	-DCFG_TUD_MSC_BUFSIZE=512 \
	-DCFG_TUD_MEM_SECTION=
SRC_C += lib/tinyusb/src/portable/chipidea/ci_hs/dcd_ci_hs.c
endif

ifeq ($(AG32_FLASH), 256K)
LD_FILE = linking/ag32vh303xc.ld
CFLAGS += -DAG32_FLASH_256K=1
# There is no room for the boot ROM to load the FPGA from an uncompressed image, so the
# firmware has a compressed one. See README.md for how to make it.
FPGA_IMAGE ?= boards/$(BOARD)/fpga.bin
SRC_C += peripherals/ag32_fpga.c
SRC_S_FPGA = peripherals/ag32_fpga_image.S
else
LD_FILE = linking/ag32vf407xg.ld
CFLAGS += -DAG32_FLASH_256K=0
endif
LDFLAGS = $(CFLAGS) -nostartfiles -Wl,-T,$(LD_FILE) -Wl,-Map=$@.map -Wl,-cref -Wl,-gc-sections \
	-Wl,--build-id=none -Wl,--no-warn-rwx-segments
LIBS := -lgcc -lc
ifndef INTERNAL_LIBM
LIBS += -lm
endif

SRC_C += \
	background.c \
	mphalport.c \
	peripherals/ag32_clocks.c \
	peripherals/ag32_interrupts.c \
	peripherals/ag32_pins.c \
	boards/$(BOARD)/board.c \
	boards/$(BOARD)/pins.c \
	shared/runtime/gchelper_native.c

SRC_S = shared/runtime/gchelper_rv32i.s
SRC_S_UPPER = supervisor/startup.S $(SRC_S_FPGA)

$(BUILD)/lib/tlsf/tlsf.o: CFLAGS += -Wno-cast-align
# Runs before .data and .bss are set up, or while flash is unreadable.
$(BUILD)/supervisor/internal_flash.o: CFLAGS += -fno-lto
$(BUILD)/peripherals/ag32_clocks.o: CFLAGS += -fno-lto
$(BUILD)/peripherals/ag32_interrupts.o: CFLAGS += -fno-lto
$(BUILD)/peripherals/ag32_fpga.o: CFLAGS += -fno-lto

$(BUILD)/peripherals/ag32_fpga_image.o: CFLAGS += -DFPGA_IMAGE='"$(FPGA_IMAGE)"'
$(BUILD)/peripherals/ag32_fpga_image.o: $(FPGA_IMAGE)
$(FPGA_IMAGE):
	$(error $@ is missing: make it from a backup of your board, see README.md)

OBJ += $(PY_O) $(SUPERVISOR_O) $(addprefix $(BUILD)/, $(SRC_C:.c=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_COMMON_HAL_SHARED_MODULE_EXPANDED:.c=.o))
ifeq ($(INTERNAL_LIBM),1)
OBJ += $(addprefix $(BUILD)/, $(SRC_LIBM:.c=.o))
endif
OBJ += $(addprefix $(BUILD)/, $(SRC_CIRCUITPY_COMMON:.c=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_S:.s=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_S_UPPER:.S=.o))
OBJ += $(addprefix $(BUILD)/, $(SRC_MOD:.c=.o))

SRC_QSTR += $(SRC_C) $(SRC_SUPERVISOR) $(SRC_MOD) $(SRC_COMMON_HAL_SHARED_MODULE_EXPANDED) $(SRC_CIRCUITPY_COMMON)
SRC_QSTR_PREPROCESSOR +=

ifeq ($(AG32_FLASH), 256K)
all: $(BUILD)/firmware.elf $(BUILD)/firmware.hex $(BUILD)/firmware.bin
else
# There is deliberately no firmware.bin: the firmware occupies two flash ranges
# with the FPGA configuration between them, and a flat image would erase it.
all: $(BUILD)/firmware.elf $(BUILD)/firmware.hex $(BUILD)/firmware-low.bin $(BUILD)/firmware-main.bin
endif

$(BUILD)/firmware.elf: $(OBJ) $(LD_FILE)
	$(STEPECHO) "LINK $@"
	$(Q)echo $(OBJ) > $(BUILD)/firmware.objs
	$(Q)$(CC) -o $@ $(LDFLAGS) @$(BUILD)/firmware.objs -Wl,--print-memory-usage -Wl,--start-group $(LIBS) -Wl,--end-group
	$(Q)$(PYTHON) $(TOP)/tools/build_memory_info.py $@.map $(BUILD) --elf $@

$(BUILD)/firmware.hex: $(BUILD)/firmware.elf
	$(STEPECHO) "Create $@"
	$(Q)$(OBJCOPY) -O ihex $^ $@

$(BUILD)/firmware.bin: $(BUILD)/firmware.elf
	$(STEPECHO) "Create $@"
	$(Q)$(OBJCOPY) -O binary --gap-fill 0xff $^ $@

$(BUILD)/firmware-low.bin: $(BUILD)/firmware.elf
	$(STEPECHO) "Create $@"
	$(Q)$(OBJCOPY) -O binary -j .boot $^ $@

$(BUILD)/firmware-main.bin: $(BUILD)/firmware.elf
	$(STEPECHO) "Create $@"
	$(Q)$(OBJCOPY) -O binary -j .text -j .data -j .ramfunc $^ $@

include $(TOP)/py/mkrules.mk
