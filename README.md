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

## Pinout

RJ45 jack, J4, in the order of CiA's RJ45 table:

| Pin | Signal |
| --- | --- |
| 1 | CAN_H |
| 2 | CAN_L |
| 3, 7 | GND |
| 4 | Open. JP9 connects it to SYNC (1-2) or GND (2-3) |
| 5 | Open. JP10 connects it to E-stop |
| 6, shell | Shield, to GND through JP11 (closed as made) |
| 8 | CAN_V+, 12 V or 24 V in |

CiA reserves pins 4 and 5, so close JP9 or JP10 only if every node on the cable agrees. The green LED lights when the
board transmits, and the yellow one shows 5 V.

Nano pins used:

| Nano pin | Signal | To free the pin |
| --- | --- | --- |
| D2 | MCP2515 INT, active low | cut JP4 |
| D3 | MCP2515 CS, 10k pull-up | cut JP3 |
| D4 | E-stop input | not a free fast pin: R13 (100k), C18 (100 nF) and D5's clamp stay on it with JP10 open |
| D5 | SYNC | leave JP9 open; D6's clamp stays on it |
| D11, D12, D13 | SPI: MOSI, MISO, SCK | shared bus |
| RST | MCP2515 RESET | cut JP5; R17 (10k) holds RESET high |

The board also uses the Nano's GND, 5V and 3V3 pins. The rest pass through J1 and J2 unconnected, I2C (A4, A5)
included.

Breakout, J3: 1 INT, 2 CS, 3 RST, 4 SLT. SLT is the transceiver's silent mode: R2 holds it low for
normal operation, and driving it high makes the node listen only. J3 carries no power.

- **E-stop** reads low when the line is low, open or unplugged, and high when another node drives it.
  - Set D4 to `INPUT`, never `INPUT_PULLUP`: the Nano's 20 to 50 kΩ pull-up beats R13's 100k, so an open line would
    read as run.
  - It is a signal, not a safety-rated stop. A short from pin 5 to CAN_V+ also reads as run.
  - The driver must be low impedance: each node loads the line with 110 kΩ to GND.
  - The input has 10k in series, clamps to GND and to the logic supply, and a 1 ms filter.
- **SYNC** has the same 10k and clamps, without the filter. It can also drive the line, slowly.

## Field supply

| Item | Value | Basis |
| --- | --- | --- |
| Input, pin 8 to pins 3 and 7 | 12 V ± 10 % or 24 V ± 20 % (10.8 to 28.8 V) | F1 is a 30 V part, and D2 stands off 30 V |
| Output on 5V | 300 mA in all up to 40 °C, 250 mA up to 60 °C | F1 holds 0.26 A at 40 °C and 0.20 A at 60 °C. At 10.8 V I calculate at most 0.21 A for 300 mA and 0.17 A for 250 mA |
| Used by the board | about 90 mA with the bus busy | TJA1051 70 mA, MCP2515 10 mA, LEDs |
| Left for the Nano and its load | about 200 mA up to 40 °C, 160 mA up to 60 °C | |
| 5V at the Nano | about 5.0 V, 4.7 to 5.5 V | 5.31 V from U3, less D4 |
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
  Arduino Nano has. Never do it on Arduino's 3.3 V Nanos (see JP6 below). D4 keeps the Nano's 5V out of the field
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
- **Choke bypass, JP1 and JP2.** Open. Bridge both only if T1 is not fitted.

The firmware's MCP2515 driver must be set for a 16 MHz crystal.

## Ratings

| Item | Limit | Source |
| --- | --- | --- |
| 5V pin | 4.5 to 5.5 V | TJA1051 VCC, NXP datasheet, Table 7 |
| CAN bit rate | 1 Mbit/s, CAN 2.0B | MCP2515, Microchip DS20001801K |
| SPI clock | 10 MHz | MCP2515, Microchip DS20001801K |
| CAN_H, CAN_L to GND | ±24 V | D1, TI ESD2CAN24-Q1, SLVSFW5D |

- **On USB alone, 5V can be too low.** A Nano on USB feeds its 5V pin through a diode, and the transceiver needs 4.5 V.
  [nano-328p](https://github.com/feastorg/nano-328p) can sit near 4.2 V, by its own README. Power the board from the
  cable or the Nano from VIN.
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
- By hand on the top: T1, R1, C7, C9, J1, J2 and J4. Solder the small parts before J1 and J2.
- Snap the JLC panel's rails off and sand the edge before soldering the hand parts.

## Bench bring-up

Check these on the first boards:

- The plug-in current through Q1 and the peak at U3's input, from 28.8 V, on the shortest and longest cable in use.
- 5V at the Nano at no load and at 300 mA, from 10.8 V and 28.8 V, and U3's and F1's temperature after an hour. F1's margin is thin: check 300 mA at 10.8 V and 40 °C, and 250 mA at 10.8 V and 60 °C.
- With USB only: no voltage on pin 8 beyond D4's leakage.
- A reversed supply, floating and with USB unplugged: no current.
- The crystal starting at both logic levels, and the bus at 1 Mbit/s with the transmit LED running.

## Before ordering

The pre-fab checklist and how to order from JLC are in bread-infra's
[jlc-ordering.md](https://github.com/feastorg/bread-infra/blob/main/docs/jlc-ordering.md#pre-fab-checklist).

State on 2026-12-24, for the board of 4dc584a:

- [x] **Build and order sheet:** the Docs Pipeline on main is green for that commit, and its order sheet says "Ready
  to order".
- [ ] **BOM:** `validate_board.py --prefab` passes: 51 fitted parts, each with an MPN and a source, and a placement
  row for every part JLC places. Open: JLC's stock on the day, and that the eight parts soldered by hand can be bought.
- [x] **DRC and ERC** (KiCad 10.0.8): 0 errors, 0 unconnected, 0 parity issues; 28 DRC and 9 ERC warnings, for
  library copies and silkscreen.
- [x] **Case and outline:** no case is made for this shield, and `--format enforce` has nothing to check.
- [ ] **Footprints:** the pads of every part JLC places agree with JLC's own footprint for it. Open:
  the lands of T1, J1, J2, J3 and J4 have not been compared with their makers' drawings.
- [x] **Silkscreen:** the Nano's pin names, J3's labels, J4's pin 1, the names of the jumpers and JP6's sides match the nets.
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

GPL-3.0, see [LICENSE](LICENSE).
