---
title: "Testing"
description: "First power-up of the CAN shield with field supply: the supply, then two nodes."
---

# Testing

The board is not built, so nothing has been measured. Values marked "calculated" are mine, and values
marked "sheet" are from the maker's data sheet. If a step fails, switch off, do what it says, and repeat it
before you go on.

- **You need** an Arduino Nano with an ATmega328P, the 5 V one with a diode at its USB (not a 3.3 V Nano:
  see [the jumpers](../README.md#setting-the-jumpers)); a bench supply for 12 and 24 V with a current
  limit and an output switch, neither output strapped to its earth terminal (with a laptop on USB, GND is
  earthed); a meter; an oscilloscope; a thermometer; 22 Ω, 5 W; 1 kΩ; two wires with 0.64 mm pins; two
  RJ45 breakouts, each a jack with screw terminals 1 to 8; and two short, straight network cables. From
  step 8 on a **second node** like this one, with its own Nano, that has passed steps 1 to 7 itself.
- **The test sketch** is in `firmware/`, the same for both nodes. Load it with the Nano on the desk, from
  the repo's root: `pio run -d firmware -t upload`, then `pio device monitor -d firmware`, 115200 baud.
  Opening the monitor usually resets the Nano. After every reset it is in Loop at 250 kbit/s. **One key,
  without Enter,** changes that, and starts the counts again: `l` **Loop,** a frame a second inside the
  MCP2515, nothing on the bus; `s` **Send,** ten frames a second with a running number; `r` **Receive,**
  which counts them; `2` 250 kbit/s; `5` 500 kbit/s, and Send then sends 200 a second. It touches none of
  D2, D3 and D4, and has not run on a board.
- **It prints a line a second,** and its last word sums it up:

  ```text
  LOOP 250k sent:12 back:12 us:400 ok
  SEND 250k sent:120 TEC:0 REC:0 EFLG:00 err:0 ok
  RECV 250k got:120 missed:0 TEC:0 REC:0 EFLG:00 err:0 ok
  ```

  TEC and REC are the MCP2515's error counters, the highest of that second, and EFLG its error flags.
  `err:1` means that it saw a faulty frame. Receive counts from the first number it gets. On the desk,
  without the shield, the line is `no answer from the MCP2515, or it was reset`.
- **What a wrong 24 V feed does.** It destroys boards, and F1 stops none of it:
  - **A cable with its contacts reversed, 1 to 8,** puts the supply across CAN_H and CAN_L: 4.6 W in Rt1
    and Rt2 at 24 V, which are 0.125 W parts. They burn.
  - **24 V on CAN_H or CAN_L alone** can exceed D1's ±24 V, and burns Rt1 and Rt2 while the node sends.
  - **Plus and minus swapped with a laptop on USB** shorts the supply through the laptop's ground if the
    supply's minus is earthed. Q1 does not help then.
  - **This cable in a Slice_STPC, a stepper-encoder or a network switch** puts 24 V on their signal
    contacts, or a switch's 48 V on this board. Label both ends.
- So **the feed is measured at the free plug end before every first connection,** and USB stays out until
  the polarity is proved.
- **"Switch off"** means: USB out of every node, the field supply off at its output switch, then wait 5 s.
  If something smokes or gets hot: the field supply first, then USB.
- **Where things are.** The Nano sits on top, its USB socket at the end with J3. Its sockets are marked
  with its pin names. **Once the Nano is in, they are taken: measure at the long pins on the underside,**
  which carry the same names, with an insulated tip: RST and A7 are beside 5V. J4's contacts 1 to 8 are
  CAN_H, CAN_L, GND, open, open, shield, GND, CAN_V+. "Terminal" below means the breakout's screw with that
  number.

## Before power

1. **Look.** No Nano, nothing in J4. R1, R3, C7 and C9, between the sockets, have no bridges: the Nano will
   hide them. JP6 is closed on its 5V side only. JP3, JP4, JP9, JP10 and JP13 are open.
2. **Measure,** meter on ohms, with a cable from J4 to a breakout. Do the first three rows with every cable
   you will use here, and mark the good ones.

   | Red lead | Black lead | Good | If not |
   | --- | --- | --- | --- |
   | terminal 1 (CAN_H) | terminal 2 (CAN_L) | 122 to 127 Ω (calculated) | terminals 7 and 8 read it instead: **the cable is reversed, throw it away.** Much less: a bridge. Open: JP7, JP8, Rt1 or Rt2 |
   | terminals 3 and 7, each | Nano socket GND | under 1 Ω | a dry joint at J4, or the cable |
   | terminal 8 (CAN_V+) | every other terminal | above 10 kΩ, or climbing | near 0: a bridge at J4, or D2. No supply on this board |
   | terminal 8 | D2's banded end, on the underside | meter on diode: 0.4 to 0.8 V | open: R19, F1 or Q1 |
   | D2's banded end | terminal 8 | meter on diode: open | Q1 is shorted or the wrong part. A reversed feed would go through: no supply on this board |
   | terminal 3 | terminal 8 | meter on ohms: open, perhaps after a few seconds | about 100 kΩ: Q1's gate touches its drain. Anything else: Q1. No supply on this board |
   | Nano socket 5V | GND | climbs above 1 kΩ | near 0: a short near U1, U2, C7 or C9 |
   | Nano socket 5V | 3V3 | open | JP6 is closed on both sides |
   | Nano socket D10 | J3 CS | under 1 Ω | JP12 is open |
   | Nano sockets D2, D3 and D4, each | each pin of J3 | open | JP3 or JP4 is closed or bridged. On a Slice that would disturb its e-stop, INT or SYNC |
   | Nano socket RST, beside D0 | J3 RST | about 1 kΩ | near 0: R3 is bridged, and a Nano's reset would push 9.7 V into U1. Open: R3 or JP5 |

   Three of these rows are for Q1. The last two of them, from D2's banded end and from terminal 3 to
   terminal 8, prove without power that Q1 blocks a reversed feed.

## The field supply, no Nano, no USB

Supply at 12 V, **limit 0.1 A**, output off: plus to terminal 8 of the first breakout, minus to terminals 3
**and** 7. The cable is in this breakout, and **its other end is free.** Lay the board on something that
does not conduct.

3. **Prove the feed.** Put the second breakout on the free end. Output on: terminal 8 there reads +12 V
   against 3 and against 7, and terminals 1, 2, 4, 5 and 6 read 0 V against 3. Output off. Only now take
   the second breakout off and plug that end into J4.
   - Any other reading: output off, find the wrong wire or cable, and do not connect the board.
4. Output on. The yellow LED at J4 lights. The Nano socket 5V reads 4.7 to 5.5 V, about 5.0 V (calculated),
   and the supply shows under 0.05 A. Terminals 1 and 2 read 2.0 to 3.0 V against 3 (sheet), and within 0.1
   V of each other.
   - 5V above 5.5 V: output off at once, and check R10 and R11. This feeds the Nano directly.
   - 5V missing: the voltage goes from R19 through F1, Q1, U3 and L1 to D4. Follow it. Supply at its limit:
     output off, back to step 2.
5. **24 V.** Output off, the cable out of J4. Set 24 V, limit 0.1 A, and repeat step 3 with 24 V. Then plug
   in, output on: 5V reads as in step 4, and the supply shows less current than at 12 V. Output off, and
   set 12 V again.

## With a Nano

6. **USB alone.** Load the sketch with the Nano on the desk. Take the two field wires off the supply, and
   clip the 1 kΩ and the meter between their ends. Fit the Nano, USB in: the 5V pin on the underside reads
   4.3 to 4.9 V (calculated), and the meter under 0.5 V, my own limit: D4 keeps USB off the cable. USB
   out, 1 kΩ and meter off.
   - **0.5 V or more**: D4 leaks or is shorted.
7. **Field supply and USB together.** The cable out of J4, the wires back on the supply, 12 V, limit 0.3
   A, and step 3 again. Plug in. The supply on first, then USB: 5V stays between 4.7 and 5.5 V. The sketch
   prints `LOOP` lines that end in `ok`: the MCP2515 answers, and every frame comes back with its number.
   `us`, the time of a frame, is 330 to 500 at 250 kbit/s (calculated). That proves SPI, the reset and the
   crystal, but not U2 or the bus. Switch off.
   - `no answer`: check JP12, D10 to D13, R1, and that J3 RST reads near 5 V. `not-in-mode` or
     `nothing-back`: check Y1, C1 and C2. `us` at 650 or more: Y1 is not 16 MHz.

## Two nodes

8. **The bus, with everything off.** Join the two breakouts: 1 to 1, 2 to 2, 3 to 3, 7 to 7, 8 to 8. Leave
   4, 5 and 6 open. The supply stays on the first breakout, and both cables have passed step 2. With
   neither cable in, output on: at both breakouts 8 reads +12 V against 3 and 7, and 1 and 2 read 0 V.
   Output off, then plug in the cables and both nodes. Terminal 1 to 2 reads 60 to 65 Ω (calculated): two
   terminations.
   - About 124 Ω: one end is not terminated, or a wire is open. About 41 Ω: a third termination. Every node
     between the ends needs JP7 and JP8 cut.
9. **Frames.** Send (`s`) on this board, Receive (`r`) on the other. 12 V, limit 0.6 A, on first, then
   USB. The bus joins the grounds of both nodes: use one laptop for both, or run them from their
   batteries. Open both serial monitors first: opening one can reset its Nano. The sender's `TEC` may
   stand at up to 128 until the receiver runs, and then falls by one a frame: wait until its line ends in
   `ok`, and press `r` once more. `got` passes 1000 in under two minutes, `missed` stays at 0, both lines
   end in `ok`, and the sender's green LED flickers. Then switch off, swap the two keys, and repeat.
   - If not, read both lines. This is what I expect from the rules of CAN, not a measurement:

     | Sender | Receiver | Look at |
     | --- | --- | --- |
     | `no-ack`, TEC at 128 | `silent` | the sender works, and nobody hears it: a wire open, 1 and 2 swapped, or the other node's 5V or U2 |
     | `no-ack` or `bus-off` | `garbled` | the second word of both lines: the bit rates differ. If they are the same: the receiver hears, but cannot answer. Check its U2, and that J3 SLT is low |
     | `bus-off` | any | the sender does not read back what it sends: 1 and 2 shorted, U2, or its 5V. Do the test below |
     | `blocked` or `not-in-mode` | any | something holds the bus, or U2 says so. Do the test below. If the word stays to the end, press `l`: Loop `ok` means this board's U2, anything else step 7 |
     | any | `not-in-mode` | the same, with the receiver's J4 unplugged and `s` on it |
     | `ok` | `missed` | the receiver lost frames. EFLG at 80: it read too slowly |
     | `errors` that stays | any | TEC or REC does not come back to 0: 5V on both nodes, the plugs, the terminations |

     **The test:** switch off, take the other node's cable out at its breakout, and send again. `no-ack`
     now: it is the other node or its cable. The same word: switch off, unplug J4, and send on USB alone,
     with the 5V pin at 4.5 V or more: `no-ack` is the breakouts or this cable, the same word is this
     board. Below 4.5 V this says nothing, because U2 may be off.

     **One missing termination does not show here** on a short cable. Only the 60 to 65 Ω of step 8 prove
     both.
10. **The lines on the oscilloscope.** Its ground on terminal 3: it is earthed, and so is GND from now on.
    At rest terminals 1 and 2 sit at 2.0 to 3.0 V. During a frame 1 goes to 2.75 to 4.5 V, 2 to 0.5 to
    2.25 V, and the difference is 1.5 to 3 V (sheet). The shortest pulse is 4 µs. 2 or 8 µs: the wrong
    key, or Y1 is not 16 MHz.
    - One line does not move: check JP1 or JP2, and U2. In both cases take the oscilloscope off.

## At its limits

11. **The field supply at its load.** Switch off, and take the second node's cable out at its breakout.
    Take the Nano out, and put the 22 Ω, on the two wires and clear of the board, from the socket 5V to the
    socket GND between RST and VIN. 12 V, limit 0.3 A, for 30 minutes: about 0.23 A in the resistor, and
    0.13 A from the supply (both calculated). 5V stays at 4.7 V or more, and U3, F1, Q1 and R19 on the
    underside stay under 85 °C, my own limit. Then output off, the cable out of J4 and out of its breakout,
    24 V, output on: at both breakouts 8 reads +24 V against 3 and 7, and 1 and 2 read 0 V. Output off, the
    cable in again, and once more. Switch off, let it cool, and take the resistor off.
    - 5V falls away and comes back after cooling: F1 trips. Write down the current and the room
      temperature, and load the board less.
12. **The bus.** The cable out, 12 V, and the feed proved as in step 8. Then both Nanos in, and both nodes
    on. Send on one, Receive on the other, then key `5` on both: 500 kbit/s, 200 frames a second. When the
    sender's line ends in `ok`, press `r` once more. For 30 minutes `missed` stays at 0, 5V stays at 4.7 V
    or more on both, and U2 under 85 °C.
    - `missed` climbs with TEC and REC at 0: the receiving sketch is too slow. TEC or REC above 0: go back
      to 250 kbit/s, and check the cable and the terminations.

**On a Slice: never with contact 8 wired.** The cable would feed the Slice's 5 V and, back through its
regulator, the 12 V of the whole stack. Take R19 off first, or use a cable without wire 8, and measure that
contact 8 is dead. Then, with a Slice from the list [On a BREAD Slice](../README.md#on-a-bread-slice) that
has passed its own page, on the bench supply, J3 at the end where that Slice's Nano has its USB, repeat
that Slice's e-stop step: it must work as before.

**After any wrong feed:** everything off, unplug J4, and measure terminal 1 to 2 as in step 2. If it is not
122 to 127 Ω, replace Rt1 and Rt2. Then the three rows for Q1 in step 2, and only then steps 4 and 7.

**A board that passes this page is still not ready for** 28.8 V, plugging in live, USB and 24 V together, a
reversed feed under power, 40 °C or more, more than two nodes, a long cable, 1 Mbit/s, nodes on separate
supplies (nothing is isolated), or a stack on a Loaf. Also not tested: the cable's E-stop and SYNC, SLT and
INT. The README's [bench list](../README.md#bench-bring-up) has the plug-in current and the supply's
corners.

## Results

Write the values here, then make a [bench
record](https://github.com/feastorg/bread-infra/blob/main/spec/slice/bench-records.md) with the board's
stamp, both nodes, the sketch's commit and the instruments.

| What (step first) | Expected | Read | Date |
| --- | --- | --- | --- |
| Board's stamp, second node, sketch, instruments |  |  |  |
| 2: 1 to 2 / 8 to the others | 122 to 127 Ω / above 10 kΩ |  |  |
| 2: terminal 8 to D2's band / swapped / terminal 3 to 8 | 0.4 to 0.8 V / open / open |  |  |
| 4: 5V / current at 12 V | 4.7 to 5.5 V / under 0.05 A |  |  |
| 5: 5V at 24 V | 4.7 to 5.5 V |  |  |
| 6: 5V on USB / contact 8 over 1 kΩ | 4.3 to 4.9 V / under 0.5 V |  |  |
| 8: 1 to 2, two nodes | 60 to 65 Ω |  |  |
| 9: frames missed of 1000, each way | 0 |  |  |
| 10: 1 / 2 during a frame | 2.75 to 4.5 V / 0.5 to 2.25 V |  |  |
| 11: lowest 5V / hottest part, 12 V and 24 V | 4.7 V or more / under 85 °C |  |  |
| 12: frames missed / lowest 5V / U2 | 0 / 4.7 V or more / under 85 °C |  |  |
| 3 and 7: as written | yes |  |  |
