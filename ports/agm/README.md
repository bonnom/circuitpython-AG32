# AGM AG32

CircuitPython for AGM's AG32 microcontrollers: an RV32IMAFC core with a small FPGA
between its peripherals and its pins, and 128 KiB of SRAM.

| Board | Chip | Flash | CIRCUITPY |
|---|---|---|---|
| `ag32vh303_devboard` | AG32VH303RCT6, also sold as AG32VH407RCT6 | 256 KiB | 64 KiB |
| `ag32vf407_devboard` | AG32VF407VGT6, AGM's development board | 1 MiB | 348 KiB |

In these part numbers, C means 256 KiB of flash and G means 1 MiB. If in doubt,
`tools/flash_size.py` asks the chip. The PSRAM of the VH parts isn't used. The 256 KiB
build leaves out many modules, `json` and `re` among them.

CircuitPython runs on an AG32VH303RCT6, with its console on UART0 and over USB, and CIRCUITPY
as a USB drive. **The 1 MiB build has not run on hardware yet**, only in
`tools/emulate.py`, which models the chip the way the port expects it to behave.

Register information comes from the AG32 MCU Reference Manual and
[AGaMEMnon](https://github.com/bbenchoff/AGaMEMnon), an open toolchain for the chip.
No code from AGM's SDK is used, because its repository has no license.

## Status

| Feature | 256 KiB build | 1 MiB build |
|---|---|---|
| REPL, `code.py`, soft reload, CIRCUITPY | Works on hardware | Works in the emulator |
| Console on UART0, 115200 baud | Works on hardware | Works in the emulator |
| `time`, `storage`, `microcontroller` | Works on hardware | Works in the emulator |
| `digitalio` | Works in the emulator | Works in the emulator |
| `json`, `re`, `ulab` | Left out | Works in the emulator |
| Other modules that don't need a port implementation | Built, not tried one by one | Built, not tried one by one |
| USB (CDC and MSC) | Works on hardware, tried with Linux | Builds |
| `busio`, `analogio`, `pwmio` and other hardware modules | Not implemented | Not implemented |

## Pins

A GPIO only reaches a pad if the FPGA bitstream connects it. The names in `board`
assume the pin assignment in AGM's example for the 407 board. For the VH303 board they
aren't known, so `board` is empty; its console is on pins 42 (TX) and 43 (RX).

| Name | GPIO | LQFP-100 pin |
|---|---|---|
| `LED1` to `LED4` | GPIO4.1 to GPIO4.4 | 34, 33, 32, 31 |
| `BUTTON1`, `BUTTON2` | GPIO6.2, GPIO6.4 | 23, 24 |
| `SWITCH1`, `SWITCH2` | GPIO6.5, GPIO6.6 | 29, 30 |
| Console TX, RX | GPIO7.6, GPIO6.1 | 68, 69 |

Other packages and bitstreams differ. `microcontroller.pin` has all 80 GPIOs, for use
with your own bitstream. Pulls are also set by the bitstream, so `digitalio` only
accepts `pull=None`.

## Flash layout, 1 MiB

| Address | Size | Contents |
|---|---|---|
| `0x80000000` | 28 KiB | Firmware, `firmware-low.bin` |
| `0x80007000` | 36 KiB | Reserved for an FPGA image |
| `0x80010000` | 512 KiB | Firmware, `firmware-main.bin` |
| `0x80090000` | 348 KiB | CIRCUITPY |
| `0x800e7000` | 100 KiB | Reserved for an FPGA image |

Option bytes tell the boot ROM where the FPGA image is. AGM's tools put it at the end
of flash by default, and the one factory board that AGaMEMnon documents has it near the
start, so both places are left alone. This is also why there are two firmware files.

## Flash layout, 256 KiB

| Address | Size | Contents |
|---|---|---|
| `0x80000000` | 192 KiB | Firmware, `firmware.bin` |
| `0x80030000` | 64 KiB | CIRCUITPY |

As shipped, the VH303 board has a 100 KB FPGA image at `0x80007000`, which the boot ROM
loads. There is no room for that, so the firmware loads the FPGA itself, from a compressed
image of 5.5 KB. 16 blank bytes at `0x80007000` tell the boot ROM that there is no image.

## Building

    make fetch-port-submodules

Needs a RISC-V GCC with newlib and an `rv32imafc/ilp32f` multilib.

    make BOARD=ag32vf407_devboard

The VH303 board needs an FPGA image first. It is made from the one the board comes with,
which isn't included here because AGM gives no license for it:

    export PYTHONPATH=path/to/AGaMEMnon
    tools/uart_flash.py /dev/ttyUSB0 backup factory.bin
    tools/fpga_usb.py factory.bin boards/ag32vh303_devboard/fpga.bin
    make BOARD=ag32vh303_devboard

To try the result without a board:

    pip install unicorn intelhex
    tools/emulate.py build-ag32vf407_devboard/firmware.hex "import board" "dir(board)"

## First run on a VH303 board

This needs a USB serial adapter on pins 42 (TX) and 43 (RX).

1. Pull BOOT0 (pin 60) high and BOOT1 (pin 25) low, and reset.
2. Write the firmware. This saves all of flash first. Keep the backup from before the
   very first time: it is the only copy of the factory FPGA image.

       tools/uart_flash.py /dev/ttyUSB0 write build-ag32vh303_devboard/firmware.bin before.bin

3. Pull BOOT0 low, reset, and open the serial port at 115200 baud.

To go back: `tools/uart_flash.py /dev/ttyUSB0 restore factory.bin`

The USB connector of the board may be for power only. If so, wire a USB cable to the chip:
D- to pin 44, D+ to pin 45, and GND. No other parts are needed for a first test.

## First run on a 407 board

This needs a CMSIS-DAP probe, and AGaMEMnon with its OpenOCD. Use `tools/flash.py` and
not `agamemnon flash`, which only handles the first 256 KiB.

    export PYTHONPATH=path/to/AGaMEMnon

1. Back up the flash. This is the only copy of the factory bitstream:

       tools/flash.py backup factory.bin

2. Find the PLL frequency in that bitstream:

       tools/pll_rate.py factory.bin

   If it isn't 240 MHz, change `BOARD_PLL_HZ` in `mpconfigboard.h` and build again. The
   chip can't report it. If it is wrong, the console baud rate and all timing are wrong
   by the same ratio. USB also needs the bitstream to supply its 60 MHz clock.

3. Write the firmware. This makes another backup first, and refuses to write if the FPGA
   image is in the way:

       tools/flash.py write build-ag32vf407_devboard before.bin

To go back: `tools/flash.py restore factory.bin`

## Unverified on silicon

If something doesn't work, look here first:

- Starting after power-up. On the VH303 board, starting after a reset with BOOT0 low works.
- On the 407 board, USB. It works on the VH303 with the same code, but needs an FPGA image
  that supplies the 60 MHz clock and leaves the USB pins alone.
- Everything in `tools/flash.py` past the first 256 KiB of flash. AGaMEMnon has only
  used its flash routines on 256 KiB.
- On the 407 board, starting the PLL while running from flash
  (`peripherals/ag32_clocks.c`). If the PLL is already running it is left alone, because
  the one AG32VF407 that AGaMEMnon tried it on did not lock again.

Things that hardware showed and the emulator doesn't:

- The PLL needs a reference of 8 MHz here. From 4 MHz it locks at the right frequency, but
  jitters so much that UART output is garbled.
- Programming flash needs a flash clock divider of 4 or less at 240 MHz. Above that, a 4 KiB
  sector takes 1.7 seconds instead of 20 milliseconds.
- The factory FPGA image of the VH303 board holds the USB data lines low with one pin setting,
  so the pull-up on D+ has no effect. `tools/fpga_usb.py` clears it.
