# Stepper Motor Driver Carrier (STEP)

STEP carries four Pololu-format A4988 stepper driver modules, driven by
the Nano's STEP and DIR lines, with four analog inputs (1k series and a
5 V zener clamp each) for limit or position sensing. The motor supply is
either the bus +12V or a custom supply on its own terminal, picked by a
jumper. The bus E-stop disables every driver's outputs in hardware.

**Board:** S, 70 × 100 mm · **MCU:** Arduino Nano, socketed ·
**Generation:** G3 · details in [`slice.yaml`](slice.yaml)

**Site:** [schematic, board renders and fab outputs](https://feastorg.github.io/hardware/Slice_STEP/)

## Connections

The connectors sit on the right-hand edge, top to bottom; each position
is marked on the silkscreen. Fit every terminal block with its wire openings
toward that edge, outwards. Pin 1 is the lowest pin of J2, J3, J4 and J6.

| Ref | Label on the board | What it carries |
| --- | --- | --- |
| J2 | Analog In 1-4 | inputs 1-4, top to bottom, to A0-A3, each through 1k with a 5.1 V zener to GND. The marks number the inputs, not the pins: pins 1-4 are A_IN4, A_IN3, A_IN2, A_IN1 |
| J3 | Motor 2 / Motor 1 (2B 2A 1A 1B ×2) | pins 1-4 motor 2 (2_1B, 2_1A, 2_2A, 2_2B), pins 5-8 motor 1 (1_1B, 1_1A, 1_2A, 1_2B) |
| J4 | Motor 3 / Motor 4 (2B 2A 1A 1B ×2) | pins 1-4 motor 4 (4_1B, 4_1A, 4_2A, 4_2B), pins 5-8 motor 3 (3_1B, 3_1A, 3_2A, 3_2B) |
| J5 | 12V / OUT / CUSTOM | motor supply select jumper: pin 3 +12V, pin 2 M_POWER (OUT), pin 1 CUSTOM |
| J6 | CUSTOM PWR + / - | custom motor supply in: **pin 1 +**, pin 2 - (GND) |

Fit one jumper on J5 only: pins 2-3 run the drivers from the bus +12V,
pins 1-2 from J6. No position ties the custom supply to the bus. The jumper
is not on the parts list: a 2.54 mm shunt rated 3 A (Sullins QPC02SXGN-RC or
equal).

**Set J5 with the Loaf and J6's supply off.** At 12V the drivers can take 3 A from the Loaf, half of the
6 A it supplies in all: add up the stack first, as the
[Loaf's README](https://github.com/feastorg/Loaf_x004#power) shows. In a full stack, use J6.

J2 takes 0-5 V signals only, **no 24 V sensors**: 24 V puts 0.36 W into a 0.25 W
resistor (R11-R14), whose limit is reached at about 20.9 V. The zeners already
leak near 5 V, so the top of the range reads a few tenths of a volt low. J2 has
no ground and no +5V: take the sensors' return to J6 pin 2. With the motors on J6 the
inputs then read low, by 3 to 6 counts (15 to 30 mV) at 3 A: the motor current lifts the
Nano's ground above that pin (calculated).

## Nano pin map

| Pin | Net | Purpose |
| --- | --- | --- |
| D2 | ESTOP_SNS | E-stop input (buffered bus E_STOP through 1k), LOW = stop |
| D3 | INT | bus INT |
| D4 | SYNC | bus SYNC |
| D5 | LED | WS2812B status LED |
| D6 / D7 | ST_1 / ST_2 | driver 1 STEP, driver 2 STEP |
| D8 / D9 | DR_2 / ST_3 | driver 2 DIR, driver 3 STEP |
| D10 / D11 | DR_3 / ST_4 | driver 3 DIR, driver 4 STEP |
| D12 | DR_4 | driver 4 DIR |
| D13 | DR_1 | driver 1 DIR |
| A0-A3 | AG_1-AG_4 | analog inputs 1-4 (J2) |
| A4 / A5 | I2C_DAT / I2C_CLK | bus I2C |

D5 drives the status LED, as on every core v1 Slice. Each STEP line has a
100k pull-down, and none is on D13, which the Nano's boot loader flashes at
every reset. So no driver sees a step between a reset and the sketch's
`setup()`; only driver 1's DIR toggles.

## E-stop

E_STOP (J1 pin 6) goes through 1k to a 74LVC1G17 buffer, with 100k to
GND, so a low or unwired line reads as stop. The buffer's output reaches
D2 through 1k, and switches a 2N7002 that pulls the four drivers' shared
~ENABLE low. A 2.2k pull-up (R6) holds ~ENABLE high, outputs off,
whenever the line is low or the buffer is unpowered (100k holds the 2N7002
off). The Nano has no part in it: while the line is high the drivers are
enabled and hold the motors, also during a reset. The BENCH jumper (JP13, silked OPEN IN
LOAF) pulls the line up through 10k for bench use only; leave it open in
a Loaf.

A stop takes the holding torque away, so **a vertical axis drops**: give it a
brake or a counterweight. The motor supply stays live. When the line goes high
again, the hardware enables all four drivers at once. The same happens at switch-on:
the motors take holding current as soon as the line is high, before any command.

## USB and an unpowered Loaf

The 5 V buck starts at about 7.6 V on the bus (8.1 V at most) and stops at about 6.7 V (7.4 V at
most), so it stays off while only USB feeds the Slice. D7, a B340A in front of the buck, keeps USB
power off the bus: without it, about 4 V would stand there (calculated). Still do not plug USB into a Slice
in an unpowered Loaf, and unplug it before you switch the Loaf off: other Slices may lack this protection.

**If the 12 V fails while USB is in, the sketch runs on.** With J5 on 12V the motors lose their
supply, but the sketch goes on counting steps, so the positions are wrong afterwards. When the 12 V
returns while the e-stop line is high, the motors take holding current, and one that was running turns
again without a command. Press the stop or send `OFF` before you switch the 12 V on again. With J5 on
CUSTOM the motors go on from J6 for as long as the e-stop line is high.

Do the [first power-up](docs/testing.md) on a bench supply, before the board goes into a Loaf.

## Microstep mode

Each driver's step resolution is set by three solder jumpers on the back
of the board, beside that driver's MS1-MS3 pins (labelled MS1, MS2, MS3;
JP1-3 for driver 1 up to JP10-12 for driver 4). Closing a jumper ties that
pin to VDD (+5V). The A4988 pulls MS1-MS3 down internally, so an open
jumper reads low. Driver 1's jumpers are 0603 pads, fitted with a 0 ohm
link or bridged with solder.

| MS1 | MS2 | MS3 | Step |
| --- | --- | --- | --- |
| open | open | open | full (default) |
| closed | open | open | 1/2 |
| open | closed | open | 1/4 |
| closed | closed | open | 1/8 |
| closed | closed | closed | 1/16 |

The Nano does not drive these pins.

A DRV8825 carrier (Pololu #2133) reads the same jumpers differently, and needs
at least 8.2 V on the motor supply:

| MS1 (M0) | MS2 (M1) | MS3 (M2) | DRV8825 step |
| --- | --- | --- | --- |
| open | open | open | full (default) |
| closed | open | open | 1/2 |
| open | closed | open | 1/4 |
| closed | closed | open | 1/8 |
| open | open | closed | 1/16 |
| closed | closed | closed | 1/32 |

## Before you connect a motor

1. **Set the current limit first**, with no motor connected. On Pololu's A4988
   carrier (#1182, 0.068 ohm sense resistors), VREF = 8 x I x 0.068: 0.54 V for
   1 A per phase. Other carriers have other resistors, and a DRV8825 another
   formula: check yours.
2. **Never connect or disconnect a motor while the driver is powered.** That can
   destroy the driver.

**If one motor stays dead,** look for a motor lead that touches ground. An A4988 that sees such a
short switches off and stays off, without a message, until its logic supply is removed (data sheet,
page 9). Switching J6 or the e-stop does not clear it. Remove the short, then switch the
Loaf off and unplug the Nano's USB, which also feeds that supply.

## Ratings

- Motor supply (VMOT, the M_POWER net): 12 V from the bus (J5 pins 2-3)
  or 8 V to 24 V nominal from J6 (J5 pins 1-2). 35 V is the A4988's absolute
  maximum, not a working voltage.
- **Never hot-plug J6.** Connect it first, then switch the supply on. A live
  24 V lead rings with the capacitors and peaks at 29-35 V (calculated).
- Current, total for all four drivers (IPC-2221, 1 oz outer copper):
  - 12 V mode: the run from the bus pins to J5 pin 3 narrows to 1.4 mm,
    which limits it to about 3.0 A for a 10 C rise (4.1 A for 20 C). The
    return flows through the GND-GNDPWR tie NT1, a 2.0 mm bridge (3.95 A
    for 10 C), and a 1.8 mm GNDPWR trunk to the bus ground pins (3.7 A for
    10 C).
  - Custom mode: the run from J6 pin 1 to J5 pin 1 is 1.5 mm, about 4.3 A
    for 20 C.
  - All of it passes through the shunt on J5, rated 3 A, so 3 A is the limit
    in both modes.
- **J6 has no fuse, surge clamp or reverse-polarity protection.** It feeds the
  drivers and C10-C14 directly. Fuse the supply's + lead at the supply, 3 A at
  most, and check the polarity: a reversed supply destroys them.
- **Use a custom supply whose negative is not joined to the Loaf's,** also not by a
  laptop on USB. Joined, the bus ground carries motor current even with correct wiring:
  by calculation 1.9 of 3 A with 1 m of AWG18 as minus lead, 1.2 to 1.4 A with 5 mΩ. Readings
  on other Slices may then shift. If you must join them, keep that lead short and thick.
  Connect J6 pin 2 (-) first and remove it last, with the supply off: with it loose, the bus
  ground carries all of it. Swapped wires short the supply through it, in either position of
  J5: only the fuse at the supply's + opens that.
- Logic: an AP63205 buck makes +5V from the bus +12V, through D7, for the Nano, the
  drivers' logic and the LED.

### VMOT capacitors C11-C14

C11-C14, one per driver beside its VMOT pin, are Panasonic EEHZA1H330XP:
33 uF 50 V conductive polymer hybrid (ZA series), size code D8 (6.3 mm
diameter, 7.7 mm tall, 6.6 mm base), so the `CP_Elec_6.3x7.7` land fits.
Figures from Panasonic's ZA series catalogue (01-Sep-25):

- Rated ripple 1600 mA rms at 100 kHz and 105 C; ESR 40 mohm at 100 kHz.
- Frequency factor 0.70 (20-30 kHz) to 0.75 (30-40 kHz) for C < 47 uF,
  so 1.12-1.20 A at the drivers' 30-33 kHz chopping (A4988: 30 us fixed
  off-time, Allegro 4988-DS Rev. 5 page 7).
- A driver at 1 A per phase puts about 0.5-1.1 A rms on VMOT, which this
  covers. ZA has no 47 uF 50 V part in the D8 case, so the capacitance is
  33 uF against the carrier's ">= 47 uF" advice, with 40 mohm ESR in place
  of the earlier part's 680 mohm.

### Driver carriers and heatsinks

R15-R18 (10k) pull each socket's RESET and SLEEP pins, which are tied
together, up to +5V. An A4988 has no pull-up of its own there and a DRV8825
pulls both down, so without them a carrier that fits no pull-up could leave
its motor dead. The pins sit at 4.6 V or more with an A4988 (it needs 3.5 V)
and at about 4.5 V with a DRV8825 (it needs 2.2 V). A carrier's own pull-up
to VDD, as on Pololu's #1182, does no harm: its VDD is the same +5V.

Each Pololu A4988 carrier (#1182) plugs into two 1x08 2.54 mm female
headers, 8.5 mm tall and rated 3 A (Sullins PPTC081LFBN-RC or equal; eight in
all, not on the parts list). Their holes are 1.02 mm, as Sullins asks: the contact's tail is 0.85 mm across
its corners. Match the VM and DIR marks in each socket to the
carrier's VMOT and DIR pins: a carrier turned by 180° also fits, and then gets the
motor supply on its DIR pin. A fitted carrier covers the marks, so check before
you press it in. Above the board,
from Pololu's dimension drawing (md09b, 15 Dec 2015): 8.5 mm socket,
2.5 mm header spacer, 1.57 mm carrier board, then its parts to 1.8 mm,
for 14.4 mm in all.

- Without a heatsink, run each driver at 1 A per phase or less, the
  carrier's rating with no heat sink or forced air (Pololu #1182).
- Above that, fit the 9 x 9 x 5 mm stick-on aluminium heatsink these
  carriers are commonly sold with, centred on the A4988. Its base then
  covers only the chip and the edges of three small chip parts beside it,
  and clears the tall capacitor and the trimmer. With the A4988 (1.0 mm
  maximum) and about 0.25 mm of thermal tape, the heatsink top is 18.9 mm
  above the board, 2.7 mm under the 21.57 mm case roof. A taller one
  has at most 7.0 mm, tape included, above the chip.

`slice.yaml` declares the carriers at 18.9 mm, and the TE 282834 terminal
blocks at 10.3 mm (TE drawing 282834 rev D: 10.0 ±0.3); none of these has a 3D model.

## Status

- Built: not yet built. The silkscreen title reads
  `BREAD Slice / Stepper Motor / Driver Carrier / SLC_STEP / G3 r1 12-2026`.
- Assembly: snap the JLC panel's rails off and sand the edge before soldering the
  hand parts; a break-off tab sits partly in front of D1.
- Tested: no bench records yet. Do the [first power-up](docs/testing.md) before you connect a motor.
- Known issues: the core v1 follow-up issue (open items from this
  round: the J5 +12V run width, firmware status LED).

## Use

Firmware: [`firmware/STEP.ino`](firmware/STEP.ino), using AccelStepper,
I2C address 20. Build it with `pio run` in `firmware/`; `make -C test/host` there
runs its host tests, after `pio pkg install`.

Watchdog: a 250 ms hardware watchdog resets the Nano if the loop hangs; a long `3`
move does not set it off. The motors stop, and a reset loses the setup from `0` and
the position count, which starts at 0 where the motors stand. After each start the
sketch prints `STEP ready.` and what reset the Nano, for example `Reset: watchdog.`; optiboot hides
that from the sketch, and it then usually says `unknown`. Recovery works with the
"New Bootloader" (optiboot) and with no bootloader. With the old one (ATmegaBOOT) the
Nano may keep resetting before it reaches the sketch, until its power is cycled: I
read that in the bootloader's source and have not tested it.

E-stop: the sketch reads D2 on every loop pass, also during a `3` move, with no
internal pull-up, and an interrupt catches a stop shorter than a pass. While D2 is LOW nothing steps, and `1`, `2` and `3` answer
`ERR: ESTOP`. The hardware disables the drivers by itself and enables them again on
release, but nothing moves until D2 has been HIGH for 25 ms and a new command
comes. A line begun before the release does not count: it answers
`ERR: STALE, send it again`. Only a stop (`OFF`, or a number other than 0 to 3) always counts,
however old it is. The motors are free during a stop, so their positions are then unknown.

It takes one command per line on serial, 115200 baud, as whole numbers separated
by commas. Bits 3 to 0 of the mask, 0 to 15, are motors 1 to 4, so 15 is all four.

| Command | Does |
| --- | --- |
| `0,<motor>,<max speed>,<acceleration>,<speed>` | Set motor 1 to 4 up, in steps/s and steps/s², both at least 1. The last number is the speed for `1`. |
| `1,<mask>` | Run at the set speed, until another command |
| `2,<mask>,<m1>,<m2>,<m3>,<m4>` | Move to these positions, in steps |
| `3,<mask>,<m1>,<m2>,<m3>,<m4>` | Move forward to these positions, trying one step every 10 ms for the largest number of steps, so a slowly accelerating motor stops short. Of the commands sent during the move only `OFF` counts at once; the others wait until it ends. |
| `OFF` | Stop, at once in every mode |
| any other number | Stop, but not during a `3` move |

**To stop, send `OFF`, not a number.** It counts in lower case too, however old it is, and at the
end of any line, also behind half a line that was cut. A number is refused there or, worse, joins up
into a command: half a `1,1` and a `5` run all four motors. With anything but spaces behind
it, it is no `OFF`. The drivers stay enabled and hold the motors.

A line that stops for 5 s before its end is dropped then, also during a `3` move, with the
answer `ERR: line cut, send it again`. What comes after that is taken for the rest of the line:
only an `OFF` counts up to the next line end, and anything else gets the same answer. Of
`0,1,15,50,200` the rest could be `1,15,50,200`. So send an empty line first, or send the
command again. A number meant as a stop is refused there too, and the motors keep running: send
`OFF`. An `OFF` that waits without its line end counts after the 5 s.

End each line with LF or CR LF. With CR alone nothing runs, and an `OFF` takes 5 s.

The sketch repeats the numbers back. A line that is malformed or has too few or too many
numbers answers `ERR` and changes nothing. When the sketch stops, and after a start, it prints
`Please select only one mode` once: it waits for a `1`, `2` or `3`.

Wait for each reply before the next command, otherwise bytes are lost: the
receive buffer holds 63. When it has been full, the sketch stops all four motors
at once, also in a `3` move, prints
`ERR: OVERRUN, motors stopped`, and drops everything it receives until the line has
been idle for 100 ms. The lost bytes may have been a stop, and what is left can
join up into a move that was never sent. The drivers stay enabled and hold their
position: the Nano cannot switch them, only the E-stop can. A motor stopped at
speed can slip, so its position is then unknown.
