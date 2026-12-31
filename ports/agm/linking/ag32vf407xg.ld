/* This file is part of the CircuitPython project: https://circuitpython.org
 *
 * SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
 *
 * SPDX-License-Identifier: MIT
 */

/* AG32VF407xG and AG32VH407xG: 1 MiB flash, 128 KiB SRAM.
 *
 * The boot ROM loads the FPGA from flash, at an address set by option bytes. Two
 * places are known to be used, and nothing here may touch either:
 *   0x80007000-0x8000ffff  decompressor and compressed bitstream, as found on
 *                          a factory AG32VF303 board
 *   the last 100 KiB       default of AGM's tools: 100 KiB, or 48 if compressed
 *
 * FLASH_FS must match supervisor/internal_flash.h.
 */
MEMORY
{
    FLASH_LOW       (rx)  : ORIGIN = 0x80000000, LENGTH = 28K
    FPGA_CONFIG     (r)   : ORIGIN = 0x80007000, LENGTH = 36K
    FLASH_FIRMWARE  (rx)  : ORIGIN = 0x80010000, LENGTH = 512K
    FLASH_FS        (r)   : ORIGIN = 0x80090000, LENGTH = 348K
    FPGA_CONFIG_END (r)   : ORIGIN = 0x800e7000, LENGTH = 100K
    RAM             (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

ENTRY(_start)
ASSERT(_start == ORIGIN(FLASH_LOW), "the reset vector is not at the start of flash")

SECTIONS
{
    /* The reset vector has to be at the start of flash. */
    .boot :
    {
        KEEP(*(.reset_vector))
        *libgcc.a:*(.text .text.* .rodata .rodata.*)
        *libc_nano.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
        . = ALIGN(4);
    } > FLASH_LOW

    .text :
    {
        . = ALIGN(4);
        __property_getter_start = .;
        *(.property_getter)
        __property_getter_end = .;
        __property_getset_start = .;
        *(.property_getset)
        __property_getset_end = .;
        *(.text .text.*)
        *(.rodata .rodata.* .srodata .srodata.*)
        . = ALIGN(4);
    } > FLASH_FIRMWARE

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data .data.*)
        __global_pointer$ = . + 0x800;
        *(.sdata .sdata.*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT> FLASH_FIRMWARE
    _sidata = LOADADDR(.data);

    /* Code that runs while flash cannot be read. */
    .ramfunc :
    {
        . = ALIGN(4);
        _sramfunc = .;
        *(.ramfunc .ramfunc.*)
        . = ALIGN(4);
        _eramfunc = .;
    } > RAM AT> FLASH_FIRMWARE
    _siramfunc = LOADADDR(.ramfunc);

    /* Survives a reset: used to pass the safe mode reason across it. */
    .saved_word (NOLOAD) :
    {
        . = ALIGN(4);
        _saved_word = .;
        . += 4;
    } > RAM

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.sbss .sbss.*)
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
        _ezero = .;
    } > RAM

    _estack = ORIGIN(RAM) + LENGTH(RAM);

    /DISCARD/ : { *(.eh_frame .eh_frame.*) }
}
