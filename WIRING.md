# ORDER AND DRIFT LIGHTSHOW — wiring (prototype)

RP2350-Zero module, powered by USB only. Three WS2812 columns of 300 LEDs, each with its
own external 5 V supply. Wire by the **GP labels** on the module.

## Parts

| part | qty | for |
|---|---|---|
| RP2350-Zero module | 1 | |
| 74AHCT125 (or 74HCT125) + 100 nF | 1 | 3.3 V → 5 V data buffer for the strings |
| 220 Ω | 3 | one in each data line, at the box |
| 3.5 mm stereo jack (or 2× RCA) | 1 | line in |
| 10 kΩ | 2 | sum L + R to mono |
| 1 µF (film, or electrolytic + toward GP26) | 1 | AC coupling |
| 100 kΩ | 2 | bias the ADC at mid-rail |
| 1 kΩ + 10 nF | 1 + 1 | series protection + filter at the ADC pin |
| 10 kΩ linear pot (B10K) | 2 | brightness, sensitivity |
| 100 nF | 2 | pot wiper to GND (optional, steadies the reading) |
| momentary button | 2 | |
| 3 mm LED + 470 Ω | 2 + 2 | USB and AUDIO status |

## Pin map

| GP | goes to |
|---|---|
| GP2 | string **L** data → buffer 1A |
| GP3 | string **C** data → buffer 2A |
| GP4 | string **R** data → buffer 3A |
| GP5 | button **B1** (other leg to GND) |
| GP6 | button **B2** (other leg to GND) |
| GP7 | **USB** LED: GP7 → 470 Ω → LED anode, cathode → GND |
| GP8 | **AUDIO** LED: GP8 → 470 Ω → LED anode, cathode → GND |
| GP26 | audio in (mono mix, see below) |
| GP27 | pot **P1** wiper (brightness) |
| GP28 | pot **P2** wiper (sensitivity) |
| GP0, GP1 | keep free — reserved for a TRS MIDI in later |
| 5V | buffer VCC (pin 14) — this is USB 5 V |
| 3V3 | pot top ends, bias resistor |
| GND | everything's ground |

Buttons need no resistors: the firmware turns on the internal pull-ups.

## 1. String outputs (74AHCT125, DIP-14)

```
                74AHCT125
 GND ── 1 /1OE        VCC 14 ── 5V   (100 nF from pin 14 to pin 7, right at the chip)
 GP2 ── 2  1A        /4OE 13 ── GND
        3  1Y ──[220Ω]── L DATA
 GND ── 4 /2OE         4A 12 ── GND  (unused input, tie down)
 GP3 ── 5  2A          4Y 11    (leave open)
        6  2Y ──[220Ω]── C DATA
 GND ── 7  GND       /3OE 10 ── GND
        8  3Y ──[220Ω]── R DATA
                       3A  9 ── GP4
```

Each column's connector carries **DATA + GND** from the box. The column's **+5 V comes from its own
supply only and never touches the box.** The supply's GND, the strip's GND and the box's GND
all meet, so run a GND wire next to every data wire. Data enters the **bottom** of each
column (the arrow on the strip points up).

### No 74AHCT125?

The buffer only lifts the 3.3 V data to 5 V logic level. In order of effort:

1. **Direct, no parts.** GP2/3/4 → 220 Ω → DIN. Most WS2812B take 3.3 V data on a short wire,
   below spec. HANG shows whether it holds: flicker, random pixels or a dot that stops early =
   it doesn't.
2. **Sacrificial pixel**, cut from spare strip, one per column, at the box:
   ```
   5V bus ──▶|── (1N4148 / 1N400x, one diode feeds all three pixels) ── pixel 5V pad
   GND bus ───────────────────────────────────────────────────────────── pixel GND pad
   GPx ──[220Ω]── pixel DIN          pixel DOUT ──[220Ω]── column DATA
   ```
   The diode drops the pixel's supply to ≈ 4.3 V, so 3.3 V counts as a clean high for it, and its
   DOUT drives the column at ≈ 4.3 V, which the column reads as high. Use a silicon diode, not a Schottky (its
   0.3 V drop isn't enough). Build with `-D LEAD_PIXELS=1`: the firmware sends each sacrificial pixel
   a copy of its column's first LED, so the box shows what each column starts with.
3. **Any 74HCT chip at 5 V** (HCT reads 2 V as high):
   - 74HCT245: DIR (1) → 5V, /OE (19) → GND, in A1–A3 (pins 2–4), out B1–B3 (pins 18–16), unused A4–A8 → GND.
   - 74HCT125: as the 74AHCT125. 74HCT126: same pins, but the enables (1, 4, 10, 13) go to 5V.
   - 74HCT08 (AND) / 74HCT32 (OR): both inputs of a gate tied together = a buffer.
   - 74HCT04 / 74HCT14: two inverters in series per column (six inverters = three columns).
   Plain **74HC** (not HCT) works too if its VCC comes from 5V through a silicon diode (≈ 4.3 V).

## 2. Audio in: stereo jack, mixed to mono

```
 jack TIP  (L) ──[10k]──┐
                        ├──[1µF]──┬──[1k]──┬── GP26
 jack RING (R) ──[10k]──┘         │        │
                         3V3─[100k]┤      [10nF]
                         GND─[100k]┘        │
 jack SLEEVE ── GND                         GND
```

The two 10k resistors sum L and R into one signal. The 1 µF blocks DC. The two 100k resistors centre it at
1.65 V, the middle of the ADC's range. The 1k and 10 nF protect the pin and filter the input. This takes
consumer line level (-10 dBV) and pro level (+4 dBu) without changes; P2 sets how much
it reacts to.

If the PA starts to hum once everything is connected, that's a ground loop (laptop, LED supply and mixer
all share ground through the box). Put a ground-loop isolator on the audio feed.

## 3. Pots, buttons, LEDs

```
 3V3 ── pot outer leg     pot wiper ── GP27 (P1)  / GP28 (P2)   [100 nF wiper→GND optional]
 GND ── pot other leg
 GP5 ── B1 ── GND         GP6 ── B2 ── GND
 GP7 ──[470Ω]──▶|── GND   (USB)     GP8 ──[470Ω]──▶|── GND   (AUDIO)
```

If a pot works backwards, swap its two outer legs.

## First power-up

Only the module, the buffer and the strings are needed for this. Pots, buttons, LEDs and audio
can come later (until the pots are in, set `-D FITTED_POTS=0`).

1. USB only, no strings connected. Flash the firmware (`pio run -t upload`). The USB LED glows
   dimly once the computer sees the box.
2. Connect the strings with their supplies on. At boot each column fills upward for a second:
   **L red, C green, R blue**. If a colour is wrong, those strings are RGB, not GRB.
   If the order is wrong, swap the connectors.
3. Then it stays in **HANG**, the install pattern: each column in its colour, every 10th LED
   brighter, every 50th white, the last LED blinking white, a white dot climbing from the floor
   every 3 s. A dark last LED or a dot that stops early = a break at that point.
4. `pio device monitor`, then type `d` for **DEMO** (the show on a built-in 120 BPM song) or `s`
   for **SHOW** (line in + USB MIDI); `h` back to HANG. Both buttons held 1 s also steps the mode.
5. Feed audio in SHOW: the AUDIO LED follows the level. Turn P2 up until it reacts to quiet parts.
