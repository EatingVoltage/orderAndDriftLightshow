# ORDER AND DRIFT LIGHTSHOW

eatingVoltage

A standalone lightshow box. It drives three columns of WS2812 LEDs from a line input and USB MIDI.

| | |
|---|---|
| **[WIRING.md](WIRING.md)** | Parts, pin map and the circuits |
| **[BUILDING.md](BUILDING.md)** | Hand-soldering the prototype, stage by stage, with a test after each stage |
| **[CLAUDE.md](CLAUDE.md)** | How the firmware is laid out, and the rules that keep it working |

**Status: prototype.** The LED outputs and USB work. The controls and the audio input are
still being brought up.

---

## What it is

Three vertical LED columns, left, centre and right, have 300 LEDs each. A small box drives
them. Connect a laptop to the box over USB and a line out to its audio jack. The box listens to
the music and turns it into light: the kick, snare and hats, plus the notes and clock of the MIDI
the DAW sends. The DAW only has to send the box its MIDI; nothing else needs setting up.

The look comes from the ELEMENTS SYNTH lightshow. **Moods** set how the light moves and
**palettes** set its colours. Each one crossfades on its own, picked by how much energy the music
has, and the show drifts to a slow ambient look when the music stops. A **white layer** on top
paints single events: flashes on the kick, glitter on the hats, sparks on the snare, shooting stars
for melody notes and a burst when a drop lands.

---

## Controls

| Control | Does |
|---|---|
| **P1** (pot) | Brightness |
| **P2** (pot) | Sensitivity: how quiet a signal the audio input still reacts to |
| **B1** (button) | Tap: next mood · hold 1 s: lock the mood (hold again to unlock) |
| **B2** (button) | Tap: next palette · hold 1 s: lock the palette (hold again to unlock) |
| **B1 + B2** held 1 s | Next mode |
| **USB** LED | Dim: connected · brighter: MIDI clock arriving · flash: MIDI notes |
| **AUDIO** LED | Follows the level at the audio input |

## Modes

| Mode | Shows | For |
|---|---|---|
| **HANG** | Each column in its own colour (L red, C green, R blue). Every 10th LED is brighter, every 50th is white, the top LED blinks and a white dot climbs from the floor | Hanging and wiring the columns. A dark top LED or a dot that stops early shows where the break is |
| **DEMO** | The show running on a built-in 120 BPM song: groove, break, build, drop | Seeing the show with nothing plugged in |
| **SHOW** | The show running on the line input and USB MIDI | Gigs |

---

## Hardware

- Waveshare RP2350-Zero module, powered over USB
- 3 × WS2812 columns of 300 LEDs, each with its own 5 V supply. Only data and GND come from the box
- 3.5 mm stereo line in, mixed to mono in hardware
- 2 pots, 2 buttons, 2 status LEDs
- A 74AHCT125 to bring the data up to 5 V, or no chip at all with one spare WS2812 per column at
  the box (`LEAD_PIXELS`)

All of it is in [WIRING.md](WIRING.md).

## Build and flash

[PlatformIO](https://platformio.org/):

```bash
pio run -t upload       # build + flash (the first time: hold BOOT while plugging in USB)
pio device monitor      # one status line per second
```

Serial commands: `h` / `d` / `s` switch to HANG / DEMO / SHOW · `m` / `p` next mood / palette ·
`M` / `P` lock or unlock them · `x` fires a drop landing · `a` turns on ten lines a second of
raw audio numbers from the line input.

Build options are listed in [platformio.ini](platformio.ini):

| Option | Sets |
|---|---|
| `START_MODE` | The mode at power-up: 0 HANG · 1 DEMO · 2 SHOW |
| `LEDS_PER_STRING` | LEDs per column |
| `MAX_BRIGHT` | Brightness cap in DEMO and SHOW; P1 dims below it |
| `STRING_BUDGET_MA` | Current cap per column, in mA: set it to what each column's supply can deliver |
| `LEAD_PIXELS` | 1 = one spare WS2812 at the box per column, used instead of the 74AHCT125 |
| `FITTED_POTS` | 0 = no pots soldered yet: fixed brightness and sensitivity |
| `MIDI_CUES` | Lets notes on MIDI channel 16 fire light cues. Off by default: a DAW sends all its MIDI, and a track that happens to be on channel 16 would fire them mid-song |

Over USB the box shows up as `ORDER AND DRIFT LIGHTSHOW` (MIDI) and
`ORDER AND DRIFT LIGHTSHOW USB Serial`.

---

## License

GPL-3.0, see [LICENSE](LICENSE). The lightshow engine in `src/show/lightshow.h` is ported from
ELEMENTS SYNTH by eatingVoltage.
