---
name: register-interrupt-conventions
description: >-
  Conventions for direct ATmega328P register manipulation and interrupt
  handling in the Arduino-Car firmware. Use whenever adding or modifying
  hardware setup, ISRs, timers/PWM, ADC, external/pin-change interrupts, or
  sleep/power-save code so changes stay consistent with the codebase's
  no-Arduino-libraries, bare-register style.
---

# Register & Interrupt Conventions

This project deliberately avoids the Arduino libraries (`digitalWrite`,
`analogRead`, `attachInterrupt`, `Servo`, etc.) and drives the ATmega328P by
writing hardware registers directly through AVR-libc (`<avr/io.h>`,
`<avr/interrupt.h>`, `<avr/sleep.h>`). Follow these conventions when touching
any hardware-facing code.

## Core rules

1. **Manipulate registers directly with bit operations — never Arduino
   abstractions.**
   - Set bits: `REG |= (1<<BIT);`  (e.g. `EIMSK |= (1<<INT0)`)
   - Clear bits: `REG &= ~(1<<BIT);`  (e.g. `SMCR &= ~(0x01)`)
   - Toggle bits: `REG ^= (1<<BIT);`  (e.g. `ADMUX ^= (1<<MUX0)`)
   - Use the AVR bit-name macros (`REFS0`, `ADEN`, `WGM01`, `ISC01`, `PCIE2`,
     `DDD6`, ...) with `(1<<BIT)` or `_BV(BIT)`. Do not hand-compute bit
     positions.
   - When a whole register is being set at once, an explicit literal is fine
     and matches existing style (e.g. `SMCR = 0b00000110;`).

2. **Mark every variable shared between an ISR and `main` as `volatile`.**
   - Existing flags: `volatile uint8_t rf_interrupt` and
     `volatile int buttonPress`.
   - Any new ISR-to-main flag/state must be declared `volatile`, otherwise the
     compiler may optimize away reads in the main loop.

3. **Keep ISR bodies minimal.** An ISR should do the least work possible —
   typically just set a `volatile` flag (and, where needed, clear a hardware
   bit). Do the real work in the main loop and clear the flag there.
   - `ISR(INT0_vect)` only sets `rf_interrupt = true;`. The main-loop state
     machines (`tx`/`rx`) test `rf_interrupt`, then clear it with
     `rf_interrupt = 0;`.
   - `ISR(PCINT2_vect)` clears the sleep-enable bit (`SMCR &= ~(0x01)`) and
     toggles `buttonPress` — no printing, no blocking calls, no long logic.

4. **Enable/disable global interrupts explicitly** with `sei()` / `cli()`
   around the sections that require them (see the `sei()`/`cli()` pair that
   brackets the main loop in `controllerMain.c` / `carMain.c`).

5. **Reference the ATmega328P datasheet section numbers in comments** where the
   existing code already does, so register choices stay traceable. Example:
   the sleep configuration comment cites `Power Save Mode (7.2)`. Match this
   convention when documenting non-obvious register writes; preserve existing
   references such as the `PCIE2` "notes from 1/27" comment.

## Subsystem → register map

Use this as the map of where each subsystem is configured. When changing a
subsystem, edit it in the location listed and keep the same direct-register
style.

| Subsystem | Purpose | Key registers | Configured in |
|-----------|---------|---------------|---------------|
| Timer0 (Fast PWM) | Steering servo pulse | `TCCR0A` (`COM0A1`, `WGM01`, `WGM00`), `TCCR0B` (`CS02`, `CS00`), `OCR0A`, `ICR1`, `DDRD` (`DDD6`) | `initTimer0Servo` / `setPulseLength` in `mylib/SteeringLib.c` |
| ADC | Joystick analog read (A0/A1) | `ADMUX` (`REFS0`, `MUX0`), `ADCSRA` (`ADEN`, `ADPS0..2`, `ADSC`), `ADC` | `ADC_Init` / `gitADCValueC` in `mylib/JoySticklib.c` (invoked from `controllerMain.c`) |
| INT0 (external interrupt) | nRF24L01 radio IRQ on falling edge of PD2 | `EICRA` (`ISC01`), `EIMSK` (`INT0`) + `ISR(INT0_vect)` | `setup_rf` in `carMain.c` and `controllerMain.c` |
| PCINT2 (pin-change interrupt) | Button on PD7 | `PCICR` (`PCIE2`), `PCMSK2` (`PD7`) + `ISR(PCINT2_vect)` | `initPinChangeInterrupt` in `carMain.c` and `controllerMain.c` |
| Sleep / power-save | MCU low-power state | `SMCR` (mode bits + `SE` sleep-enable bit `0x01`), `sleep_cpu()` | `SleepModeInit` in `carMain.c` and `controllerMain.c` |

### Notes on shared conventions
- ISR vectors and their setup live together per subsystem (e.g. `INT0`
  masking in `setup_rf`, the vector `ISR(INT0_vect)` nearby). Keep new
  interrupts organized the same way.
- The sleep-enable bit (`SE`, bit 0 of `SMCR`) is set with `SMCR |= 0x01;`
  before `sleep_cpu()` and cleared with `SMCR &= ~(0x01);` on wake. Preserve
  this set-before-sleep / clear-on-wake pattern.
- `rf_interrupt` is defined in both `carMain.c` and `controllerMain.c`;
  `buttonPress` is used on the controller side. Keep such flags `volatile` and
  reset them in the main loop rather than inside the ISR where possible.
