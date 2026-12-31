/* This file is part of the CircuitPython project: https://circuitpython.org
 *
 * SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
 *
 * SPDX-License-Identifier: MIT
 */

/* AG32VH303xC: 256 KiB flash, 128 KiB SRAM.
 *
 * The option bytes of the board that was examined make the boot ROM load the FPGA from an
 * uncompressed image at 0x80007000. That image is too big to keep, so the firmware loads
 * a compressed one instead. The boot ROM gives up if it finds no image, which it decides
 * from the third word: FPGA_NONE keeps that blank.
 *
 * FLASH_FS must match supervisor/internal_flash.h.
 */
MEMORY
{
    FLASH_LOW       (rx)  : ORIGIN = 0x80000000, LENGTH = 28K
    FPGA_NONE       (r)   : ORIGIN = 0x80007000, LENGTH = 16
    FLASH_FIRMWARE  (rx)  : ORIGIN = 0x80007010, LENGTH = 164K - 16
    FLASH_FS        (r)   : ORIGIN = 0x80030000, LENGTH = 64K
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
        *(.rodata.fpga_image)
        /* What doesn't fit in FLASH_FIRMWARE. Any code will do. */
        *(.text.mp_obj_*)
        *libgcc.a:*(.text .text.* .rodata .rodata.*)
        *libc_nano.a:*(.text .text.* .rodata .rodata.* .srodata .srodata.*)
        . = ALIGN(4);
    } > FLASH_LOW

    .fpga_none :
    {
        LONG(0xffffffff) LONG(0xffffffff) LONG(0xffffffff) LONG(0xffffffff)
    } > FPGA_NONE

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
