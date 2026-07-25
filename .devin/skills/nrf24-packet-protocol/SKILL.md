---
name: nrf24-packet-protocol
description: How to change the nRF24L01+ application packet format (assembleMessage/disAssembleMessage) and the TX/RX state machines without breaking controller↔car sync. Use when adding, removing, or resizing fields sent between controllerMain.c and carMain.c, or when radio messages arrive garbled or not at all.
---

# nRF24L01+ Packet Protocol

The controller (`controllerMain.c`) and the car (`carMain.c`) exchange one nRF24L01+
packet per loop iteration. The radio driver is `mylib/nrf24l01Plus.c`; the
application-level payload format lives in exactly two paired functions:

- `assembleMessage()` in `mylib/txlib.c` — packs values into `msg->data[]`, sets `msg->length`
- `disAssembleMessage()` in `mylib/rxlib.c` — unpacks `msg->data[]` back into variables

These two functions are the protocol. Nothing else validates the layout, so a
mismatch produces silently wrong values (wrong steering angle, wrong speed), not
an error.

## Current layout

| Byte(s)  | Field      | Notes                                        |
|----------|------------|----------------------------------------------|
| `data[0]`| `x`        | joystick X, downscaled to 8-bit              |
| `data[1]`| `y`        | joystick Y, downscaled to 8-bit              |
| `data[2..11]` | `other[10]` | 10-byte blob, currently the string `"Secret :)"` |

`msg->length = 12`. Hard maximum is **32 bytes** (`data[0]`..`data[31]`).

`tx()` downscales the 10-bit ADC joystick readings to 8 bits before packing:

```c
uint8_t xcoord8bit = xcoord/4;
uint8_t ycoord8bit = ycoord/4;
```

So the receiver sees roughly 0–255, not 0–1023. The car's thresholds in
`carMain.c` (e.g. `ycoord >= 145`, `ycoord <= 125`, and the `*32` / `*28` speed
multipliers) are calibrated against that 8-bit range. If you ever change the
downscaling — or send the full 16-bit value across two bytes — you must
re-calibrate those constants too.

## Rules for changing the packet

1. **Always edit `assembleMessage()` and `disAssembleMessage()` together, in the
   same commit.** They are a matched pair; one without the other breaks sync.
2. **Keep the byte layout byte-for-byte identical on both ends.** Same indices,
   same order, same field widths. If you insert a field in the middle, every
   later index shifts on both sides.
3. **Update `msg->length` in `assembleMessage()`** to the exact number of bytes
   written. `nRF24L01_transmit()` writes exactly `msg->length` bytes
   (`W_TX_PAYLOAD`), and the receiver reads the width the radio reports
   (`R_RX_PL_WID`) into `msg->length`. A too-small `length` truncates trailing
   fields; a too-large one sends garbage.
4. **Stay within 32 bytes.** Sum of all fields must be ≤ 32.
5. **Do not change the signatures without updating both callers.** The `tx()`
   and `rx()` helpers are duplicated in *both* `carMain.c` and
   `controllerMain.c`; a new parameter means four edit sites, not two.
6. **Keep the address string consistent.** `tx()` uses
   `uint8_t to_address[6] = "david";` and `rx()` uses
   `uint8_t address[6] = "david";` — exactly five characters plus the NUL
   terminator. If you change it, change it in all four places (both `tx()` and
   both `rx()`), or the receiver will never see a packet.
7. **Multi-byte values need an explicit byte order.** There is no serialization
   helper; split and recombine by hand and use the same convention on both ends,
   e.g. low byte first:

   ```c
   /* assembleMessage() */
   msg->data[0] = (uint8_t)(value & 0xFF);
   msg->data[1] = (uint8_t)(value >> 8);

   /* disAssembleMessage() */
   *value = (uint16_t)msg->data[0] | ((uint16_t)msg->data[1] << 8);
   ```

### Worked example: add a 1-byte status field

Append rather than insert, so existing indices don't move:

```c
/* mylib/txlib.c */
void assembleMessage(nRF24L01Message *msg, uint8_t x, uint8_t y,
                     uint8_t *other, uint8_t status) {
    msg->data[0] = x;
    msg->data[1] = y;
    for (uint8_t i=0; i<10; i++) {
        msg->data[i+2] = other[i];
    }
    msg->data[12] = status;
    msg->length = 13;          /* was 12 */
}

/* mylib/rxlib.c */
void disAssembleMessage(nRF24L01Message *msg, uint8_t *x, uint8_t *y,
                        uint8_t *other, uint8_t *status) {
    *x = msg->data[0];
    *y = msg->data[1];
    for (uint8_t i=0; i<10; i++) {
        other[i] = msg->data[i+2];
    }
    *status = msg->data[12];
}
```

Then update the prototypes (declared at the top of `txlib.c` / `rxlib.c`) and
the call sites inside `tx()` and `rx()` in **both** `carMain.c` and
`controllerMain.c`.

## TX flow (`tx()` in carMain.c / controllerMain.c)

`SEND` → `WAIT` → `CHECK` → `NEW` state machine, driven by the
`volatile uint8_t rf_interrupt` flag:

1. **SEND** — `assembleMessage(&msg, ...)` has already filled the payload;
   `nRF24L01_transmit(rf, to_address, &msg)` loads the TX FIFO and pulses CE.
2. **WAIT** — spin until the `INT0` ISR sets `rf_interrupt`, then clear it
   (`rf_interrupt = 0`) and advance. The ISR fires on TX done *or* max-retries
   timeout, so an interrupt does not mean success.
3. **CHECK** — `nRF24L01_transmit_success(rf)` returns `0` on ACK received;
   anything else means the packet failed, in which case call
   `nRF24L01_flush_transmit_message(rf)` before retrying.
4. **NEW** — done, ready for the next message.

Interrupts must be enabled (`sei()`) while waiting, or `WAIT` spins forever.
`setup_rf()` configures the falling-edge `INT0` source (`EICRA`/`EIMSK`).

## RX flow (`rx()` in carMain.c / controllerMain.c)

1. `nRF24L01_listen(rf, 0, address)` — put the chip into RX mode on pipe 0 with
   the shared address.
2. Wait for `rf_interrupt`, clear it, then confirm with
   `nRF24L01_data_received(rf)`.
3. `nRF24L01_read_received_data(rf, &msg)` — reads the dynamic payload width
   into `msg->length` and copies that many bytes into `msg->data`.
4. `disAssembleMessage(&msg, &xvalue, &yvalue, other)` — unpack, then copy into
   the caller's `returnVal[]` array.

`rx()` polls up to 31 iterations (`counter <= 30`) and returns whether or not a
packet arrived, so callers may see stale `returnVal[]` contents. If you need to
distinguish "no packet" from "packet with zeros", add an explicit
received/valid flag rather than inferring it from the values.

## Debugging checklist

When messages stop working after a change:

- Does `msg->length` in `assembleMessage()` equal the highest index written + 1?
- Do the indices in `disAssembleMessage()` match `assembleMessage()` exactly?
- Is the address string identical (and 5 chars) in all `tx()`/`rx()` copies?
- Are `sei()` calls still in place, and is `rf_interrupt` still `volatile`?
- Is `nRF24L01_transmit_success()` returning non-zero (no ACK)? Then the peer
  isn't listening on that address — a protocol/config problem, not a layout one.
- Values in range but nonsensical? Suspect the `/4` downscaling and the
  `carMain.c` threshold constants, not the packing.
