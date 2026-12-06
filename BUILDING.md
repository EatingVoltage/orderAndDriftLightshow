# ORDER AND DRIFT LIGHTSHOW — hand-soldering the prototype

Perfboard, point-to-point wiring. Each stage ends with a test, and the LED outputs come first,
so the columns light up before the rest is built. Parts list and the circuits in detail:
[WIRING.md](WIRING.md).

Unplug USB while soldering. Check every joint for bridges before powering up.

## 0. Board plan

The RP2350-Zero has all the analog pins on one edge and all the digital ones on the other. The
board keeps them apart: audio on the left, LED data on the right.

```
                    USB-C  (overhangs the board edge)
                  ┌────────────────┐
     5V bus  ◄────┤ 5V         GP0 ├      (free: TRS MIDI later)
     GND bus ◄────┤ GND        GP1 ├      (free)
     3V3 bus ◄────┤ 3V3        GP2 ├────► 74AHCT125 pin 2  → L
                  ┤ GP29       GP3 ├────► 74AHCT125 pin 5  → C
   P2 wiper ─────►┤ GP28       GP4 ├────► 74AHCT125 pin 9  → R
   P1 wiper ─────►┤ GP27       GP5 ├◄──── B1 → GND
   audio in ─────►┤ GP26       GP6 ├◄──── B2 → GND
                  ┤ GP15       GP7 ├────► 470 Ω → LED USB → GND
                  ┤ GP14       GP8 ├────► 470 Ω → LED AUDIO → GND
                  └─GP13 ··· GP9───┘      (bottom row unused)
   ANALOG SIDE (left)                     DIGITAL SIDE (right)
   jack · 10k ×2 · 1 µF · 100k ×2 ·       74AHCT125 socket · 220 Ω ×3 ·
   1k · 10 nF · pot wires                 3 output connectors · button/LED wires
```

Confirm the edge labels against your module's silkscreen before soldering. The firmware goes by
GP number, so a module with another layout only moves the wires.

## 1. Module on headers

1. Solder the two 9-pin male headers to the module's long edges. Skip the bottom 5-pin row.
2. Push female headers onto those pins, set the module on the perfboard with the USB-C past the
   board edge, and solder the female headers while the module holds them straight.
3. The module now lifts out for reflashing or swapping.

## 2. Power buses

1. Run three buses from the module's pins: **5V**, **3V3**, **GND**. Bare tinned wire along a row works.
2. **Test, unpowered:** continuity 5V–GND and 3V3–GND must NOT beep.
3. **Test, powered:** plug USB. 5V bus ≈ 4.7–5.1 V, 3V3 bus ≈ 3.3 V.

## 3. Flash

1. Hold the module's BOOT button, plug USB, release. It shows up as a drive.
2. `pio run -t upload` from the project folder.
3. `pio device monitor`: one line per second starting with `HANG`. The module and firmware are good.

## 4. LED outputs — today's goal

**No 74AHCT125?** Wire GP2/3/4 → 220 Ω → DATA directly, do steps 6 and 9 below, and see how HANG
looks. If a column flickers or stays dark, use a sacrificial pixel or another 74HCT chip
([WIRING.md](WIRING.md), "No 74AHCT125?").

1. DIP-14 socket on the digital side. Note where pin 1 is (the notch end).
2. Pin 14 → 5V bus. Pin 7 → GND bus. **100 nF from pin 14 to pin 7, at the socket, short legs.**
3. Pins 1, 4, 10, 13 → GND (they enable the outputs). Pin 12 → GND (unused input).
4. GP2 → pin 2. GP3 → pin 5. GP4 → pin 9.
5. Pin 3 → 220 Ω → **L** DATA. Pin 6 → 220 Ω → **C** DATA. Pin 8 → 220 Ω → **R** DATA.
   Put the resistors at the chip end.
6. Each output connector carries **DATA + GND** only. If you use the strips' 3-pin JST pigtails,
   cut the box-side **+5V** wire short and insulate it. The column's 5 V comes from its own supply,
   never from the box. Go by the strip's print (5V / DIN / GND), not the wire colours.
7. **Test, chip out:** socket pin 14 = 5 V, pin 7 = 0 V; pins 1, 4, 10, 12, 13 beep to GND.
8. Insert the 74AHCT125, pin 1 at the notch.
9. **Test:** one column, its supply on, connected to its output. Reset the box: the column fills
   upward, then shows the HANG pattern. Then all three: **L red, C green, R blue**.
   - The top LED blinks white and the white dot climbs the full height: the whole run works.
   - Wrong colour on a column: that strip is RGB, not GRB.
   - Colours in the wrong places: connectors swapped.
   - Dark: the cable must enter the strip at **DIN** (the arrows point away from it); GND
     must be joined; check chip orientation. With data running, the chip's output pin reads
     roughly 1 V on a multimeter; 0 V means no data is reaching that input.

## 5. Status LEDs and buttons

1. GP7 → 470 Ω → LED long leg; short leg (flat side) → GND. Same for GP8.
2. GP5 → B1 → GND. GP6 → B2 → GND. No resistors (the firmware enables pull-ups).
3. **Test:** the USB LED glows dimly while plugged into the computer. Hold both buttons 1 s: the
   serial line prints `mode DEMO`. Tap B1: the mood name in the status line changes.

## 6. Pots

1. Each pot: one outer leg → **3V3**, the other → GND. **Never 5V**: the ADC pins take 3.3 V max.
2. Wipers (middle legs): P1 → GP27, P2 → GP28. Optional 100 nF from each wiper to GND at the board.
3. **Test:** turn each pot; `P1` and `P2` in the status line sweep 0.00 → 1.00. Backwards: swap
   the outer legs. In DEMO, P1 dims the columns.

Until the pots are in, build with `-D FITTED_POTS=0` (platformio.ini); otherwise the open pins float
and brightness jumps around.

## 7. Audio in (analog side, short wires, away from the data lines)

1. Find the jack's Tip, Ring and Sleeve lugs with a meter and a plugged-in cable. Lug order varies by jack.
2. Tip → 10k → node **S**. Ring → 10k → node **S**. Sleeve → GND.
3. Node S → 1 µF → node **A**. Electrolytic: **+ leg to A** (A sits at 1.65 V, S at 0 V).
4. Node A → 100k → 3V3. Node A → 100k → GND.
5. Node A → 1k → GP26. **10 nF from GP26 to GND, right at the header pin.**
6. **Test, silent:** GP26 reads ≈ 1.65 V (1.5–1.8). 0 V or 3.3 V means a bias resistor is missing.
   Status line: `audio off`.
7. **Test, music:** play into the jack, type `s` for SHOW. The AUDIO LED follows the level, the
   line says `audio ON`, and the K/S/H counters climb. Turn P2 up until it reacts to quiet parts.

## 8. Before the gig

- `mA` in the status line is each column's estimated draw. Set `STRING_BUDGET_MA` to what each
  column's supply gives.
- Strain-relieve every cable at the board (cable tie through the perfboard), so a pulled cable
  doesn't rip off a joint.
- Set `START_MODE=2` (SHOW) once the hang is done.
