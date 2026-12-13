// ORDER AND DRIFT LIGHTSHOW — standalone lightshow: three WS2812 columns from a mono line in + USB MIDI.
//
// The pipeline, once per frame:
//   io      strips · adc (core 1) · midi_in · panel
//   listen  Reader (audio + MIDI) or Demo (built-in song) → Sections → one listen::Music
//   show    ls::LightShow (ELEMENTS' engine: moods × palettes + the white layer) → layout → strips
// Modes: HANG (install pattern) · DEMO (built-in 120 BPM song) · SHOW (line in + USB MIDI) ·
// INSTR (instrument check: a colour per MIDI channel, show/instruments.h).
// Architecture and laws: CLAUDE.md. Wiring: WIRING.md. Decisions: .grill/lightshow-box.md.
//
// Serial (pio device monitor): h / d / s / i = mode, m / p = next mood / palette, M / P = lock or
// unlock mood / palette, x = fire a drop landing. Buttons: B1 / B2 tap = next pattern (mood) /
// palette, hold = lock or unlock. Modes change over serial only (phantom presses once cycled them).
// Status LEDs: USB = MIDI (flash on notes, blink on every clock beat), AUDIO = line-in level.
#include <Arduino.h>
#include "config.h"
#include "io/usbname.h"
#include "io/midi_in.h"
#include "io/strips.h"
#include "io/adc.h"
#include "io/panel.h"
#include "listen/music.h"
#include "listen/audio_bands.h"
#include "listen/midi_reader.h"
#include "listen/reader.h"
#include "listen/demo.h"
#include "listen/sections.h"
#include "show/lightshow.h"
#include "show/layout.h"
#include "show/hang.h"
#include "show/instruments.h"

static Strips           strips;
static ls::LightShow    show;
static ls::Bar          bar;
static listen::Reader   reader;
static listen::Demo     demo;
static listen::Sections sections;
static uint8_t          mode = START_MODE;
static bool             dropTest = false;           // serial 'x'
static bool             audioDebug = false;         // serial 'a': 10 lines/s of raw line-in numbers

static const char* const kModeName[MODE_COUNT] = { "HANG", "DEMO", "SHOW", "INSTR" };

static void setMode(int m) {
    const uint8_t was = mode;
    mode = (uint8_t)(((m % MODE_COUNT) + MODE_COUNT) % MODE_COUNT);
    // Leaving HANG: jump to a fresh mood + palette, not 20 s of the boot mood (BREATHING).
    if (was == MODE_HANG && mode != MODE_HANG) { show.nudgeMood(); show.nudgePalette(); }
    Serial.printf("mode %s\n", kModeName[mode]);
}

// Exactly one reader of Serial: this.
static void serialCommands() {
    while (Serial.available() > 0) {
        switch (Serial.read()) {
            case 'h': setMode(MODE_HANG); break;
            case 'd': setMode(MODE_DEMO); break;
            case 's': setMode(MODE_SHOW); break;
            case 'i': setMode(MODE_INSTR); break;
            case 'm': show.nudgeMood(); break;
            case 'p': show.nudgePalette(); break;
            case 'M': show.toggleMoodLock(); break;
            case 'P': show.togglePaletteLock(); break;
            case 'x': dropTest = true; break;
            case 'a': audioDebug = !audioDebug; break;
            default: break;
        }
    }
}

static void panelEvents(uint32_t now) {
    switch (panel::poll(now)) {
        case panel::B1_TAP:    show.nudgeMood();          break;
        case panel::B2_TAP:    show.nudgePalette();       break;
        case panel::B1_LONG:   show.toggleMoodLock();     break;
        case panel::B2_LONG:   show.togglePaletteLock();  break;
        // BOTH_LONG does nothing: phantom presses cycled the modes mid-show. Modes: serial h/d/s.
        default: break;
    }
}

// ch16 cues (only ever set with -D MIDI_CUES). Latching picks become locks.
static void takeCues() {
    auto& c = listen::midi::s.cue;
    if (c.mood >= 0) { show.forceMood_    = (uint8_t)(c.mood % ls::MOOD_COUNT); c.mood = -1; }
    if (c.pal  >= 0) { show.forcePalette_ = (uint8_t)(c.pal  % ls::PAL_COUNT);  c.pal  = -1; }
    if (c.toAuto)    { show.forceMood_ = ls::AUTO; show.forcePalette_ = ls::AUTO; c.toAuto = false; }
}
// Held cues over the rendered bar; returns the engine master to use.
static uint8_t heldCues(uint8_t master, uint32_t now) {
    const auto& c = listen::midi::s.cue;
    if (c.blackout) return 0;
    if (c.strobe) { bar.fill((now % 80u) < 25u ? 255 : 0); return 255; }
    if (c.white)  { bar.fill(255); return 255; }
    return master;
}

void setup() {
    // USB identity first, then MIDI, then Serial — or the composite locks CDC-only (midi_in.h).
    usbname::apply();
    midi_in::begin({ listen::midi::onNoteOn, listen::midi::onNoteOff, listen::midi::onCC,
                     listen::midi::onPressure, listen::midi::onPolyPressure,
                     listen::midi::onClock, listen::midi::onStart });
    Serial.begin(115200);

    panel::begin();
    static const uint8_t pins[Strips::S] = { PIN_STRIP_L, PIN_STRIP_C, PIN_STRIP_R };
    strips.begin(pins);
    hang::bootSweep(strips);
    show.begin();
}

void loop() {
    const uint32_t now = millis();
    midi_in::poll();
    serialCommands();
    panelEvents(now);

    static uint32_t lastFrame = 0;
    if (now - lastFrame < 1000u / FRAME_HZ) return;
    float dt = (now - lastFrame) * 0.001f;
    if (dt > 0.1f) dt = 0.1f;
    lastFrame = now;

    listen::Music m;
    if (mode == MODE_HANG) {
#if defined(STATIC_TEST)
        // Diagnostic: the SAME frame (HANG at a fixed time, no dot motion, no blink) re-sent every
        // frame — bit-identical data at 50 Hz. Any flicker now is the wire, not the content.
        hang::render(strips, 500u);
        strips.flush(HANG_BRIGHT);
#elif defined(FREEZE_TEST)
        // Diagnostic: send the HANG pattern for 2 s, then NOTHING — the data lines stay low and the
        // LEDs must hold their last colour. Any change after that is not coming from the box.
        static uint32_t frames = 0;
        if (frames < 2u * FRAME_HZ) { frames++; hang::render(strips, now); strips.flush(HANG_BRIGHT); }
#else
        hang::render(strips, now);
        strips.flush(HANG_BRIGHT);
#endif
    } else if (mode == MODE_INSTR) {
        reader.read(m, now, dt);
        instruments::render(bar, m, now, dt);
        layout::mirror(bar, strips);
        strips.flush(panel::brightness());
    } else {
        if (mode == MODE_DEMO) demo.read(m, now, dt);
        else                   reader.read(m, now, dt);
        sections.update(m);
        if (dropTest) { m.section = listen::Section::DROP; m.sectionChanged = true; dropTest = false; }
        takeCues();
        if (!listen::midi::s.cue.freeze) show.update(bar, m);
        const uint8_t eng = heldCues(show.master(), now);
        layout::mirror(bar, strips);
        strips.flush((uint8_t)((uint32_t)eng * panel::brightness() / 255u));
    }

    // status LEDs, what comes in (whether or not the show uses it):
    //   USB   off = no MIDI · faint = clock running, with a blink on every beat · full flash = notes / CC
    //   AUDIO off = no signal on the line in · on = follows its level (also with USE_AUDIO 0)
    const auto& ms = listen::midi::s;
    uint8_t usbV = 0;
    if (midi_in::mounted()) {
        if (listen::recent(ms.lastActMs, now, 40u))              usbV = 255;
        else if (listen::recent(ms.lastTickMs, now, 500u))
            usbV = listen::recent(ms.lastBeatMs, now, 80u) ? 120 : 12;
    }
    const auto& ao = listen::audio::out;
    panel::leds(usbV, ao.present ? (uint8_t)(20 + 235.f * ao.level) : 0);

    // one status line per second
    static uint32_t lastLog = 0;
    if (now - lastLog >= 1000u) {
        lastLog = now;
        Serial.printf("%s | audio %s lvl %.2f raw %.4f dc %.0f hits K%lu S%lu H%lu | midi notes %lu %s | "
                      "%s%s / %s%s energy %.2f %s | P1 %.2f P2 %.2f | btn %d%d | mA %lu/%lu/%lu | ovr %lu\n",
                      kModeName[mode],
                      ao.present ? "ON " : "off", (double)ao.level, (double)ao.rawPeak, (double)ao.dc,
                      (unsigned long)ao.kicks, (unsigned long)ao.snares, (unsigned long)ao.hats,
                      (unsigned long)ms.notesIn, listen::recent(ms.lastTickMs, now, 500u) ? "clock" : "-",
                      ls::kMoodSym[show.playingMood()], show.forceMood_ != ls::AUTO ? "*" : "",
                      ls::kPalSym[show.playingPalette()], show.forcePalette_ != ls::AUTO ? "*" : "",
                      (double)show.energy(), show.idle() ? "idle" : listen::kSectionName[(int)m.section],
                      (double)adc::g.pot1, (double)adc::g.pot2,
                      (int)panel::rawDown1(), (int)panel::rawDown2(),
                      (unsigned long)strips.lastMa[0], (unsigned long)strips.lastMa[1],
                      (unsigned long)strips.lastMa[2], (unsigned long)adc::g.overruns);
        // INSTR: who is sounding — channel, name, level, keys held
        if (mode == MODE_INSTR) {
            Serial.print("INSTR");
            bool any = false;
            for (int c = 0; c < 16; c++) {
                if (m.chLevel[c] <= 0.f) continue;
                Serial.printf(" | ch%d %s %.2f held %d", c + 1, instruments::kInst[c].name,
                              (double)m.chLevel[c], (int)m.chHeld[c]);
                if (m.chPressure[c] > 0.f) Serial.printf(" press %.2f", (double)m.chPressure[c]);
                any = true;
            }
            Serial.println(any ? "" : " | nothing sounding");
        }
    }

    // serial 'a': what the line in sees, un-normalised, 10 lines a second (bring-up). Envelopes are
    // fractions of full scale; the show ignores the line in when USE_AUDIO is 0, the analysis doesn't.
    static uint32_t lastDbg = 0;
    if (audioDebug && now - lastDbg >= 100u) {
        lastDbg = now;
        const auto& as = listen::audio::s;
        Serial.printf("A dc %.0f all %.4f bass %.4f mid %.4f high %.4f K%lu S%lu H%lu %s P2 %.2f snare %.4f top %.4f ovr %lu\n",
                      (double)as.dc, (double)as.eA, (double)as.eB, (double)as.eM, (double)as.eH,
                      (unsigned long)ao.kicks, (unsigned long)ao.snares, (unsigned long)ao.hats,
                      ao.present ? "on" : "off", (double)adc::g.pot2, (double)as.eS, (double)as.eT,
                      (unsigned long)adc::g.overruns);
    }
}

// ── core 1: the ADC and the audio bands ─────────────────────────────────────
void setup1() { listen::audio::begin(); adc::begin(); }
void loop1()  { adc::run(listen::audio::sample, listen::audio::tick); }   // never returns
