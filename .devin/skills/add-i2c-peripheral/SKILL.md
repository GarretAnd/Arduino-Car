---
name: add-i2c-peripheral
description: Add a new I2C device driver to mylib/ using the project's hand-rolled TWI driver (i2c.c). Use when wiring up a new I2C chip (sensor, display, PWM/motor driver, EEPROM) to the ATmega328P firmware.
---

# Add an I2C peripheral driver

## The bus layer

All I2C traffic goes through the hand-rolled TWI driver in `mylib/i2c.c`:

| Function | Purpose |
| --- | --- |
| `initI2C()` | Sets `TWBR = 72` (100 kHz @ 16 MHz) and enables TWI/ACK. Call **once** during setup. |
| `i2cStart()` | Master START, blocks until complete. |
| `i2cStop()` | Master STOP (does not block). |
| `i2cSend(uint8_t)` | Writes one byte, blocks until complete. |
| `i2cReadAck()` | Reads one byte and ACKs (more bytes follow). |
| `i2cReadNoAck()` | Reads the final byte and NACKs. |
| `i2cWaitForComplete()` | Polls `TWINT`; already called inside the helpers above. |

There is no bus mutex or interrupt handling — every transaction is blocking and
must be a complete `i2cStart()` … `i2cStop()` sequence before another device is
addressed.

## Steps

1. **Create `mylib/<device>.c` and `mylib/<device>.h`.** Follow the existing flat
   layout: no build system, sources are compiled directly from `mylib/`.
2. **Include the bus header:** `#include "i2c.h"` (plus `<avr/io.h>`,
   `<avr/delay.h>` if you need delays, and your own `<device>.h`).
3. **Define the 7-bit address** near the top of the `.c` file, matching the
   existing style:
   ```c
   #define MYDEVICE_ADDR 0x68   // 7-bit I2C address (shift left 1 bit before sending)
   ```
4. **Always transmit the address shifted left by one:** `i2cSend(MYDEVICE_ADDR << 1)`
   for a write, `i2cSend((MYDEVICE_ADDR << 1) | 1)` for a read. The bus layer does
   **not** do this shift for you — forgetting it is the most common bug.
5. **Wrap every register write** in a start/stop pair.
6. **Expose an `init<Device>()`** that performs the chip's power-up/config
   register writes, and declare it in the header. It must be called after
   `initI2C()`.
7. **Declare the public API in `<device>.h`** and `#include` it from
   `carMain.c` or `controllerMain.c` as appropriate.
8. **Call `initI2C()` exactly once** in the main's setup (see `controllerMain.c`),
   before any device init. Do not call it per-driver unless the driver owns setup
   the way `initShield()` in `motorlib.c` does.

## Write pattern

```c
#include "i2c.h"
#include "mydevice.h"

#define MYDEVICE_ADDR 0x68   // shift left 1 bit before sending
#define MYDEVICE_CONFIG 0x00

void initMyDevice(void) {
    i2cStart();
    i2cSend(MYDEVICE_ADDR << 1);   // SLA+W
    i2cSend(MYDEVICE_CONFIG);      // register pointer
    i2cSend(0b00100001);           // register value
    i2cStop();
}
```

Multi-byte writes to auto-incrementing registers just keep calling `i2cSend()`
before the `i2cStop()` — see `motorRun()` in `mylib/motorlib.c`, which streams
the PCA9685 on/off PWM words in one transaction.

## Read pattern

Write the register pointer, repeat START with the read bit set, then ACK every
byte except the last:

```c
uint16_t readMyDevice(void) {
    uint8_t hi, lo;

    i2cStart();
    i2cSend(MYDEVICE_ADDR << 1);        // SLA+W
    i2cSend(MYDEVICE_DATA_REG);

    i2cStart();                          // repeated START
    i2cSend((MYDEVICE_ADDR << 1) | 1);   // SLA+R
    hi = i2cReadAck();                   // more bytes to come
    lo = i2cReadNoAck();                 // last byte: NACK
    i2cStop();

    return ((uint16_t)hi << 8) | lo;
}
```

## Reference drivers

- `mylib/displayLib.c` — HT16K33 7-segment display. `#define HT16K33_ADDR 0x71`;
  `counterDisplay()` issues a series of short `i2cStart()` / `i2cSend(HT16K33_ADDR << 1)`
  / command / `i2cStop()` transactions (oscillator on, blink, dimming) and then a
  single longer transaction that streams the digit bitmaps into display RAM.
  Good template for a **command/display-RAM** device.
- `mylib/motorlib.c` — Adafruit PCA9685 motor shield. `#define PCA9685_ADDR 0x60`;
  `initShield()` calls `initI2C()` then writes `MODE1` with auto-increment and the
  oscillator enabled, with a `_delay_us(500)` for the oscillator to settle.
  `motorRun()` / `motordirection()` then stream PWM registers. Good template for a
  **register-map** device that needs a configured MODE register.

## Gotchas

- The address shift is per-transaction; there is no helper that hides it.
- `i2cStop()` does not wait for completion — insert `_delay_us()` if the datasheet
  requires settle time (as `initShield()` does).
- Everything is blocking; do not call these helpers from an ISR.
- Header files in `mylib/` are minimal declaration-only files; keep `#define`s for
  registers in the `.c` unless another translation unit needs them.
