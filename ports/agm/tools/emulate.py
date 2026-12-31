#!/usr/bin/env python3
# This file is part of the CircuitPython project: https://circuitpython.org
#
# SPDX-FileCopyrightText: Copyright (c) 2026 CircuitPython AG32 port contributors
#
# SPDX-License-Identifier: MIT
"""Boot firmware.hex on a minimal AG32 model and type at its REPL.

This checks the firmware's logic, not the hardware: the registers behave the way
the port believes they do. USB is present but never sees a host. Execution speed
and flash timing are not modelled.

Needs: pip install unicorn intelhex
"""

import argparse
import struct
import sys

import intelhex
from unicorn import UC_ARCH_RISCV, UC_HOOK_BLOCK, UC_HOOK_MEM_INVALID, UC_HOOK_MEM_WRITE
from unicorn import UC_MODE_RISCV32, UC_PROT_ALL, Uc, UcError
from unicorn import riscv_const as rv

FLASH = 0x80000000
SRAM, SRAM_SIZE = 0x20000000, 128 * 1024
SECTOR = 4096
CHUNK = 2000  # instructions between interrupt checks
WFI = bytes.fromhex("73005010")
UNIQUE_ID = b"emulated AG32 ID"
NEVER = (1 << 64) - 1
FPGA_IMAGE_SIZE = 99944


class Flash1M:
    size = 1024 * 1024
    # Places the FPGA image may be, and CIRCUITPY. See linking/ag32vf407xg.ld.
    fpga = ((0x80007000, 0x80010000), (0x800E7000, 0x80100000))
    circuitpy, circuitpy_end = 0x80090000, 0x800E7000
    loads_fpga = False


class Flash256K:
    size = 256 * 1024
    fpga = ()
    circuitpy, circuitpy_end = 0x80030000, 0x80040000
    # The firmware has to load the FPGA itself. Until then the PLL can't lock.
    loads_fpga = True


def crc32_bzip2(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte << 24
        for _ in range(8):
            crc = (crc << 1 ^ (0x04C11DB7 if crc & 0x80000000 else 0)) & 0xFFFFFFFF
    return crc ^ 0xFFFFFFFF


class Reset(Exception):
    pass


class AG32:
    def __init__(self, image, pll_works=True, pll_running=False):
        self.part = Flash256K if image.maxaddr() < FLASH + Flash256K.size else Flash1M
        self.flash = bytearray(b"\xff" * self.part.size)
        for start, end in image.segments():
            self.flash[start - FLASH : end - FLASH] = image.tobinarray(
                start=start, end=end - 1
            ).tobytes()
        # Stands in for the bitstream, so any damage to it is noticed.
        for start, end in self.part.fpga:
            if any(b != 0xFF for b in self.flash[start - FLASH : end - FLASH]):
                raise SystemExit("firmware overlaps the FPGA configuration")
            self.flash[start - FLASH : end - FLASH] = bytes(
                (i * 7 + 3) & 0xFF for i in range(end - start)
            )
        self.fpga = self.fpga_contents(self.flash)
        self.pll_works = pll_works
        self.pll_running = pll_running
        self.sram = None
        self.output = bytearray()
        self.rx = bytearray()
        self.problems = []
        self.gpio_log = []
        self.erases = 0
        self.resets = 0
        self.power_up()

        # The boot ROM would load an FPGA image if it recognised one here.
        if self.part is Flash256K and self.flash[0x700B] >> 5 in (1, 5):
            raise SystemExit("the boot ROM would take the firmware for an FPGA image")

    def fpga_contents(self, flash):
        return [bytes(flash[start - FLASH : end - FLASH]) for start, end in self.part.fpga]

    def power_up(self):
        uc = self.uc = Uc(UC_ARCH_RISCV, UC_MODE_RISCV32)
        uc.mem_map(FLASH, self.part.size, UC_PROT_ALL)
        uc.mem_write(FLASH, bytes(self.flash))
        uc.mem_map(SRAM, SRAM_SIZE, UC_PROT_ALL)
        if self.sram:
            uc.mem_write(SRAM, self.sram)
        for base, size in (
            (0x02000000, 0x10000),
            (0x03000000, 0x1000),
            (0x0C000000, 0x201000),
            (0x40000000, 0x30000),
            (0x41000000, 0x3000),
        ):
            uc.mmio_map(base, size, self.read, base, self.write, base)
        uc.hook_add(
            UC_HOOK_MEM_WRITE, self.on_flash_write, begin=FLASH, end=FLASH + self.part.size - 1
        )
        uc.hook_add(UC_HOOK_MEM_INVALID, self.on_invalid)
        self.regs = {0x03000100: 0x40200001, 0x41001124: 0x84, 0x02004004: 0xFFFFFFFF}
        if self.pll_running:
            self.regs[0x0300000C] = 0x26
        self.fpga_loaded = not self.part.loads_fpga
        self.fpga_stream = bytearray()
        self.mtime = 0
        self.key = 0
        self.unlocked = False
        self.busy_polls = 0
        self.pc = FLASH
        self.block_hook = None

    # Memory mapped registers

    def read(self, uc, offset, size, base):
        addr = base + offset
        if addr == 0x0200BFF8:
            self.mtime += 1
            return self.mtime & 0xFFFFFFFF
        if addr == 0x0200BFFC:
            return self.mtime >> 32
        if addr == 0x0300000C:
            clk = self.regs.get(addr, 0)
            ready = (0x10 if clk & 0x04 else 0) | (
                0x40
                if clk & 0x20 and self.fpga_loaded and (self.pll_works or self.pll_running)
                else 0
            )
            return clk & ~0x50 | ready
        if addr == 0x4000100C:
            self.busy_polls = max(0, self.busy_polls - 1)
            return 1 if self.busy_polls else 0
        if addr == 0x0C200004:
            return 24 if self.uart_irq() else 0
        if addr == 0x40025018:
            return 0x80 | (0 if self.rx else 0x10)
        if addr == 0x40025000:
            return self.rx.pop(0) if self.rx else 0
        if 0x40014000 <= addr < 0x4001E000 and addr & 0xFFF < 0x400:
            port = addr & ~0xFFF
            return self.regs.get(port, 0) & (addr & 0x3FC) >> 2
        return self.regs.get(addr, 0)

    def write(self, uc, offset, size, value, base):
        addr = base + offset
        if addr == 0x40025000:
            self.output.append(value & 0xFF)
        elif 0x40014000 <= addr < 0x4001E000 and addr & 0xFFF < 0x400:
            port, mask = addr & ~0xFFF, (addr & 0x3FC) >> 2
            # Only pins set as outputs take the value.
            mask &= self.regs.get(port + 0x400, 0)
            new = self.regs.get(port, 0) & ~mask | value & mask
            if new != self.regs.get(port, 0):
                self.gpio_log.append(((port - 0x40014000) >> 12, new))
            self.regs[port] = new
        elif addr == 0x0300000C:
            if self.pll_running and not value & 0x20:
                self.pll_running = self.pll_works = False
            self.regs[addr] = value
        elif addr == 0x41001140:
            self.regs[addr] = value & ~2  # controller reset finishes at once
        elif addr == 0x40001004:
            self.unlocked = self.key == 0x45670123 and value == 0xCDEF89AB
            self.key = value
        elif addr == 0x40001010:
            self.flash_control(value)
        elif addr == 0x40010000:
            self.regs[addr] = value
            if self.regs.get(0x0300000C, 0) & 0x23:
                self.problems.append("loading the FPGA with the PLL in use")
            self.fpga_stream.clear()
            self.fpga_loaded = False
        elif addr == 0x4001000C:
            self.fpga_stream += value.to_bytes(4, "little")
            if len(self.fpga_stream) == FPGA_IMAGE_SIZE:
                crc = int.from_bytes(self.fpga_stream[-4:], "big")
                self.fpga_loaded = crc32_bzip2(self.fpga_stream[:-4]) == crc
                self.regs[0x40010010] = 0x000F0002 if self.fpga_loaded else 1
                if not self.fpga_loaded:
                    self.problems.append("the FPGA image is damaged")
        elif addr == 0x40011008 and value & 2:
            self.regs[0x03000004] = 1 << 30
            uc.emu_stop()
            self.pending_reset = True
        else:
            self.regs[addr] = value

    # Flash

    def flash_control(self, value):
        self.regs[0x40001010] = value
        if value == 0x80:
            self.unlocked = False
        elif not self.unlocked:
            self.problems.append("flash operation while locked")
        elif value == 0x42:
            sector = self.regs.get(0x40001014, 0)
            if sector % SECTOR or not self.part.circuitpy <= sector < self.part.circuitpy_end:
                self.problems.append(f"erase of {sector:#x}")
                return
            self.uc.mem_write(sector, b"\xff" * SECTOR)
            self.erases += 1
            self.busy_polls = 5
        elif value == 0x4040:
            read = self.regs.get(0x4000102C, 0)
            end = read >> 8 & 0xFF
            if read & 0xFF00FF != 0x04004B or end not in (4, 8, 12, 16):
                self.problems.append(f"unknown flash read {read:#x}")
                return
            self.regs[0x40001030] = int.from_bytes(UNIQUE_ID[end - 4 : end], "little")
            self.busy_polls = 5
        if self.unlocked and self.block_hook is None:
            self.block_hook = self.uc.hook_add(UC_HOOK_BLOCK, self.on_block)

    def on_block(self, uc, address, size, _):
        if self.unlocked and address >= FLASH:
            self.problems.append(f"ran from flash at {address:#x} while writing it")

    def on_flash_write(self, uc, access, address, size, value, _):
        if not (self.unlocked and self.regs.get(0x40001010) == 0x8001):
            self.problems.append(f"stray write to flash at {address:#x}")
        elif size != 4 or bytes(uc.mem_read(address, 4)) != b"\xff\xff\xff\xff":
            self.problems.append(f"programmed {address:#x} without erasing it")
        self.busy_polls = 2

    def on_invalid(self, uc, access, address, size, value, _):
        pc = uc.reg_read(rv.UC_RISCV_REG_PC)
        self.problems.append(f"bad access to {address:#x} from {pc:#x}")
        return False

    # Execution

    def uart_irq(self):
        return (
            self.rx
            and self.regs.get(0x40025038, 0) & 0x50
            and self.regs.get(0x0C002000, 0) & 1 << 24
        )

    def pending_cause(self):
        mie = self.uc.reg_read(rv.UC_RISCV_REG_MIE)
        deadline = self.regs.get(0x02004004, 0) << 32 | self.regs.get(0x02004000, 0)
        if mie & 0x800 and self.uart_irq():
            return 0x8000000B
        if mie & 0x80 and self.mtime >= deadline:
            return 0x80000007
        return None

    def deliver_interrupt(self):
        uc = self.uc
        # Hardware takes an interrupt as soon as it is unmasked, so if one is
        # pending, creep forward to that point.
        for _ in range(500):
            cause = self.pending_cause()
            if cause is None or self.pending_reset:
                return
            mstatus = uc.reg_read(rv.UC_RISCV_REG_MSTATUS)
            if mstatus & 8:
                break
            self.run(1)
        else:
            return
        uc.reg_write(rv.UC_RISCV_REG_MEPC, self.pc)
        uc.reg_write(rv.UC_RISCV_REG_MCAUSE, cause)
        uc.reg_write(rv.UC_RISCV_REG_MSTATUS, mstatus & ~8 | 0x1880)
        self.pc = uc.reg_read(rv.UC_RISCV_REG_MTVEC) & ~3

    def run(self, count):
        try:
            self.uc.emu_start(self.pc, 0xFFFFFFFF, count=count)
        except UcError as e:
            pc = self.uc.reg_read(rv.UC_RISCV_REG_PC)
            raise SystemExit(f"\ncrash at {pc:#x}: {e}; {self.problems[-3:]}")
        self.pc = self.uc.reg_read(rv.UC_RISCV_REG_PC)
        self.mtime += count
        if self.pending_reset:
            return
        # Unicorn stops on a wfi, or just after it.
        for at in (self.pc, self.pc - 4):
            if bytes(self.uc.mem_read(at, 4)) == WFI:
                # Finish now if an interrupt is pending, or at the next timer event.
                deadline = self.regs.get(0x02004004, 0) << 32 | self.regs.get(0x02004000, 0)
                if self.pending_cause() is None and self.mtime < deadline < NEVER:
                    self.mtime = deadline
                self.pc = at + 4
                break

    def step(self):
        self.pending_reset = False
        self.run(CHUNK)
        if self.pending_reset:
            self.sram = bytes(self.uc.mem_read(SRAM, SRAM_SIZE))
            self.flash = bytearray(self.uc.mem_read(FLASH, self.part.size))
            self.power_up()
            self.regs[0x03000004] = 1 << 30
            self.resets += 1
            return
        self.deliver_interrupt()

    def wait_for(self, text, steps=300000):
        want = text.encode()
        for _ in range(steps):
            at = self.output.find(want)
            if at >= 0:
                got = self.output[: at + len(want)]
                del self.output[: at + len(want)]
                return got.decode(errors="replace")
            self.step()
        raise SystemExit(
            f"\ntimed out waiting for {text!r}; pc={self.pc:#x}, output so far:\n"
            f"{self.output.decode(errors='replace')}\nproblems: {self.problems[-5:]}"
        )

    def repl(self, line):
        self.rx += line.encode() + b"\r"
        return self.wait_for("\r\n>>> ").split("\r\n", 1)[-1].removesuffix(">>> ").strip()


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter
    )
    parser.add_argument("hex")
    parser.add_argument("lines", nargs="*", help="REPL lines to run")
    parser.add_argument("--no-pll", action="store_true", help="the PLL never locks")
    parser.add_argument(
        "--pll-running", action="store_true", help="the PLL is on from reset, and can't restart"
    )
    args = parser.parse_args()

    chip = AG32(
        intelhex.IntelHex(args.hex), pll_works=not args.no_pll, pll_running=args.pll_running
    )
    print(chip.wait_for("any key to enter the REPL", steps=200000))
    chip.rx += b"\r"
    print(chip.wait_for(">>> "), end="")
    for line in args.lines:
        print(f"{line}\n{chip.repl(line)}\n>>> ", end="")
    print()

    flash = bytes(chip.uc.mem_read(FLASH, chip.part.size))
    if chip.fpga_contents(flash) != chip.fpga:
        chip.problems.append("the FPGA configuration was modified")
    if not chip.fpga_loaded:
        chip.problems.append("the FPGA was not loaded")
    print(
        f"[{chip.erases} sector erases, {chip.resets} resets, GPIO changes {chip.gpio_log[-8:]}]"
    )
    for problem in dict.fromkeys(chip.problems):
        print("PROBLEM:", problem)
    sys.exit(bool(chip.problems))


if __name__ == "__main__":
    main()
