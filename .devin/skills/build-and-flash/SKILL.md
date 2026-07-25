---
name: build-and-flash
description: >-
  Compile, link, and flash the Arduino-Car firmware for the ATmega328P using
  avr-gcc, avr-objcopy, and avrdude. Use this skill whenever you need to build
  or upload either firmware target — the car receiver (carMain.c) or the
  controller/remote transmitter (controllerMain.c) — since the repository has no
  Makefile or other build system checked in.
---

# Build & Flash Arduino-Car Firmware

This is a bare-metal AVR C project for the **ATmega328P** running at **16 MHz**.
There are two independent firmware targets, each with its own `main()`:

| Target            | Source            | Role                                   |
| ----------------- | ----------------- | -------------------------------------- |
| Car (receiver)    | `carMain.c`       | Runs on the car: RF receive + motors/steering |
| Controller (remote/transmitter) | `controllerMain.c` | Runs on the remote: joystick + display + RF transmit |

Both targets pull in shared driver sources from `mylib/`, so `mylib/` must be on
the include path (`-Imylib`) and the required `mylib/*.c` files must be compiled
and linked alongside the chosen `main`.

## Prerequisites

Install the AVR toolchain if it is not already present:

```bash
# Debian/Ubuntu
sudo apt-get update && sudo apt-get install -y gcc-avr avr-libc avrdude

# macOS (Homebrew)
brew tap osx-cross/avr && brew install avr-gcc avrdude
```

Verify:

```bash
avr-gcc --version
avr-objcopy --version
avrdude -?
```

## Clock and I2C assumption

The firmware assumes a **16 MHz** CPU clock, so **always compile with
`-DF_CPU=16000000UL`**. This is not just a delay-timing convenience: the I2C
(TWI) driver hard-codes its bit-rate register for a 16 MHz clock. From
`mylib/i2c.c`:

```c
// Bit rate = F_CPU / (16 + 2*TWBR * Prescaler)
//  => TWBR = ((F_CPU / Bit rate) - 16) / (2*Prescaler)
//  => TWBR = (16e6 / 100e3 - 16) / 2 = 72 for 100 kHz with 16 MHz clock
TWBR = 72;
```

`TWBR = 72` yields a 100 kHz I2C bus **only at 16 MHz**. Running the MCU at a
different clock (or omitting/altering `F_CPU`) will produce an incorrect I2C
bit rate and break the PCA9685 motor driver and HT16K33 display.

## Which `mylib/` sources each target needs

The lists below come from the `#include` directives at the top of each `main`
plus the transitive includes inside `mylib/`. Compile exactly these sources for
each target (compiling the extras is harmless but unnecessary).

### `carMain.c` includes

```c
#include <avr/io.h>
#include "USARTE85.h"        // UART init
#include "ioE85.h"           // tiny_printf + read helpers
#include <avr/delay.h>
#include <avr/interrupt.h>
#include "i2c.h"
#include "txlib.h"
#include "nrf24l01Plus.h"
#include "rxlib.h"
#include "SteeringLib.h"
#include "motorlib.h"
```

Required sources:

```
mylib/USARTE85.c
mylib/ioE85.c
mylib/i2c.c
mylib/txlib.c
mylib/nrf24l01Plus.c
mylib/rxlib.c
mylib/SteeringLib.c
mylib/motorlib.c
```

### `controllerMain.c` includes

```c
#include <avr/io.h>
#include "USARTE85.h"        // UART init
#include "ioE85.h"           // tiny_printf + read helpers
#include <avr/delay.h>
#include <avr/interrupt.h>
#include "i2c.h"
#include "JoySticklib.h"
#include "displayLib.h"
#include "txlib.h"
#include <avr/sleep.h>
#include "nrf24l01Plus.h"
#include "rxlib.h"
```

Required sources:

```
mylib/USARTE85.c
mylib/ioE85.c
mylib/i2c.c
mylib/JoySticklib.c
mylib/displayLib.c
mylib/txlib.c
mylib/nrf24l01Plus.c
mylib/rxlib.c
```

Note the controller target does **not** need `SteeringLib.c` or `motorlib.c`
(those are car-only), and the car target does **not** need `JoySticklib.c` or
`displayLib.c` (those are controller-only).

## Compile flags

Use these common flags for every compile/link:

- `-mmcu=atmega328p` — target the ATmega328P.
- `-DF_CPU=16000000UL` — 16 MHz clock (required, see above).
- `-Os` — optimize for size (important on a 32 KB flash / 2 KB SRAM part).
- `-Imylib` — put `mylib/` on the include path so `"...h"` includes resolve.
- `-std=gnu99 -Wall` — recommended for warnings and C99 features.

## Build the car target (`carMain.c`)

Run from the repository root. This one-liner compiles + links directly to an ELF:

```bash
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os -std=gnu99 -Wall -Imylib \
  carMain.c \
  mylib/USARTE85.c mylib/ioE85.c mylib/i2c.c mylib/txlib.c \
  mylib/nrf24l01Plus.c mylib/rxlib.c mylib/SteeringLib.c mylib/motorlib.c \
  -o carMain.elf
```

Convert the ELF to Intel HEX:

```bash
avr-objcopy -O ihex -R .eeprom carMain.elf carMain.hex
```

(Optional) report memory usage:

```bash
avr-size --mcu=atmega328p -C carMain.elf
```

## Build the controller target (`controllerMain.c`)

```bash
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os -std=gnu99 -Wall -Imylib \
  controllerMain.c \
  mylib/USARTE85.c mylib/ioE85.c mylib/i2c.c mylib/JoySticklib.c \
  mylib/displayLib.c mylib/txlib.c mylib/nrf24l01Plus.c mylib/rxlib.c \
  -o controllerMain.elf

avr-objcopy -O ihex -R .eeprom controllerMain.elf controllerMain.hex
```

## Flash with avrdude

The ATmega328P on an Arduino Uno / Nano board ships with a serial bootloader, so
use the `arduino` programmer over the USB serial port. Pick the values that
match your board and OS:

- **Programmer (`-c`):** `arduino` (bootloader over USB serial). Use `-c
  arduino` for an Uno / older Nano. For a Nano with the newer bootloader, or if
  upload fails at 115200, try `-b 57600`.
- **Baud (`-b`):** `115200` for Uno / new-bootloader Nano; `57600` for
  old-bootloader Nano.
- **Port (`-P`):** the serial device the board enumerates as:
  - Linux: `/dev/ttyACM0` (Uno) or `/dev/ttyUSB0` (Nano/CH340/FTDI)
  - macOS: `/dev/cu.usbmodemXXXX` or `/dev/cu.usbserial-XXXX`
  - Windows: `COM3`, `COM4`, ...

Find the port:

```bash
ls /dev/ttyACM* /dev/ttyUSB*        # Linux
ls /dev/cu.*                        # macOS
```

Flash the car firmware:

```bash
avrdude -p atmega328p -c arduino -P /dev/ttyACM0 -b 115200 \
  -U flash:w:carMain.hex:i
```

Flash the controller firmware:

```bash
avrdude -p atmega328p -c arduino -P /dev/ttyUSB0 -b 115200 \
  -U flash:w:controllerMain.hex:i
```

The `:i` suffix tells avrdude the file is Intel HEX. To verify only (no write)
use `-U flash:v:<file>.hex:i`.

## Troubleshooting

- **`avrdude: stk500_recv(): programmer is not responding`** — wrong baud or
  port, or the board needs a reset. Try `-b 57600`, double-check `-P`, and
  ensure no serial monitor is holding the port open.
- **`undefined reference to ...` at link time** — a needed `mylib/*.c` source is
  missing from the compile command; cross-check against the source lists above.
- **`fatal error: <lib>.h: No such file or directory`** — `-Imylib` is missing
  or the command was not run from the repository root.
- **I2C peripherals misbehave (motors/display)** — confirm `-DF_CPU=16000000UL`
  and that the hardware actually runs at 16 MHz; `TWBR = 72` only gives 100 kHz
  at that clock.
