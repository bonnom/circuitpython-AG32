// This file is part of the CircuitPython project: https://circuitpython.org
//
// SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
//
// SPDX-License-Identifier: MIT

    .section .reset_vector, "ax", @progbits
    .global _start
    .type _start, @function
_start:
    csrci mstatus, 8            // MIE off
    csrw  mie, zero

    .option push
    .option norelax
    la    gp, __global_pointer$
    .option pop
    la    sp, _estack

    la    t0, ag32_trap_entry   // direct mode: low bits are zero
    csrw  mtvec, t0

    li    t0, 0x6000            // mstatus.FS: enable the FPU
    csrs  mstatus, t0
    csrw  fcsr, zero

    la    a0, _sdata
    la    a1, _sidata
    la    a2, _edata
    call  copy_words
    la    a0, _sramfunc
    la    a1, _siramfunc
    la    a2, _eramfunc
    call  copy_words
    fence.i

    la    a0, _sbss
    la    a1, _ebss
1:  bgeu  a0, a1, 2f
    sw    zero, 0(a0)
    addi  a0, a0, 4
    j     1b
2:
    call  main
3:  j     3b
    .size _start, . - _start

// a0: destination, a1: source, a2: destination end
copy_words:
1:  bgeu  a0, a2, 2f
    lw    t0, 0(a1)
    sw    t0, 0(a0)
    addi  a0, a0, 4
    addi  a1, a1, 4
    j     1b
2:  ret
