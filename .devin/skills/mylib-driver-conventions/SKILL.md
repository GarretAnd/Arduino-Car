---
name: mylib-driver-conventions
description: Conventions for writing or extending hardware-abstraction drivers in mylib/ of the Arduino-Car firmware (AVR C, direct register access). Use when adding a new mylib/ driver, editing an existing one (USARTE85.c, ioE85.c, i2c.c, nrf24l01Plus.c, txlib.c, rxlib.c, SteeringLib.c, motorlib.c, JoySticklib.c, displayLib.c), or wiring a driver into carMain.c / controllerMain.c.
---

# mylib/ driver conventions

This firmware is plain AVR C with no build system and no Arduino wrappers. Two
top-level targets, `carMain.c` (receiver: motors + steering) and
`controllerMain.c` (transmitter: joystick + display), orchestrate drivers that
live in `mylib/`. Follow the patterns below so a new driver looks like the
existing ones.

## File naming and placement

- One driver per peripheral or concern, placed directly in `mylib/` — no
  subdirectories.
- Source file: `mylib/<Name>.c`; its header is included as `"<Name>.h"` (same
  base name, e.g. `motorlib.c` -> `#include "motorlib.h"`,
  `SteeringLib.c` -> `"SteeringLib.h"`). Headers are resolved from the include
  path at compile time and are not tracked in this repo, so keep the base name
  identical to the source so the pairing stays obvious.
- Naming is inconsistent by history: lowercase (`motorlib.c`, `i2c.c`,
  `txlib.c`), CamelCase (`SteeringLib.c`, `JoySticklib.c`), and hardware-suffixed
  (`USARTE85.c`, `ioE85.c`, `nrf24l01Plus.c`). Prefer the lowercase
  `<thing>lib.c` form for new drivers, and always match the naming of the module
  you are extending.
- No `mylib/` file contains `main()`. Never add one.

## Forward-declare the public functions

Every function the driver exposes is forward-declared at the top of the `.c`
file, right after the includes and `#define`s, before the first definition. See
`mylib/SteeringLib.c`:

```c
#include <avr/io.h>
#include "ioE85.h"      	// tiny_printf as well as some reading

#define SERVO_MIN 24
#define SERVO_MAX 34
#define SERVO_MID 29

void initTimer0Servo(void);
void setPulseLength(uint16_t pulse);
void steer(uint16_t degree);
```

`mylib/txlib.c` and `mylib/displayLib.c` do the same. Internal helpers are
`static` (see the `static` buffers and `out()` / `outDgt()` helpers in
`mylib/ioE85.c`) and are not forward-declared publicly.

Init functions are named `init<Thing>` (`initI2C`, `initShield`,
`initTimer0Servo`, `ADC_Init`, `USART_Init`) and must be called from the main
file before use, not lazily from inside the driver.

## Keep the HAL boundary

- `mylib/` files touch hardware: registers, TWI transactions, SPI, ADC, timers.
- `carMain.c` / `controllerMain.c` only orchestrate: call `init*` routines, poll
  or handle interrupts, convert values, and call driver functions in a loop.
  Application policy (dead zones, direction decisions, sleep/wake) belongs in
  the main files.
- Drivers may build on lower-level drivers rather than reimplementing bus
  access: `motorlib.c` and `displayLib.c` drive their chips exclusively through
  `i2c.c`'s `i2cStart()` / `i2cSend()` / `i2cStop()`; `txlib.c` / `rxlib.c` sit
  on top of `nrf24l01Plus.c`. Never write TWI registers directly outside
  `i2c.c`.
- Interrupt handlers (`ISR(...)`) and the `volatile` flags they set live in the
  main files (e.g. `volatile uint8_t rf_interrupt` in both mains), not in
  `mylib/`.

## Shared headers to include

Include only what the driver needs, in this order (as in `mylib/motorlib.c`):

```c
#include <avr/io.h>                 // always, for register/bit definitions
#include "USARTE85.h"               // UART: USART_Init, transmitByte, receiveByte
#include "ioE85.h"                  // tiny_printf / printf and the input helpers
#include <avr/delay.h>              // _delay_us / _delay_ms when timing is needed
#include "i2c.h"                    // TWI: initI2C, i2cStart, i2cSend, i2cStop
#include "motorlib.h"               // this module's own header, last
```

Other AVR headers used where relevant: `<avr/interrupt.h>` (interrupt-driven
modules and the mains), `<avr/sleep.h>` (`controllerMain.c`). Use `printf` /
`tiny_printf` from `ioE85.h` for debug output — there is no other logging
mechanism — and keep it out of tight timing-critical paths.

## `#define`-based constants

- All magic numbers get an uppercase `SNAKE_CASE` `#define`; there are no `enum`s
  or `const` tables for addresses and limits.
- Device addresses are named `<CHIP>_ADDR`: `#define PCA9685_ADDR 0x60`
  (`motorlib.c`), `#define HT16K33_ADDR 0x71` (`displayLib.c`). I2C addresses are
  shifted at the call site: `i2cSend(PCA9685_ADDR << 1);`.
- Range/limit constants are prefixed by the subsystem: `SERVO_MIN`, `SERVO_MAX`,
  `SERVO_MID` in `SteeringLib.c`; register/status constants keep the datasheet
  name (`MODE1`, `TWSR_MASK`, `ADDRESS_ACK`).
- Prefer defining constants at the top of the file. `motorlib.c` defines some
  inside `initShield()`; that is legacy — do not copy it into new code.
- Motor/pin selectors used by the application are defined in the main file
  (`#define MOTOR1 0x26` in `carMain.c`) and passed into the driver.

## Direct-register style

- Access hardware through AVR register names and bit macros with shifts and
  bit-set/clear idioms:

```c
UCSR0B = (1<<RXEN0) | (1<<TXEN0);          // assign when configuring from scratch
TCCR0A |= ((1<<WGM01)|(1<<WGM00));         // |= to add bits
DDRD &= ~(1 << DDD7);                      // &= ~ to clear bits
DDRD |= (1<<DDD6);
OCR0A = value;
```

- Blocking, polled I/O is the norm; spin on the hardware flag rather than
  introducing timers or callbacks:

```c
while ( (UCSR0A & (1 << UDRE0)) == 0 ) {}  // USARTE85.c
while( !(TWCR & (1 << TWINT)) );           // i2c.c i2cWaitForComplete()
```

- Fixed-width types everywhere: `uint8_t`, `uint16_t`, `int16_t`. No `int`
  parameters for hardware values, no floating point.
- Comment the intent of a register write, and cite the datasheet field name or
  the source the code was adapted from (see the header comments of
  `mylib/i2c.c`, `mylib/USARTE85.c`, `mylib/ioE85.c`).
- Tabs for indentation, braces on the same line as the statement, matching the
  surrounding file.

## Reference implementations

| File | Use as reference for |
| --- | --- |
| `mylib/USARTE85.c` | minimal driver shape, polled blocking I/O, register config |
| `mylib/ioE85.c` | `static` internals, adapted third-party code with attribution |
| `mylib/i2c.c` | low-level bus driver everything else layers on |
| `mylib/SteeringLib.c` | forward declarations, `#define` limits, timer/PWM setup |
| `mylib/motorlib.c` | driving an I2C peripheral through `i2c.c`, include ordering |

## Checklist for a new driver

1. Create `mylib/<name>.c` (and keep a matching `<name>.h` with the public
    prototypes on the include path).
2. Includes: `<avr/io.h>` first, shared headers next, own header last.
3. `#define` every address/limit in uppercase at the top of the file.
4. Forward-declare public functions; mark helpers `static`.
5. Provide an `init<Thing>()` and call it from `carMain.c` /
    `controllerMain.c` — do not auto-initialize.
6. Touch hardware only via registers or an existing lower-level `mylib/` driver;
    keep application logic in the main file.
7. Wire it up in the relevant main with `#include "<name>.h"`.
