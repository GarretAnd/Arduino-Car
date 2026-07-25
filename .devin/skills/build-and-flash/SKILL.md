---
name: build-and-flash
description: >-
  Compile, link, and flash the Arduino-Car firmware for the ATmega328P using
  avr-gcc, avr-objcopy, and avrdude. Use this skill whenever you need to build
  one of the two firmware targets — carMain.c (the receiver running on the car)
  or controllerMain.c (the transmitter/remote) — from the bare-metal C sources,
  produce a .hex image, or flash it onto a board. This repo has no Makefile or
  build system, so this skill is the source of truth for how to build and flash.
---

# Build & Flash Arduino-Car Firmware

This is a bare-metal AVR C project targeting the **ATmega328P** running at
**16 MHz**. There are two independent firmware targets, each with its own
`main()`:

- **`carMain.c`** — the receiver mounted on the car. Reads RF packets and drives
  the steering servo and the motors.
- **`controllerMain.c`** — the transmitter/remote. Reads the joystick, drives a
  7-segment display, and sends RF packets.

Both targets pull in shared driver sources from `mylib/`. There is **no Makefile
or build system checked into the repo**, so compile the sources directly with
`avr-gcc` as documented below.

## Toolchain

You need the AVR GNU toolchain and the flashing utility:

- `avr-gcc` — compiler/linker
- `avr-objcopy` — ELF → Intel HEX conversion
- `avrdude` — flasher

On Debian/Ubuntu: `sudo apt-get install gcc-avr avr-libc avrdude`.

## Common compile flags

Use these flags for every source file so the generated code matches the target
MCU and clock:

- `-mmcu=atmega328p` — target the ATmega328P (used at both compile and link time).
- `-DF_CPU=16000000UL` — declare the 16 MHz clock. This is required by
  `<avr/delay.h>` and by the I2C bit-rate math (see the clock note below).
- `-Os` — optimize for size (the standard choice for AVR flash-constrained
  builds). `-O2` also works if you prefer speed over size.
- `-std=gnu99` — the sources use GNU C99 features.
- `-Wall` — surface warnings.
- `-Imylib` — put `mylib/` on the include path so the `#include "..."` driver
  headers resolve.

Define them once for convenience:

```sh
CFLAGS="-mmcu=atmega328p -DF_CPU=16000000UL -Os -std=gnu99 -Wall -Imylib"
```

> **Header note:** the `.c` sources `#include "USARTE85.h"`, `"ioE85.h"`,
> `"i2c.h"`, `"nrf24l01Plus.h"`, `"txlib.h"`, `"rxlib.h"`, `"SteeringLib.h"`,
> `"motorlib.h"`, `"JoySticklib.h"`, and `"displayLib.h"`, but these header files
> are **not currently checked into the repo** (only the `.c` files live in
> `mylib/`). The compile commands below will fail with "No such file or
> directory" until the corresponding headers are present in `mylib/`. If a build
> fails for that reason, obtain/restore the matching `mylib/*.h` files first —
> this is a missing-source problem, not a flag problem.

## Clock assumption (16 MHz)

`mylib/i2c.c` hard-codes the I2C (TWI) bit-rate register for a **16 MHz CPU
clock**:

```c
// Bit rate = F_CPU / (16 + 2*TWBR * Prescaler)
//  => TWBR = (16e6 / 100e3 - 16) / 2 = 72 for 100 kHz with 16 MHz clock
TWBR = 72;
```

`TWBR = 72` yields the standard 100 kHz I2C bus speed **only at 16 MHz**. If the
board runs at a different clock, the I2C bus (motor driver PCA9685, HT16K33
display) will run at the wrong speed. Always build and run these targets at
16 MHz, and keep `-DF_CPU=16000000UL` consistent with the hardware.

## Which `mylib/` sources each target needs

The required sources come directly from the `#include "..."` lines at the top of
each target. Each included driver header has a matching `.c` in `mylib/` that
must be compiled and linked in.

### `carMain.c` (receiver / car)

Includes: `USARTE85.h`, `ioE85.h`, `i2c.h`, `txlib.h`, `nrf24l01Plus.h`,
`rxlib.h`, `SteeringLib.h`, `motorlib.h`.

Sources to compile and link:

```
carMain.c
mylib/USARTE85.c
mylib/ioE85.c
mylib/i2c.c
mylib/txlib.c
mylib/nrf24l01Plus.c
mylib/rxlib.c
mylib/SteeringLib.c
mylib/motorlib.c
```

### `controllerMain.c` (transmitter / remote)

Includes: `USARTE85.h`, `ioE85.h`, `i2c.h`, `JoySticklib.h`, `displayLib.h`,
`txlib.h`, `nrf24l01Plus.h`, `rxlib.h`.

Sources to compile and link:

```
controllerMain.c
mylib/USARTE85.c
mylib/ioE85.c
mylib/i2c.c
mylib/JoySticklib.c
mylib/displayLib.c
mylib/txlib.c
mylib/nrf24l01Plus.c
mylib/rxlib.c
```

Note the difference: the car target adds `SteeringLib.c` + `motorlib.c` (servo
and motor control), while the controller target adds `JoySticklib.c` +
`displayLib.c` (joystick input and 7-segment display). Both share the USART,
I2C, and RF (`nrf24l01Plus` + `txlib`/`rxlib`) drivers.

## Step 1 — Compile & link to an ELF

Run from the repository root. The simplest approach compiles all sources in one
`avr-gcc` invocation (compile + link in a single step).

Build the **car** target:

```sh
avr-gcc $CFLAGS -o carMain.elf \
  carMain.c \
  mylib/USARTE85.c mylib/ioE85.c mylib/i2c.c \
  mylib/txlib.c mylib/nrf24l01Plus.c mylib/rxlib.c \
  mylib/SteeringLib.c mylib/motorlib.c
```

Build the **controller** target:

```sh
avr-gcc $CFLAGS -o controllerMain.elf \
  controllerMain.c \
  mylib/USARTE85.c mylib/ioE85.c mylib/i2c.c \
  mylib/JoySticklib.c mylib/displayLib.c \
  mylib/txlib.c mylib/nrf24l01Plus.c mylib/rxlib.c
```

(If you prefer, compile each `.c` to a `.o` with `avr-gcc $CFLAGS -c <file>.c`
and link the object files together in a final `avr-gcc $CFLAGS -o out.elf *.o`
step. The single-command form above is equivalent and simpler.)

## Step 2 — Convert ELF → Intel HEX

`avrdude` flashes an Intel HEX image, so extract the flash section from the ELF:

```sh
avr-objcopy -O ihex -R .eeprom carMain.elf carMain.hex
avr-objcopy -O ihex -R .eeprom controllerMain.elf controllerMain.hex
```

- `-O ihex` — output Intel HEX format.
- `-R .eeprom` — drop the EEPROM section so only the program flash is written.

Optionally check the size against the ATmega328P's 32 KB flash / 2 KB RAM:

```sh
avr-size --mcu=atmega328p -C carMain.elf
```

## Step 3 — Flash with avrdude

The ATmega328P here is an Arduino-style board flashed over USB serial using the
**arduino** programmer (the on-board bootloader). Set the serial port and baud
to match your board, then write the HEX to flash:

```sh
# Adjust PORT to your board's serial device:
#   Linux:   /dev/ttyUSB0 or /dev/ttyACM0
#   macOS:   /dev/tty.usbserial-* or /dev/tty.usbmodem*
PORT=/dev/ttyUSB0

avrdude -p atmega328p -c arduino -P "$PORT" -b 115200 -U flash:w:carMain.hex:i
```

For the controller target, flash its HEX instead:

```sh
avrdude -p atmega328p -c arduino -P "$PORT" -b 115200 -U flash:w:controllerMain.hex:i
```

Flag reference:

- `-p atmega328p` — target part.
- `-c arduino` — use the Arduino bootloader protocol (STK500v1 over serial).
- `-P "$PORT"` — the serial port the board enumerates as.
- `-b 115200` — bootloader baud rate. This matches the common Optiboot
  bootloader (Uno / Nano newer bootloader). If flashing fails to sync, try
  `-b 57600` (older Nano / Duemilanove bootloaders).
- `-U flash:w:<file>.hex:i` — write (`w`) the Intel HEX (`i`) image to flash.

The car firmware goes on the board mounted in the car; the controller firmware
goes on the board in the remote. Build and flash each target to its own board.

## Quick reference

```sh
CFLAGS="-mmcu=atmega328p -DF_CPU=16000000UL -Os -std=gnu99 -Wall -Imylib"
PORT=/dev/ttyUSB0

# Car (receiver)
avr-gcc $CFLAGS -o carMain.elf carMain.c \
  mylib/USARTE85.c mylib/ioE85.c mylib/i2c.c \
  mylib/txlib.c mylib/nrf24l01Plus.c mylib/rxlib.c \
  mylib/SteeringLib.c mylib/motorlib.c
avr-objcopy -O ihex -R .eeprom carMain.elf carMain.hex
avrdude -p atmega328p -c arduino -P "$PORT" -b 115200 -U flash:w:carMain.hex:i

# Controller (transmitter)
avr-gcc $CFLAGS -o controllerMain.elf controllerMain.c \
  mylib/USARTE85.c mylib/ioE85.c mylib/i2c.c \
  mylib/JoySticklib.c mylib/displayLib.c \
  mylib/txlib.c mylib/nrf24l01Plus.c mylib/rxlib.c
avr-objcopy -O ihex -R .eeprom controllerMain.elf controllerMain.hex
avrdude -p atmega328p -c arduino -P "$PORT" -b 115200 -U flash:w:controllerMain.hex:i
```
