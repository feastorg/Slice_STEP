---
title: "Testing"
description: "First power-up and results."
---

# Testing

The board is not built, so nothing has been measured. If a step fails, switch off, do what it says, and
repeat it before you go on.

- **Sketch:** `firmware/STEP.ino`. It exists, but it has not run on a board. It does not drive the status
  LED, so D1 stays dark.
- **You need** two bench supplies, 12 V and 3 A, with current limits and output switches: **A** for the bus
  side, **B** for J6. Their minus terminals must not be joined: with both off and nothing connected, minus
  to minus reads open. A meter; an oscilloscope; a thermometer; the four driver carriers, their pins
  soldered on; jumper wires with pins, for the socket holes; a shunt for J5; 1 kΩ on two clip leads with a
  switch, the **stop lead**; two 47 Ω, 5 W or more; a 3 A fuse in B's plus lead; a clamp; and a bipolar
  stepper motor for 1 A per phase or more, four wires. Step 17 needs a Loaf with its e-stop chain, which
  takes its own 5 V: a Pi, or a third output at 5.0 V, limit 20 mA.
- **What can hurt:** when the stop is **released**, the motors take holding current at once, before any
  command. They must not turn until one comes. **The exception: if the 12 V goes and comes back with USB in,
  a motor that was running turns again without a command,** as the sketch ran on. Send `OFF` or open the
  stop lead before you switch A on again. Clamp the motor, put nothing on its shaft, and keep fingers, hair
  and sleeves away. Reversed polarity at J1 or J6 can destroy the carriers and burst C11 to C14: D7 protects
  only the 5 V supply. Take rings off, and wear safety glasses. The 47 Ω, the A4988 chips and the motor get
  hot enough to burn.
- **Never plug or unplug a carrier, a motor or J6 with the power on.** Each can destroy a carrier.
- **"Switch on"** means: the stop lead open, B, then A, then USB. **"Switch off"** means: `OFF`, open the
  stop lead, B off, USB out, A off, and wait until J5's middle pin reads under 1 V. With the shunt at
  CUSTOM, clip one 47 Ω across J6's wires at the supply's end, B off, until it does. Take it off again.
- **If something smokes, gets hot, or a motor does not stop: first the supply that J5 selects** (12V: A,
  CUSTOM: B), at its output switch, then the other, then USB.
- **Where to clip.** Ground is J1 pins 1, 5 and 10 and J6's "-": oscilloscope ground only there. "+5V" is
  the Nano socket's 5V hole: on the terminals' side, 4th from the end away from "USB". The 2nd hole there is
  GND. With the Nano in, "+5V" is one end of C5, beside the Nano's corner away from "USB": the end toward
  J1. Its other end is GND.

## Before power

1. **Look.** Lay the board on something that does not conduct. Nano and carriers are out, and J5 has no
   shunt.
   - Every solder jumper is open: MS1 to MS3 of each driver on the back, and "OPEN IN LOAF" on the front,
     which stays open.
   - C11 to C14, one beside each socket: the black mark is the minus, and points toward the board's USB end
     on all four. Turned round, one can burst.
   - The terminals' wire openings face the edge. The carriers' sockets stand upright, so that a carrier fits
     without force.
2. **Measure,** meter on ohms. A climbing reading can take a minute.

   | Red lead | Black lead | Good | If not |
   | --- | --- | --- | --- |
   | J1 pin 2 (12V) | J1 pin 1 (GND) | climbs above 10 kΩ | near 0: a short near J1 or C8 |
   | the banded end of D7 (back) | GND | climbs above 10 kΩ | near 0: a short near U1 or C1 |
   | +5V | GND | climbs above 1 kΩ | near 0: a short near U1, C9 or D1 |
   | U1 pin 1 (back, at `*`), on the pin itself | +5V | under 1 Ω | open: solder it. Without it +5V follows the 12 V and destroys the Nano and the carriers |
   | J5 OUT (the middle pin) | GND | climbs above 10 kΩ | near 0: a short at C11 to C14 or at a socket |
   | J6 "+" | GND | climbs above 10 kΩ | near 0: a short at C10 or J6 |
   | J5 OUT | J5 12V, then J5 CUSTOM | not near 0 | a solder bridge at J5 |
   | each pin of J3 and J4 | GND, and the pin beside it | open | a solder bridge at a socket or terminal |

## First power

3. **The bus side.** J5 without a shunt, nothing fitted. A: minus to J1 pin 1 ("GND", the end toward the
   board's title), plus to J1 pin 2 ("12V"), **limit 0.1 A**. Check the polarity at the wire ends with the
   meter first. Pin 3, beside the plus, is the bus clock: 12 V must not touch it. Set 6 V and switch A on:
   +5V stays near 0 V. Raise it slowly to 12 V: +5V comes at 7.2 to 8.1 V and reads 4.9 to 5.1 V, and under
   0.02 A flows. Lower it: +5V goes at 6.0 to 7.4 V.
   - +5V above 5.2 V: A off at once, then check U1's pin 1. A at its limit: back to step 2.
   - +5V missing, or at other voltages: check D7 (its band points to C1), R19, R20, U1 and L1.
4. **The sockets, before any carrier.** Switch off. Shunt on J5 from OUT to 12V, the pair away from
   "CUSTOM". A at 12 V, switch on. In each of the four sockets, against its GND hole at the corner marked
   "GND": the "VM" corner reads 12 V, the hole beside that GND hole in the same row (VDD) 4.9 to 5.1 V, and
   the 5th and 6th holes of the other row, counted from the hole across from "VM", about 5 V.
   - 12 V anywhere but at VM: switch off, look for bridges, and fit no carrier.
5. **The hardware stop, without the Nano.** Read the hole across from "VM" (enable, HIGH = off) in each
   socket: about 5 V with nothing on J1 pin 6. Switch off, clip the stop lead, open, from the Nano socket's
   5V hole to J1 pin 6 ("ESTOP"), and switch on: still 5 V. Close it: under 0.2 V. Open it: 5 V again.
   - Not near 0 V with it closed: J1 pin 6 should read about 4.9 V; then check U2 and Q1. Not 5 V with it
     open: the stop does not work. Check R6, Q1 and U2, and fit no carrier.
6. **J6.** Switch off. B: minus to J6 "-" first, then plus to "+", 12 V, limit 0.1 A, polarity checked at
   the wire ends. Move the shunt to OUT and CUSTOM. B on, A off: each "VM" corner reads 12 V, and J1 pin 2
   stays under 1 V. If not: switch off, and check the shunt and J5. Switch off, take B off, and put the
   shunt back to 12V.
7. **The analog inputs.** The sketch does not read them, so the meter does. A on. B at 3.0 V, limit 20 mA:
   minus to J6 "-", plus to J2's marks 1 to 4 in turn. The Nano socket's holes A0 to A3 (the terminals'
   side, 12th, 11th, 10th and 9th) read 2.9 to 3.0 V, only one at a time. If not: check that input's 1 kΩ
   and zener. Then switch off and take B off.

## USB and 12 V together

8. Load the sketch with the Nano on the desk: `pio run -t upload` in `firmware/`. The monitor at 115200
   shows `STEP ready.` J5 without a shunt, no carriers, no stop lead. Fit the Nano, its USB socket over the
   word "USB". A off, **both of its wires off at the supply, still in J1**, USB in: +5V reads 4.3 to 4.9 V
   (calculated). If it is outside 4 to 5.3 V: USB out, back to step 2.
   - **USB stays off the bus.** USB out. Clip the stop lead, closed, between the free ends of A's two wires:
     it carries D7's own leakage. USB in, at room temperature: plus to minus reads under 0.5 V. Without the
     lead it can read more, and that is no fault.
   - About 4 V with the lead on: D7 is shorted or bridged. Replace it before the board goes into a Loaf. In
     between: D7 is warm, or leaks too much. Let it cool, and measure again.
   - USB out, the stop lead off, A's wires back on the supply, polarity checked. A's limit 0.5 A, USB in.
9. Oscilloscope on +5V, single shot, trigger at 5.3 V. Switch A on with USB in: the peak stays under 5.5 V,
   and +5V then reads 4.9 to 5.1 V. This once: normally the 12 V comes first. Switch A off, wait 10 s, and
   repeat with the trigger halfway between the two readings of +5V: it must fire, or the first result proves
   nothing. Above 5.5 V: check R19 and R20, and until then never have USB and 12 V on together.

## Functions

End each line with LF. The sketch repeats a command's numbers back.

10. **One carrier, its current limit.** On the desk, meter on ohms: from the circled via on the carrier's
    back (VREF) to the trimmer's metal top reads near 0 Ω. If not: do not use the top.
    - Switch off, **J5 without a shunt**, so no 12 V reaches the carrier. Fit it in DRIVER 1, **its VMOT pin
      at "VM" and its DIR pin at "DIR"**. Turned round it also fits, and 12 V then destroys it. Nothing on
      J3, no stop lead.
    - Switch on. Set **0.27 V** on the trimmer's top against GND, with a plastic screwdriver if you have
      one: the limit for 0.5 A (8 × 0.5 A × 0.068 Ω, Pololu #1182 since 2017; older ones have green 0.050 Ω
      resistors: 0.20 V). In full step, as here, each coil gets about 70 % of it, 0.35 A. No voltage there,
      or it does not follow the trimmer: switch off, and look at the carrier's direction.
    - Switch off, shunt to 12V, A's limit 0.2 A, switch on: A shows at most 0.03 A more than without the
      carrier. A at its limit: switch off at once.
    - Once, with this carrier in and the shunt at 12V: switch off, and repeat step 8's test with the stop
      lead between A's two wires: under 0.5 V again. More: the carrier passes the 5 V on to its motor
      supply. Then put everything back.
11. **Resistors instead of a motor.** Switch off. One 47 Ω from J3's Motor 1 "1A" to "1B", the other from
    "2A" to "2B". A's limit 0.8 A. Clip the stop lead, open, from the Nano's 5V pin to J1 pin 6: RESET and
    A7 beside 5V do no harm, GND is two pins away. Meter on 1A and 1B.
    - Switch on: 0 V. Close the stop lead: 11.5 to 12 V, plus or minus, on both pairs, and A shows about 0.5
      A more, **without any command**. That is the holding current. Open it: 0 V at once.
    - Voltage with the lead open: the stop does not work. Go no further. 0 V with it closed: read the
      carrier's EN pin, then RST, then VREF.
12. **Steps.** Stop lead closed. `0,1,1000,50,1` sets motor 1 to one step per second, then `1,8` runs it:
    the voltage from 1A to 1B changes sign every two seconds, and so does 2A to 2B, one second later or
    earlier. `OFF` answers `OK: off`, and the last voltage stays: `OFF` stops the steps, not the current.
    - No change: check the Nano's D6 (motor 2: D7, 3: D9, 4: D11) and the socket's 7th hole on that side.
13. **The stop, with the sketch.** While it runs, open the stop lead: 0 V, and `ERR: ESTOP, motors stopped`.
    Close it: **the holding voltage comes back by itself, but it does not change sign** until a new `1,8`.
    If it steps by itself: open the lead, and do not use this sketch.
14. **The other three.** Switch off. The same carrier, or the next with its limit set as in step 10, in
    DRIVER 2, 3 and 4, and the resistors on Motor 2, 3 and 4. Repeat 11 and 12 for each, with `0,2,...`,
    `0,3,...` and `0,4,...`, and `1,4`, `1,2` and `1,1`. The others must not step. Then switch off and take
    the resistors off.

## A motor

15. Switch off, all four carriers in, each set as in step 10. Find the motor's two coils with the meter:
    each pair reads a few ohms, and from one pair to the other it is open. One coil to 1A and 1B, the other
    to 2A and 2B, of Motor 1. No strand touches another pin. A's limit 1.5 A.
    - Switch on, close the stop lead: the motor may twitch once, then holds. Its shaft resists your fingers.
    - `0,1,400,200,100`, then `2,8,200,0,0,0`: 200 steps, one turn of a 1.8° motor. `2,8,0,0,0,0`: back to
      the mark. `1,8`: it turns at half a turn per second, and `OFF` stops it.
    - It hums or shakes: one coil is split between the pairs. Switch off, and measure again. It stays dead:
      a lead touches ground, and the carrier has latched off. Switch off, USB too, and find it.
16. **Stop the motor.** `1,8`, then open the stop lead: it stops, and the shaft turns freely. A vertical
    axis would drop here. Close it: it holds, and does not turn until a new `1,8`. Run it, and take USB out:
    it goes on, as A feeds the Nano. A off: it stops. A on: it holds, and does not turn. If it turns by
    itself in any of these: A off, and do not use this sketch.
    - The exception: USB in, `1,8`, A off: it stops, but the sketch runs on. A on: **it turns again without
      a command.** `OFF`. Once more, with `OFF` sent while A is off: A on, and it only holds.
17. **On a Loaf** with its
    [e-stop](https://github.com/feastorg/Loaf_x004/blob/main/docs/controller-wiring/index.md#e-stop) wired
    and no other Slice in it. Switch off, and take A's wires and the stop lead off. "OPEN IN LOAF" is open.
    Shunt to CUSTOM, B on J6 as in step 6 with limit 1.5 A, its minus nowhere else: joined to the Loaf's,
    the bus ground carries motor current. Seat the Slice with the Loaf off and its stop pressed. B on, Loaf
    on: the shaft is free. Release the stop: it holds, and does not turn. USB in, `1,8`, press the stop:
    free. Release it: it holds only. If it holds with the stop pressed: B off, and look at "OPEN IN LOAF".
    In both cases `OFF`, press the stop, B off, USB out, Loaf off.

## At its limits

18. **The limit for 1 A.** Back on the bench as in step 15, no heatsinks. Before the motor is connected, set
    all four trimmers to 0.54 V (0.40 V on the older carriers with green resistors), J5 without a shunt, as
    in step 10. In full step, as here, each coil gets about 0.7 A of it. Then shunt to 12V, A's limit 3 A,
    the motor on Motor 1. `0,1,400,200,100`, `1,8`, 30 minutes, then `OFF` and 30 minutes holding. Stay
    beside it. Read the A4988 chip and the motor after 5, 15 and 30 minutes. **Open the stop lead at 100 °C
    on the chip,** my own limit: it switches itself off at about 165 °C inside. Then fit a heatsink, or set
    less current.
    - Repeat for the other three, ten minutes each. With more motors: all at once, and stop if A shows more
      than 3 A, which is the limit of the shunt on J5. Then switch off and let it cool.
19. **24 V on J6.** Switch off. Shunt to CUSTOM. Set B to 24.0 V on the meter, limit 1.5 A, output off, with
    its wires off J6. Then minus to "-" first, plus to "+". A stays at 12 V on J1. The motor stays on Motor
    1, limits as in step 18. **Never connect J6 with B on:** the peak can pass 30 V. Switch on, close the
    stop lead: it holds. `0,1,400,200,100`, `1,8`, ten minutes: the chip stays below 100 °C. Open the stop
    lead: the shaft is free. Then switch off, empty C11 to C14 with the 47 Ω, take everything off, and set B
    back to 12 V before anything else is connected.

**A board that passes this page is still not ready for** 24 V for longer or with four motors, more than 0.7
A in both coils at once, four motors at full load if you had only one, a vertical axis without a brake, or
running unattended: the watchdog has not been tested on it. Also not tested: the microstep jumpers, D1, INT,
SYNC and I2C.

## Results

| What | Expected | Read | Date |
| --- | --- | --- | --- |
| Board number, sketch commit, instruments | | | |
| 3: +5V comes, reads, goes | 7.2 to 8.1 V, 4.9 to 5.1 V, 6.0 to 7.4 V | | |
| 4: VM / VDD in the four sockets | 12 V / 4.9 to 5.1 V | | |
| 5: enable, stop open / closed | about 5 V / under 0.2 V | | |
| 7: inputs 1 to 4 at 3.0 V | 2.9 to 3.0 V | | |
| 8 / 10: A's two wires on USB alone, 1 kΩ between them, without / with a carrier | under 0.5 V | | |
| 9: peak on +5V | under 5.5 V | | |
| 10, 18: VREF, drivers 1 to 4 | 0.27 V, then 0.54 V (older carriers 0.20, then 0.40 V) | | |
| 11: 1A to 1B and 2A to 2B, closed / open | ±11.5 to 12 V / 0 V | | |
| 18: hottest A4988, A's current | below 100 °C, 3 A | | |
| 19: A4988 at 24 V | below 100 °C | | |
| 6, 12, 13, 14, 15, 16 and 17: as written | yes | | |
