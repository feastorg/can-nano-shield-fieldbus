# can-nano-shield-fieldbus

A CAN bus shield for Nano-format boards with an RJ45 jack and its own supply from the bus cable: an MCP2515
controller, a TJA1051T/3 transceiver, and a 12 V or 24 V input that powers the Nano. 77.5 × 20 mm, two layers.
The Nano plugs into the top, clear of the jack. The version with a 3-pin JST connector and no field supply is
[can-nano-shield](https://github.com/feastorg/can-nano-shield); the CAN circuit and its Nano pins are the same.

**Board:** KiCad project in [`hardware/`](hardware/) · details in [`grain.yaml`](grain.yaml)

## Status

- Revision: r2, not yet ordered, built or tested. No figure here is a measurement.
- Known issues: [open issues](https://github.com/feastorg/can-nano-shield-fieldbus/issues).

> **NOT ETHERNET.** Never plug J4 into a network switch, router or PoE port. PoE puts 48 V on these contacts: on the
> CAN pair it exceeds D1's ±24 V and can destroy D1 and the transceiver, and with JP10 closed it puts 0.18 W into R12, a 0.1 W part.

> **Set JP6 before you plug in a 3.3 V Nano.** As made, the board drives SO, INT and CS at up to 5 V, which can
> damage a 3.3 V Nano. Cut JP6's 1-2 side first, then bridge 2-3. Never leave both sides closed: that shorts 5V to
> 3V3. Do not use a 5 V Nano with JP6 at 3V3: its outputs exceed the MCP2515's limit of VDD + 1.0 V.

> **NOT FOR SLICE_STPC OR STEPPER-ENCODER.** Their encoder ports use the same jack. A cable from this bus puts the
> field supply across one of their signal pairs and can destroy the ports. Label both ends of every cable.

> **Straight cables only.** In a cable with the pins reversed, 1 to 8, the field supply lands across CAN_H and CAN_L:
> 4.6 W in Rt1 and Rt2 at 24 V, which are 0.125 W parts, and F1 does not see it. Before you connect the supply, check that
> pin 1 goes to pin 1 and pin 8 to pin 8.

## Pinout

RJ45 jack, J4, in the order of CiA's RJ45 table:

| Pin | Signal |
| --- | --- |
| 1 | CAN_H |
| 2 | CAN_L |
| 3, 7 | GND |
| 4 | Open. JP9 connects it to SYNC (1-2) or GND (2-3) |
| 5 | Open. JP10 and JP13 connect it to E-stop |
| 6, shell | Shield, to GND through JP11 (closed as made) |
| 8 | CAN_V+, 12 V or 24 V in |

CiA reserves pins 4 and 5, so close JP9 or JP10 only if every node on the cable agrees. The green LED lights when the
board transmits, and the yellow one shows 5 V.

Nano pins used:

| Nano pin | Signal | To free the pin |
| --- | --- | --- |
| D10 | MCP2515 CS, 10k pull-up | cut JP12 |
| D11, D12, D13 | SPI: MOSI, MISO, SCK | shared bus |
| RST | MCP2515 RESET | cut JP5; R17 (10k) holds RESET high |
| D3 | nothing as made; MCP2515 INT with JP4 closed | leave JP4 open |
| D4 | nothing as made; MCP2515 CS with JP3 closed | leave JP3 open |
| D7 | the cable's SYNC, through 10k, with JP9 closed | leave JP9 open; diode D6, a clamp, stays on it |
| D6 | nothing as made; the cable's E-stop, an input, with JP13 and JP10 closed | leave JP13 open |

R3 (1 kΩ) is in series with RST: when a Nano's auto-reset releases, RST goes to about 9.7 V, and the MCP2515 allows
VDD + 1.0 V. By [`hardware/sim/reset.cir`](hardware/sim/reset.cir), R3 cuts the current into U1 from about 140 mA to 4 mA.

The board also uses the Nano's GND, 5V and 3V3 pins. The rest pass through J1 and J2 unconnected, I2C (A4, A5)
included.

Breakout, J3: 1 INT, 2 CS, 3 RST, 4 SLT. SLT is the transceiver's silent mode: R2 holds it low for
normal operation, and driving it high makes the node listen only. J3 carries no power.

- **E-stop** reads low when the line is low, open or unplugged, and high when another node drives it.
  - Close both JP10 (pin 5) and JP13 (Nano D6).
  - Set Nano D6 to `INPUT`, never `INPUT_PULLUP`: the Nano's 20 to 50 kΩ pull-up beats R13's 100k, so an open line would
    read as run.
  - It is a signal, not a safety-rated stop. A short from pin 5 to CAN_V+ also reads as run.
  - The driver must be low impedance: each node loads the line with 110 kΩ to GND.
  - The input has 10k in series, clamps to GND and to the logic supply, and a 1 ms filter.
- **SYNC** has the same 10k and clamps, without the filter. It can also drive the line, slowly.

## Firmware

`firmware/` has only a bench test sketch, a PlatformIO project, for the steps of
[`docs/testing.md`](docs/testing.md): it loops, sends or receives numbered frames, and prints the MCP2515's error
counters. It has not run on hardware. For your own firmware:

- Set the driver for CS on D10 and a 16 MHz crystal. D10 is what the examples of
  [arduino-mcp2515](https://github.com/autowp/arduino-mcp2515) and
  [MCP_CAN_lib](https://github.com/coryjfowler/MCP_CAN_lib) use.
- Poll for messages: INT is not connected as made. `mcp2515.readMessage()` polls by itself. In MCP_CAN_lib, use
  `if (CAN0.checkReceive() == CAN_MSGAVAIL)`: the call never returns 0, so do not test it alone. Remove the example's
  lines with `CAN0_INT`: its pin 2 is a Slice's E-stop.
- **Read often enough.** The controller holds two frames. On a full bus, read at least every 0.4 ms at 500 kbit/s and every
  0.2 ms at 1 Mbit/s for 8-byte frames, and every 0.18 ms and 0.09 ms for frames without data. Do not block the loop, and
  set the filters to the messages you need: `MCP_ANY` in MCP_CAN_lib's `begin()` turns them off.
- **Check for lost frames:** the overflow flags are bits 6 and 7 of EFLG, `getError()` in MCP_CAN_lib and
  `getErrorFlags()` in arduino-mcp2515.

## On a BREAD Slice

The shield plugs in between the Nano and the Slice. On a Slice D2 is the E-stop, D3 the bus's INT and D4 its SYNC.
**As made, the shield connects to none of the three.** It must stay so: the MCP2515's INT is push-pull and idles high,
and on D2 it would hold the E-stop of the whole stack at "run".

- **Fits as made**, from the Slices' Nano pins: AQDO, AQEC, AQOR, AQPH, BUCK, IOCT, LVAI, RLAY, SOLR, TEMP_NANO, VCAC and
  VCDC. They leave D10 and D12 free, and D11 and D13 are free or carry SPI.
- **VCAC:** set D7 and D8 HIGH, as outputs, before the first SPI transfer. They select its two gain pots, which share SCK
  and MOSI.
- **IOAC** uses D10 for its ADC. Cut the Slice's SYNC link (its JP4), then cut JP12 here and close JP3: CS is then on D4.
- **PRTO boards:** the same choice, by what you wired to D10.
- **Not on another Slice.** RTDM and THRM_31855 drive D12 all the time, against the MCP2515. On GDHB, DCMT, HEAT, LEPD and
  others D10 to D13 switch loads.
- Close JP4 (INT on D3) only without a Slice, or on one whose INT link is cut: IOAC, IOCT, PRTO_THTA, SERV,
  SOLR, TEMP_NANO and USBP have one. A link does not make a Slice fit: SERV and USBP use D10 themselves.
- **Leave JP9 and JP13 open on RLAY, IOCT, SOLR, VCAC and VCDC:** they use Nano D6 or D7 themselves. On RLAY the cable's
  SYNC could switch relay 3 on while the Nano is in reset.
- **Never connect CAN_V+ on a Slice.** Remove R19 first, or use a cable whose pin 8 is not wired. The cable would
  otherwise feed the Slice's 5 V and, back through its regulator, the 12 V bus of the whole stack.
- I have not checked that a shield and a Nano fit in a Slice's case.

## Field supply

| Item | Value | Basis |
| --- | --- | --- |
| Input, pin 8 to pins 3 and 7 | 12 V ± 10 % or 24 V ± 20 % (10.8 to 28.8 V) | F1 is a 30 V part, and D2 stands off 30 V |
| Output on 5V | 300 mA in all up to 40 °C, 250 mA up to 60 °C | F1 holds 0.26 A at 40 °C and 0.20 A at 60 °C. At 10.8 V I calculate at most 0.21 A for 300 mA and 0.17 A for 250 mA |
| Used by the board | about 90 mA with the bus busy | TJA1051 70 mA, MCP2515 10 mA, LEDs |
| Left for the Nano and its load | about 200 mA up to 40 °C, 160 mA up to 60 °C | |
| 5V at the Nano | about 5.0 V, 4.7 to 5.5 V | 5.31 V from U3, less diode D4 |
| U3's loss at 300 mA from 24 V | about 0.24 W, a 35 °C rise | 87 % (TI Figure 6-10), 147.8 °C/W for the package |
| U3's loss with little load, 20 to 50 mA | about 0.05 W from 12 V, 0.11 W from 24 V | forced PWM: it switches at 1.1 MHz whatever the load (TI Figure 6-10) |

- **Protection:** F1 is a resettable fuse, Q1 blocks a reversed supply whose 0 V is separate from the Nano's
  ground, and D2 (SMBJ30A) clamps at 48.4 V. U3 (LMR51606YF) withstands 70 V.
- **Q1 and F1 do not help if the supply's 0 V is joined to the Nano's ground,** for example through a laptop on USB.
  Swapped wires then short the supply through that ground. Fuse the supply at its +, at 1.5 A or less (the jack's
  contact rating), and check the polarity before plugging in USB.
- **The supply must not deliver more than 10 A into a short.** That is F1's limit (Bourns MF-MSMF030, 30 V, 10 A). For
  a stiffer supply, fit the MF-MSMF030/33X (33 V, 40 A), which drops in.
- **Plugging in live:** R19 (4.7 Ω, pulse-rated) limits the charging current. Q1's body diode carries it, so its gate
  cannot slow it. In [`hardware/sim/plug_in.cir`](hardware/sim/plug_in.cir), 28.8 V peaks at 5.7 A on 0.1 m of cable
  and 5.4 A on 1 m (5.9 A with R19 at its -5 %), against Q1's 8 A pulse rating, and U3's input does not overshoot.
  Without R19 it is 31 A and 36 V on 1 m. Do not fit an ordinary 1206 for R19: it takes a peak of about 150 W and
  1.3 mJ. At 0.21 A, the most the field supply draws, it drops 1.0 V and loses 0.21 W.
- **USB and the cable together** are fine only on a Nano with a diode or switch between USB and its 5V pin, as the
  Arduino Nano has. Never do it on Arduino's 3.3 V Nanos (see JP6 below). Diode D4 keeps the Nano's 5V out of the field
  supply, so USB does not power the cable.
- **The bus and the supply are not isolated.** Pins 3 and 7 of J4, the supply's 0 V, are the Nano's ground, and with USB connected it is the laptop's too. Between
  boards on separate supplies, or with a laptop on an earthed charger, current can flow along the bus ground: run the
  laptop from its battery or use a USB isolator.
- **After a CAN line has touched a supply, check Rt1 and Rt2.** With JP7 and JP8 closed, up to 100 mA (the
  transceiver's limit, TJA1051 datasheet, Table 7) then flows through both, about 0.6 W in each. They are 0.125 W
  parts. With the power off and nothing on J4, CAN_H to CAN_L must read about 124 Ω: replace both if it does not.

## Setting the jumpers

All are solder jumpers.

- **Logic level, JP6.** As made, pads 1-2 are joined ("5V"): for a 5 V Nano. For a 3.3 V Nano, cut 1-2 first, then
  bridge 2-3 ("3V3"). It then takes up to about 15 mA from the Nano's 3V3 pin.
- **Arduino's 3.3 V Nanos and the cable supply:**
  - Nano 33 IoT, Nano 33 BLE and Nano RP2040 Connect: the 5V pin is open until you bridge the VUSB solder jumper, SJ1.
    Until then the cable does not power the Nano.
  - With SJ1 bridged, or on a Nano ESP32 (its pin is VBUS), the 5V pin is joined to the USB connector. Never connect
    USB and the cable at the same time: the shield would feed the laptop's port.
  - From Arduino's data sheets ABX00027, ABX00030, ABX00053 and ABX00083, read 2026-12-23.
- **Termination, JP7 and JP8.** As made, both are closed and the board terminates the bus: 2 × 62 Ω with
  4.7 nF to GND at the middle, the split termination of NXP's AH1014 (62 Ω on page 75 and in §8.5). Keep
  them closed on the two boards at the ends of the bus, and cut both on every board between.
- **Shield, JP11.** Closed as made. Cut it if the shield is grounded elsewhere.
- **CS and INT, JP12, JP3 and JP4.** As made, JP12 is closed (CS on D10) and JP3 (CS on D4) and JP4 (INT on D3) are
  open. Never close JP12 and JP3 together. See [On a BREAD Slice](#on-a-bread-slice).
- **Choke, JP1, JP2 and T1.** As made, JP1 and JP2 are closed and T1 is left off, which NXP allows for this transceiver
  (AH1014 §8.1). With a CAN line on a supply, a choke lifts U2's bus pins each time the node sends: to 55,
  73 and 82 V for a line on 5, 12 and 24 V, against 5, 12 and 24 V without it. Their absolute maximum is ±58 V
  ([`hardware/sim/bus_fault.cir`](hardware/sim/bus_fault.cir)). Fit T1 (Coilcraft 1812CAN-513) and cut JP1 and JP2 only
  if noise on the bus demands it and no supply can reach the CAN lines.

## Ratings

| Item | Limit | Source |
| --- | --- | --- |
| 5V pin | 4.5 to 5.5 V | TJA1051 VCC, NXP datasheet, Table 7 |
| CAN bit rate | 1 Mbit/s, CAN 2.0B, on a short bus with few nodes | MCP2515, Microchip DS20001801K |
| SPI clock | 10 MHz | MCP2515, Microchip DS20001801K |
| CAN_H, CAN_L to GND | ±24 V | D1, TI ESD2CAN24-Q1, SLVSFW5D |

- **On USB alone, 5V can be too low.** A Nano on USB feeds its 5V pin through a diode, and the transceiver needs 4.5 V.
  [nano-328p](https://github.com/feastorg/nano-328p) can sit near 4.2 V, by its own README. Power the board from the
  cable or the Nano from VIN.
- **Bit rate.** Start at 250 kbit/s or less, above all with many nodes. At 1 Mbit/s, keep each stub from the main
  cable to a board under 0.3 m (ISO 11898-2, by AH1014). C4 and C5 (100 pF) are at the edge of what AH1014 §8.2 allows at
  500 kbit/s, and every node adds its own.
- A 24 V supply wired to CAN_H or CAN_L can exceed D1's ±24 V.

## Bill of materials

The schematic is the BOM: each fitted part carries its `MPN` and `LCSC`, a JLC part number when JLC places it or
`hand` when it is soldered by hand. `just bom` writes `build/bom.csv`.

- JLC places 43 parts, all on the bottom, so the order is a one-sided assembly.
- **If U3 (LMR51606YFDBVR) is out of stock:** the LMR54406DBVR (C5219316) fits the same pads with the same resistors,
  inductor and capacitors. It takes 36 V, 45 V at the absolute maximum, in place of 65 V and 70 V. That is enough for
  28.8 V. D2 reaches 45 V only at about 9 A, which R19 makes unlikely. It switches off when its input falls to about
  6.6 V, in place of 6.0 V, and loses less with little load.
- By hand on the bottom: J3.
- By hand on the top: R1, R3, C7, C9, J1, J2 and J4. Solder the small parts before J1 and J2.
- J3's body stands about 0.9 mm past the board's edge and its pins about 6.7 mm, on the bottom (Samtec's TSW page F-226).
- J4's front stands 0.3 mm past the opposite edge, and its shield springs about 0.2 mm past each long edge. The jack's
  body is 13.1 mm tall; its top springs stand about 2 mm higher, scaled from the drawing (Connfly
  C-DS1128-09-XXXX-X-B).
- Snap the JLC panel's rails off and sand the edge before soldering the hand parts.

## Bench bring-up

Check these on the first boards:

- The plug-in current through Q1 and the peak at U3's input, from 28.8 V, on the shortest and longest cable in use.
- 5V at the Nano at no load and at 300 mA, from 10.8 V and 28.8 V, and U3's and F1's temperature after an hour. F1's margin is thin: check 300 mA at 10.8 V and 40 °C, and 250 mA at 10.8 V and 60 °C.
- With USB only: no voltage on pin 8 beyond diode D4's leakage.
- Q1 with the meter, without power: step 2 of [the first power-up page](docs/testing.md).
- The crystal starting at both logic levels, and the bus at 1 Mbit/s with the transmit LED running.

## Before ordering

The pre-fab checklist and how to order from JLC are in bread-infra's
[jlc-ordering.md](https://github.com/feastorg/bread-infra/blob/main/docs/jlc-ordering.md#pre-fab-checklist).

State on 2026-12-24, for the board with JP12, JP13 and R3:

- [ ] **Build and order sheet:** the Docs Pipeline on main is green for the board's commit, and its order sheet says
  "Ready to order".
- [ ] **BOM:** `validate_board.py --prefab` passes: 51 fitted parts, each with an MPN and a source, and a placement
  row for every part JLC places. Open: JLC's stock on the day, and that the eight parts soldered by hand can be bought.
- [x] **DRC and ERC** (KiCad 10.0.8): 0 errors, 0 unconnected, 0 parity issues. The warnings are for
  library copies and silkscreen.
- [x] **Case and outline:** no case is made for this shield, and `--format enforce` has nothing to check.
- [x] **Footprints:** the pads of every part JLC places agree with JLC's own footprint for it.
  The lands of T1, J3 and J4 agree with their makers' sheets, compared on 2026-12-24. J1 and J2 agree with
  Samtec's SSQ page in pitch, body and height. That page gives no hole size. The tail is 0.635 mm square in the
  part's 3D model (`SSQ-115-03-T-S.step` in KiCad-Master-Lib), 0.90 mm across the corners. JLC holds a plated hole
  to +0.13 / -0.08 mm, so the 1.02 mm hole is at least 0.94 mm. Samtec's TSW page (F-226) recommends 1.02 ± 0.03 mm
  for a 0.025 in square post, under its -LL option. J3 has the same post and the same hole.
  J1's and J2's pads are 1.7 mm, a 0.34 mm ring; the first 1.37 mm left 0.175 mm. VIN's pad is 1.52 mm on L1's side,
  a 0.25 mm ring, and 0.42 mm from L1's pad. For two layers and 1 oz copper
  JLC recommends 0.25 mm or more and makes no less than 0.18 mm
  ([PCB capabilities](https://jlcpcb.com/capabilities/pcb-capabilities), read 2026-12-24).
  J4's drawing numbers the contacts in its front view, 8 to 1 from the left, and not in its PCB layout.
- [x] **Silkscreen:** the Nano's pin names, J3's labels, J4's pin 1, the jumpers and JP6's sides match the nets.
- [x] **Open issues:** none.
- [ ] **Renders:** not signed off yet.

- [ ] Pre-fab checklist passed on commit <sha>, <YYYY-MM-DD>

## Development

`just check` runs ERC and DRC (with schematic parity) on the board and fails on any error. On every pull
request the Docs Pipeline runs bread-infra's manifest and board validators, KiBot's ERC, DRC and fabrication
outputs, and the `ok` gate over them.

J1 and J2 use [KiCad-Master-Lib](https://github.com/feastorg/KiCad-Master-Lib): add its library tables, or
ERC and DRC show library warnings.

## Files of the old board

These describe the board before r2, whose crystal was on the wrong pads and whose supply had no protection. Do not
order from them:

- `hardware/outputs/` and `hardware/outputs.zip` (Gerbers and drill files)
- `hardware/can-nano-shields-fieldbus.csv` (parts list)
- `hardware/can-nano-shield-fieldbus-backups/`
- `docs/old-board/` (its supply sheet)
- `docs/components-list.md`, and the pictures in `docs/assets/boards/` and `docs/assets/images/`

## References

- Datasheets: [`docs/assets/datasheets/`](docs/assets/datasheets/) (MCP2515, TJA1051, and NXP's application
  hints AH1014 for the termination, the bus capacitors and the choke)

## License

Hardware under CERN-OHL-S-2.0, software under GPL-3.0-or-later: see [LICENSING.md](LICENSING.md).
