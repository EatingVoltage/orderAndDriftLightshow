#pragma once
// Pins, limits, what's fitted, the start mode. Wiring: WIRING.md (keep the two in step).

// ── Pins (RP2350-Zero) ──────────────────────────────────────────────────────
#define PIN_STRIP_L    2    // → 74AHCT125 1A → 220 Ω → left column DATA
#define PIN_STRIP_C    3    // → 2A → centre column
#define PIN_STRIP_R    4    // → 3A → right column
#define PIN_BTN1       5    // to GND, internal pull-up
#define PIN_BTN2       6    // to GND, internal pull-up
#define PIN_LED_USB    7    // 470 Ω → LED → GND
#define PIN_LED_AUDIO  8    // 470 Ω → LED → GND
#define PIN_AUDIO      26   // ADC0 — L+R summed in analog, biased at mid-rail
#define PIN_POT1       27   // ADC1 — brightness
#define PIN_POT2       28   // ADC2 — sensitivity
// GP0/GP1 stay free for a TRS MIDI in (UART0) later.

// ── Limits ──────────────────────────────────────────────────────────────────
#ifndef LEDS_PER_STRING
#define LEDS_PER_STRING 300
#endif
#ifndef MAX_BRIGHT
#define MAX_BRIGHT 200          // master cap 0..255 in DEMO/SHOW; P1 scales below it
#endif
#ifndef HANG_BRIGHT
#define HANG_BRIGHT 160         // fixed master for the HANG pattern (no pot)
#endif
#ifndef LEAD_PIXELS
#define LEAD_PIXELS 0           // 1 = a sacrificial WS2812 at the box ahead of each column (no 74AHCT125);
                                //     it shows a copy of the column's first LED
#endif
#ifndef STRIP_LIB
#define STRIP_LIB 0             // 1 = drive the strips with Adafruit NeoPixel (sequential, ≈ 27 ms a frame)
#endif
#ifndef FRAME_HZ
#define FRAME_HZ 50             // ELEMENTS' LIGHTSHOW_60HZ rate; 300 LEDs take 9 ms on the wire
#endif
#ifndef STRING_BUDGET_MA
#define STRING_BUDGET_MA 5000   // per-column current estimate cap, mA
#endif

// ── What's fitted ───────────────────────────────────────────────────────────
// A part that isn't soldered must not drive the show: an open pot pin floats and reads noise.
#ifndef USE_AUDIO
#define USE_AUDIO 1             // 0 = ignore the line in: SHOW listens to USB MIDI only
#endif
#ifndef SMOOTH_SHOW
#define SMOOTH_SHOW 0           // 1 = calm show: soft beat pulse, calm moods/palettes, slow fades, no white layer
#endif
#ifndef FITTED_BUTTONS
#define FITTED_BUTTONS 1        // 0 = ignore B1/B2 (phantom presses on GP5/GP6 switch modes by themselves)
#endif
#ifndef FITTED_POTS
#define FITTED_POTS 1           // 0 = no pots yet: fixed DEFAULT_BRIGHT, middle sensitivity
#endif
#ifndef DEFAULT_BRIGHT
#define DEFAULT_BRIGHT 120
#endif

// ── Modes ───────────────────────────────────────────────────────────────────
#define MODE_HANG 0             // install pattern: tells the columns apart, counts LEDs, finds breaks
#define MODE_DEMO 1             // built-in 120 BPM song: the show with nothing plugged in
#define MODE_SHOW 2             // the real thing: line audio + USB MIDI
#define MODE_INSTR 3            // instrument check: a colour per MIDI channel, the mix of who plays
#define MODE_COUNT 4
#ifndef START_MODE
#define START_MODE MODE_HANG
#endif
