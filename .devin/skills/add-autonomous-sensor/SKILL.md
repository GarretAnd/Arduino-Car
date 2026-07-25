---
name: add-autonomous-sensor
description: Integrate a new sensor (ultrasonic, IR, etc.) into carMain.c so the car can drive autonomously, reusing the existing speed/direction/steering conventions. Use when adding obstacle detection, line following, or any autonomous behavior to the Arduino car.
---

# Add an autonomous sensor to the car

The car firmware (`carMain.c`) is a remote-control loop: it receives joystick
x/y over the nRF24L01+, maps y to a speed and a direction code, and drives the
motors and the steering servo. Adding autonomy means producing the *same*
`speed` / `direction` / `degree` values from sensor readings instead of (or in
addition to) the radio packet.

## Existing conventions you must reuse

| Value | Source today | Range / meaning |
| --- | --- | --- |
| `speed` (`ycoord`) | joystick y, remapped | `500` = minimum before motors stall, `4000` = max, `0` only when stopped |
| `direction` | joystick y vs dead zone `125..145` | `0` = forward, `1` = reverse, `2` = stop |
| `degree` | joystick x, raw | `0..255`, scaled in `steer()` to `SERVO_MIN`(24)..`SERVO_MAX`(34); `SERVO_MID` 29 is straight |

Relevant code:

- `carMain.c` — `main()` init block and the `while (1)` loop.
- `mylib/motorlib.c` — `initShield()`, `motorRun(speed, motor, cmd)`,
  `motordirection(cmd)`; motors are addressed as `MOTOR1 0x26` and `MOTOR2 0x0E`.
- `mylib/SteeringLib.c` — `steer(degree)`, `initTimer0Servo()`, `setPulseLength()`
  (Timer0 fast PWM on PD6).
- `controllerMain.c` — `buttonPress` flag + `PCINT2_vect` / `initPinChangeInterrupt()`
  pattern for a mode button.

## Steps

### 1. Write the sensor driver in `mylib/`

Add `mylib/<sensor>lib.c` following the style of the other libs (direct register
access, no Arduino wrappers, prototypes at the top of the `.c` since most libs
here ship without headers — if you add a header, match `motorlib.h`'s include
style in `carMain.c`).

Expose two functions:

```c
void initSensor(void);          /* configure pins/timer/ADC for the sensor */
uint16_t readSensor(void);      /* blocking read, returns distance in cm (or ADC counts for IR) */
```

- **Ultrasonic (HC-SR04):** drive TRIG high for 10 us, time the ECHO pulse with
  a timer or a polled counter, convert with `cm = us / 58`. Do **not** use
  Timer0 — it is owned by the servo (`initTimer0Servo`). Prefer Timer1, which is
  free on the car (`ICR1` is written but Timer1 is not started).
- **IR / analog:** reuse the ADC pattern from `mylib/JoySticklib.c` (`ADC_Init()`
  plus channel toggling) and pick a channel the joystick does not use.
- Always return a sane fallback (e.g. a large distance) on timeout so a dead
  sensor does not latch the car at full speed.

### 2. Initialize it in `main()`

In `carMain.c`, add the init call next to the existing ones, before the
`while (1)` loop:

```c
int main(void) {
    initShield();          /* USART + I2C + PCA9685 */
    initTimer0Servo();     /* steering PWM */
    initSensor();          /* <-- new sensor */

    nRF24L01 *rf = setup_rf();
    ...
```

If you use a mode button, also copy the button setup from `controllerMain.c`:

```c
    PORTD |= (1 << PORTD7);
    DDRD  &= ~(1 << DDD7);
    initPinChangeInterrupt();     /* toggles buttonPress in ISR(PCINT2_vect) */
```

and declare `volatile int buttonPress = 0;` at file scope in `carMain.c`
(`controllerMain.c:21` does the same).

### 3. Read the sensor inside the main loop

Read once per iteration, right after the RF receive, so both inputs are fresh:

```c
    while (1) {
        sei();

        recievedData = rx(returnVal, rf);
        xcoord = returnVal[0];
        ycoord = returnVal[1];

        uint16_t distance = readSensor();
```

Keep the read short — the loop already spends ~20 ms in `_delay_ms()` calls plus
the RF turnaround, so a blocking read longer than a few ms will make the car
sluggish to respond.

### 4. Translate readings into `speed` / `direction` / `degree`

Produce exactly the same value shapes the joystick path produces. Example
obstacle-avoidance mapping:

```c
    uint16_t speed;
    uint8_t  direction;
    uint16_t degree;

    if (distance < 15) {              /* too close: back away */
        direction = 1;
        speed     = 1500;
        degree    = 255;              /* full lock one way while reversing */
    }
    else if (distance < 40) {         /* slow down proportionally */
        direction = 0;
        speed     = 500 + (((distance - 15) * 3500) / 25);   /* 500..4000 */
        degree    = 200;              /* steer away from the obstacle */
    }
    else {                            /* clear ahead */
        direction = 0;
        speed     = 4000;
        degree    = 128;              /* ~SERVO_MID, straight */
    }
```

Rules to respect:

- Never emit a non-zero `speed` below `500`; the motors stall and just buzz.
  Clamp: `if (speed < 500) speed = 500; if (speed > 4000) speed = 4000;`
- Use `speed = 0` **only** with `direction = 2` (stop), mirroring the dead-zone
  branch in `carMain.c`.
- Do the mapping linearly from your sensor's usable range onto `0..3500` and
  then add `500`, exactly like the joystick multipliers (`* 32` forward,
  `* 28` reverse) do.
- `degree` is `0..255`; `steer()` clamps to `SERVO_MIN..SERVO_MAX` internally,
  but feed it the 8-bit scale so the conversion math stays meaningful. Give the
  autonomous path its own dead band around `SERVO_MID` (~120..136) to avoid
  servo chatter, the same way the y-axis has `125..145`.

### 5. Drive the actuators through the existing calls

Unchanged from the RC path — only the source of the values differs:

```c
        motorrun(speed, MOTOR1, direction);
        motorrun(speed, MOTOR2, direction);
        steer(degree);
```

Both motors must always get the same `speed`/`direction`; `motordirection()`
writes both channel pairs per call.

### 6. Keep RC and autonomous modes switchable

Do not delete the joystick path. Gate the two modes on `buttonPress`, which the
pin-change ISR already toggles:

```c
        if (buttonPress == 1) {
            /* autonomous: speed/direction/degree from readSensor() */
        } else {
            /* remote control: existing ycoord/xcoord mapping */
        }

        motorrun(speed, MOTOR1, direction);
        motorrun(speed, MOTOR2, direction);
        steer(degree);
```

Note that the current loop unconditionally sets `buttonPress = 1;` at the bottom
of the `while (1)` body — remove or rework that line if you use the flag as a
mode latch, otherwise the mode resets every iteration. Prefer refactoring the
two mappings into helpers (`rcControl(returnVal, &speed, &direction, &degree)`
and `autoControl(distance, &speed, &direction, &degree)`) so both modes share
one actuator block.

## Verification

- Build with the same avr-gcc invocation used for the other targets, including
  the new `mylib/<sensor>lib.c` and `-I mylib`.
- With the wheels off the ground, print `distance`, `speed`, `direction`, and
  `degree` each loop via the existing `printf` (USART) and sanity-check the
  ranges before powering the motors.
- Confirm the button still switches back to RC and that a disconnected sensor
  results in `direction = 2` (stop), not runaway.
