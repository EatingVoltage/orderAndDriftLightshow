# ORDER AND DRIFT LIGHTSHOW

`orderAndDriftLightshow` (formerly BLINKY LIGHTS; the folder is still `blinkyLights`).
Standalone lightshow box by eatingVoltage: an RP2350-Zero (the module ELEMENTS SYNTH uses) drives
three WS2812 columns (L / C / R, 300 LEDs each, data in at the floor) from a mono line input and
USB MIDI. For the owner's own DAW live sets first. Decisions and why: [.grill/lightshow-box.md](.grill/lightshow-box.md).
Wiring: [WIRING.md](WIRING.md). Hand-soldering, stage by stage: [BUILDING.md](BUILDING.md).
Module: Waveshare RP2350-Zero (ELEMENTS' footprint "RP2350-ZERO-SMD"); analog pins on one edge,
digital on the other, and the pin plan keeps it that way.

```bash
pio run                 # build
pio run -t upload       # build + flash
pio device monitor      # one status line per second; type h/d/s, m/p, M/P, x, a (raw line-in, 10/s)
```

## Layout — three layers, one interface

```
src/main.cpp        the pipeline, modes, serial commands, status line
src/config.h        pins, limits, what's fitted, the start mode
src/io/             hardware only — knows nothing about music
    strips.h        3× WS2812, PIO + DMA on pio0, gamma + master + per-column current cap
    adc.h           core 1: ADC round-robin (audio 32 kHz, P1, P2), never returns
    midi_in.h       USB-MIDI transport (Adafruit_USBD_MIDI + MIDI Library)
    panel.h         buttons, status LEDs, what the pots mean
    usbname.h       names the CDC function (copied from ELEMENTS)
    usblock.h       the USB lock around MIDI reads (copied from ELEMENTS)
src/listen/         what the music is doing → listen::Music
    music.h         THE interface: one struct per frame, the only thing the show reads
    audio_bands.h   core 1: bands + onsets from the line in
    midi_reader.h   what notes mean: drums, melody, clock, ch16 cues
    reader.h        merges audio + MIDI into Music (per-voice MIDI override)
    demo.h          a built-in 120 BPM song with the electronic arc, fills Music like the reader
    sections.h      GROOVE / BREAK / BUILD / DROP — stub, always GROOVE (next feature)
src/show/           what the light does
    lightshow.h     ELEMENTS' lightshow engine, ported: moods × palettes + the white layer
    layout.h        the engine's one bar → the three columns (MIRROR today)
    hang.h          the install pattern + the boot sweep
    instruments.h   INSTR mode: a colour per MIDI channel, the mix of who plays
```

## Laws — breakage here is silent

- **The show reads only `listen::Music`.** A new input fills more of Music; it never reaches into
  the show. A new look reads Music; it never reads an input.
- **Core 1 owns the ADC.** Never call `analogRead()` on core 0: the round-robin's channel order
  breaks. Pots are read through `adc::g` / `panel::`.
- **USB order in `setup()`: `usbname::apply()` → `midi_in::begin()` → `Serial.begin()`.** MIDI after
  Serial and the composite locks CDC-only; MIDI never appears.
- **Every MIDI read holds `usb::Lock`** (`midi_in::poll()`). Without it the USB soft IRQ can
  deadlock core 0 mid-claim (found in ELEMENTS).
- **Master is applied before gamma** (`strips.h`, ELEMENTS' `_ws2812_grb` order). The engine's master
  pulse and white-layer levels are tuned to it; flip the order and every look changes.
- **The engine's per-frame constants were tuned at ELEMENTS' 25 Hz.** In `lightshow.h` they go
  through `pf(k, dt)`; a new one that skips it changes speed with `FRAME_HZ`.
- **Exactly one reader of `Serial`**: `serialCommands()` in main.cpp.
- **No ch16 cues by default** (`MIDI_CUES`). The DAW sends ALL its MIDI; a track on ch16 would
  strobe or black out the show mid-song.
- **USB naming** (global rule): product `ORDER AND DRIFT LIGHTSHOW` in platformio.ini AND the CDC
  function `ORDER AND DRIFT LIGHTSHOW USB Serial` in `io/usbname.h`. Rename both together. TinyUSB
  copies USB strings into a 32-char buffer: the product must stay ≤ 32, and the 36-char CDC name is
  served whole by `usbname.h` through `-Wl,--wrap=tud_descriptor_string_cb` (platformio.ini).
- **Header-only modules, one translation unit** (main.cpp includes everything). `midi_in.h` defines
  globals; including it from a second .cpp is a duplicate-symbol link error.

## Modes

| mode | what | for |
|---|---|---|
| HANG | each column its own colour, LEDs counted from the floor, last LED blinks, a dot climbs | hanging and wiring the columns |
| DEMO | the show driven by a built-in 120 BPM song (groove → break → build → drop) | seeing the show with nothing plugged in |
| SHOW | the show driven by the line in + USB MIDI | gigs |
| INSTR | a colour per MIDI channel; the columns show the mix of who sounds (held keys hold, pressing deeper lifts, ~1 s fade after; ch2 = Osmose, its MPE merged onto ch2 by the mioXL), a note-on marks its pitch in its channel's colour (`show/instruments.h`) | checking which instrument sends what |

`-D START_MODE` picks the boot mode (INSTR today, for the instrument check). Switch live with serial `h`/`d`/`s`/`i` only: both buttons
held no longer switches modes (phantom presses once cycled them mid-show).

## Build switches added for the first live setup (platformio.ini)

| switch | today | what |
|---|---|---|
| `USE_AUDIO` | 0 | 0 = SHOW reads USB MIDI only, the line in is ignored |
| `SMOOTH_SHOW` | 1 | calm show: soft pulse per quarter from the clock plus a swell on MIDI drums and melody notes, only AURORA / BREATHING / CHORD_WAVES and 7 harmonious palettes, long dwells, 6 s auto fades (buttons / `m` `p`: 1 s), energy eased over ~1 s, no white layer |
| `FITTED_BUTTONS` | 1 | B1 tap = next pattern (mood), B2 tap = next palette, hold 1 s = lock; a tap needs ≥ 50 ms held (GP5/GP6 once fired phantom presses; raw state in the status line as `btn`) |
| `STRIP_LIB` | 0 | 1 = Adafruit NeoPixel drives the strips instead of our PIO+DMA (A/B test; needs `FRAME_HZ=30`) |
| `FREEZE_TEST` / `STATIC_TEST` | off | strip diagnostics in HANG: stop sending after 2 s / re-send one bit-identical frame |

The strip driver runs the PIO at an **integer** divider (150 MHz / 19 → 789 kHz) with the 3/3/4 timing;
a fractional divider jitters every bit. Live, the box hangs on the mioXL USB host port 7; open items: [todo.md](todo.md).
**Building inside this folder fails** (the path has a double space and `&`): build a copy in a plain path.

## The show engine (show/lightshow.h)

Ported from ELEMENTS SYNTH `src/lightshow.h`; keep the two recognisably alike, so ideas move both
ways. Moods (motion) and palettes (colour) are independent axes with true crossfades; selection is
energy-weighted with dwell and hold; idle drifts to ambient. **The white layer** (`overlay()`) paints
events on top of the blended mood: kick flash / strobe / ring / palette pop, hat glitter, snare
sparks, melody shooting stars, cymbal streaks, and the drop's landing burst with its hard cut.
What changed and what was left behind is listed at the top of the file.

## Next, in order (from the grill)

1. **Sections** (`listen/sections.h`): BREAK after 4+ bars without a kick, BUILD, DROP on the first
   kick after, on a bar line. A false drop is worse than a missed one. DEMO plays this arc, so it can be
   tested with nothing plugged in; `x` on serial fires a landing by hand.
2. **Drums from any channel** (`midi_reader.h` `drumVoice()`): the set sends all MIDI with no
   setup, so learn per channel what behaves like drums.
3. **Per-column looks** (`show/layout.h`): today all three columns mirror one bar.
4. Open: cable runs at venues (plain buffered lines ≤3 m vs RS-485 per line), name, enclosure.
