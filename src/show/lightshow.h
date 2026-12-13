#pragma once
// LIGHTSHOW — ported from ELEMENTS SYNTH src/lightshow.h (its GP29 bar engine). Core 0 only.
//
// Came over as it is in ELEMENTS:
//   · MOODS (motion) and PALETTES (colour), two independent axes, each with a true crossfade.
//   · energy-weighted selection (kAffinity / kPalAffinity) with dwell and hold; idle → ambient.
//   · the master PULSE (cap/2 → cap with musical loudness).
//   · THE WHITE LAYER: overlay() paints events additively ON TOP of the blended mood — kick
//     flash / strobe / ring / palette pop, hat glitter, snare sparks, melody shooting stars,
//     cymbal streaks (lerped toward white, so they read over bright moods), and the drop's landing
//     burst, which hard-cuts mood and palette underneath it (a drop is a new section).
// Changed:
//   · sample() reads listen::Music, not the synth. No chord engine: tension is the same interval
//     score over the last four melody notes; energy is loudness + hit density + note density + tempo.
//   · mood switches want a phrase edge (every 8 bars of clock) or a section change, not chord changes.
//   · per-frame constants were tuned at ELEMENTS' 25 Hz; pf() keeps that feel at any frame rate.
// Gone (ELEMENTS-only): RING_MIRROR (mirrors its panel), side zones / rims, STORM, AIR gravity,
//   the palette sequence walk, and the drop's build + count-in (ELEMENTS books its drops ahead;
//   here they're detected, so only the landing remains — land()).
//
// Renders ONE bar of N = LEDS_PER_STRING, index 0 = the strip's start (the floor). show/layout.h
// puts it on the three columns.
#include <Arduino.h>
#include <math.h>
#include <string.h>
#include "../config.h"
#include "../listen/music.h"

namespace ls {

static constexpr int      N          = LEDS_PER_STRING;
static constexpr int      N_PART     = 64;       // shared particle pool
static constexpr int      N_STREAK   = 6;        // cymbal streak pool
#if SMOOTH_SHOW   // calm: slow fades, long stays (config.h)
static constexpr float    XFADE_SEC  = 6.0f;     // crossfade duration (mood + palette)
static constexpr uint32_t DWELL_MS   = 90000;    // min time on one mood
static constexpr uint32_t HOLD_MS    = 180000;   // force a mood switch after a long hold
static constexpr uint32_t PAL_DWELL_MS = 120000; // min time on one palette
static constexpr uint32_t PAL_HOLD_MS  = 240000; // force a palette drift even if mood holds
#else
static constexpr float    XFADE_SEC  = 1.1f;     // crossfade duration (mood + palette)
static constexpr uint32_t DWELL_MS   = 20000;    // min time on one mood
static constexpr uint32_t HOLD_MS    = 45000;    // force a mood switch after a long hold
static constexpr uint32_t PAL_DWELL_MS = 25000;  // min time on one palette
static constexpr uint32_t PAL_HOLD_MS  = 55000;  // force a palette drift even if mood holds
#endif
static constexpr float    MANUAL_XFADE_SEC = 1.0f; // a button / serial m p: the change lands in 1 s
static constexpr uint32_t IDLE_MS    = 6000;     // silence → ambient
static constexpr uint8_t  AUTO       = 0xFF;     // forceMood_ / forcePalette_ sentinel

static constexpr int MOOD_COUNT = 12;
enum Mood {
    CHORD_WAVES = 0, PULSE_BARS, FIRE, AURORA, PARTICLE_FLOW, CHASE,
    STARS, SPARKS, RAINBOW_ARP, MATRIX, GLITCH, BREATHING
};
// per-mood energy affinity (0 calm … 1 intense) — drives weighted selection
static constexpr float kAffinity[MOOD_COUNT] = {
    0.30f, 0.55f, 0.80f, 0.15f, 0.50f, 0.45f,
    0.20f, 0.70f, 0.40f, 0.60f, 0.85f, 0.05f
};
// how each mood consumes the active palette (IGNORE moods keep their own colour logic)
enum ColorPolicy { USE_PALETTE = 0, PALETTE_AS_RAMP, IGNORE_PALETTE };
static constexpr uint8_t kPolicy[MOOD_COUNT] = {
    PALETTE_AS_RAMP, USE_PALETTE, PALETTE_AS_RAMP, PALETTE_AS_RAMP, USE_PALETTE, USE_PALETTE,
    USE_PALETTE, USE_PALETTE, IGNORE_PALETTE, PALETTE_AS_RAMP, PALETTE_AS_RAMP, PALETTE_AS_RAMP
};
static constexpr const char* kMoodSym[MOOD_COUNT] = {
    "CHORD_WAVES", "PULSE_BARS", "FIRE", "AURORA", "PARTICLE_FLOW", "CHASE",
    "STARS", "SPARKS", "RAINBOW_ARP", "MATRIX", "GLITCH", "BREATHING"
};

// Palettes: up to PAL_STOPS HSV stops, evenly spaced over t∈[0,1], baked to an RGB LUT. The value
// channel carries the dark→bright ramp. hue8 wheel as hsv2rgb().
static constexpr int PAL_COUNT = 16;
static constexpr int PAL_STOPS = 4;
enum Palette {
    PAL_EMBER = 0, PAL_ICE, PAL_TOXIC, PAL_NOCTURNE, PAL_SUN, PAL_NEON,
    PAL_MONO, PAL_SPECTRUM, PAL_BLOOD, PAL_OCEAN, PAL_SUNSET, PAL_FOREST,
    PAL_CANDY, PAL_GOLD, PAL_VOID, PAL_PLASMA
};
struct PalDef { uint8_t n; uint8_t h[PAL_STOPS], s[PAL_STOPS], v[PAL_STOPS]; };
static constexpr PalDef kPalettes[PAL_COUNT] = {
    { 4, {  0, 12, 35, 40}, {255,255,230, 60}, { 40,150,230,255} },   // ember — dark-red → orange → yellow → white
    { 3, {160,135,128,128}, {255,255, 80, 80}, { 60,180,255,255} },   // ice — deep-blue → cyan → pale-white
    { 3, { 96, 70, 50, 50}, {255,255,200,200}, { 20,200,255,255} },   // toxic — black → acid-green → yellow-green
    { 3, {180,200,220,220}, {255,230,220,220}, { 60,150,230,230} },   // nocturne — indigo → violet → magenta
    { 3, { 24, 36, 40, 40}, {255,220, 40, 40}, {120,220,255,255} },   // sun — amber → gold → warm-white
    { 3, {213,128,160,160}, {255,255,255,255}, {200,230,255,255} },   // neon — magenta → cyan → electric-blue
    { 3, {140,140,140,140}, {255,255,200,200}, { 20,140,255,255} },   // mono — single teal hue, dark → bright
    { 4, {  0, 64,128,213}, {255,255,255,255}, {255,255,255,255} },   // spectrum — full rainbow sweep
    { 3, {250,  0,  8,  8}, {255,255,230,230}, { 20,120,220,220} },   // blood — black → deep-red → crimson
    { 3, {170,140,120,120}, {255,255,180,180}, { 50,160,230,230} },   // ocean — navy → teal → seafoam
    { 4, {200,220,  8, 30}, {255,255,255,220}, { 90,170,220,255} },   // sunset — purple → magenta → orange → gold
    { 3, {100, 75, 60, 60}, {255,255,220,220}, { 40,160,240,240} },   // forest — dark-green → leaf → lime
    { 3, {220,128, 40, 40}, {180,180,180,180}, {255,255,255,255} },   // candy — pink → cyan → yellow (pastel)
    { 3, { 18, 28, 38, 38}, {255,240,210,210}, { 50,170,255,255} },   // gold — brown → amber → bright-gold
    { 3, {200,185,165,165}, {255,255,255,255}, { 12, 60,110,110} },   // void — near-black → deep-violet → dim-blue
    { 3, {160,213, 16, 16}, {255,255,255,255}, {160,210,250,250} },   // plasma — blue → magenta → orange
};
// What auto (and the buttons) may pick. SMOOTH_SHOW: the calm moods and the harmonious palettes.
#if SMOOTH_SHOW
static constexpr bool kMoodOk[MOOD_COUNT] = {
    1 /*CHORD_WAVES*/, 0, 0, 1 /*AURORA*/, 0, 0, 0, 0, 0, 0, 0, 1 /*BREATHING*/ };
static constexpr bool kPalOk[PAL_COUNT] = {
    1 /*EMBER*/, 1 /*ICE*/, 0, 1 /*NOCTURNE*/, 0, 0, 0, 0,
    0, 1 /*OCEAN*/, 1 /*SUNSET*/, 1 /*FOREST*/, 0, 1 /*GOLD*/, 0, 0 };
#else
static constexpr bool kMoodOk[MOOD_COUNT] = { 1,1,1,1,1,1,1,1,1,1,1,1 };
static constexpr bool kPalOk[PAL_COUNT]   = { 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1 };
#endif
static constexpr const char* kPalSym[PAL_COUNT] = {
    "EMBER", "ICE", "TOXIC", "NOCTURNE", "SUN", "NEON",
    "MONO", "SPECTRUM", "BLOOD", "OCEAN", "SUNSET", "FOREST",
    "CANDY", "GOLD", "VOID", "PLASMA"
};
static constexpr float kPalAffinity[PAL_COUNT] = {
    0.80f, 0.25f, 0.70f, 0.30f, 0.50f, 0.85f, 0.40f, 0.60f,
    0.75f, 0.30f, 0.55f, 0.35f, 0.65f, 0.45f, 0.05f, 0.70f
};

struct Ctx {
    float energy   = 0.f;   // 0..1 smoothed
    float loud     = 0.f;   // 0..1 musical-loudness pulse (breath + transient punch)
    float tension  = 0.f;   // 0..1 harmonic tension
    float barPhase = 0.f;   // 0..1 within bar
    float kickEnv  = 0.f, snareEnv = 0.f, hatEnv = 0.f;   // decaying 0..1
    int   melodyNote = 0;
    bool  idle     = false;
};

// HSV→RGB (no gamma — the strips apply it). hue8 0=red, 42=yellow, 85=green, 128=cyan, 170=blue, 213=magenta.
static inline void hsv2rgb(uint8_t hue8, uint8_t sat, uint8_t val, uint8_t& r, uint8_t& g, uint8_t& b) {
    uint16_t h = ((uint32_t)hue8 * 1530) >> 8;
    uint8_t R, G, B;
    if      (h < 255)  { R = 255;      G = h;        B = 0;        }
    else if (h < 510)  { R = 510 - h;  G = 255;      B = 0;        }
    else if (h < 765)  { R = 0;        G = 255;      B = h - 510;  }
    else if (h < 1020) { R = 0;        G = 1020 - h; B = 255;      }
    else if (h < 1275) { R = h - 1020; G = 0;        B = 255;      }
    else               { R = 255;      G = 0;        B = 1530 - h; }
    uint16_t s1 = 1 + sat, s2 = 255 - sat, v1 = 1 + val;
    r = (uint8_t)(((R * s1 >> 8) + s2) * v1 >> 8);
    g = (uint8_t)(((G * s1 >> 8) + s2) * v1 >> 8);
    b = (uint8_t)(((B * s1 >> 8) + s2) * v1 >> 8);
}
static inline float   clampf01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }
static inline uint8_t clampu8(float x)  { return x < 0.f ? 0 : (x > 255.f ? 255 : (uint8_t)x); }
// A per-frame factor tuned at ELEMENTS' 25 Hz, for a frame of dt seconds.
static inline float   pf(float k, float dt) { return powf(k, dt * 25.f); }

// The bar the engine draws into (ELEMENTS' LightStrip, minus the hardware).
struct Bar {
    uint8_t r[N] = {}, g[N] = {}, b[N] = {};
    void setRGB(int i, uint8_t rr, uint8_t gg, uint8_t bb) {
        if ((unsigned)i >= (unsigned)N) return;
        r[i] = rr; g[i] = gg; b[i] = bb;
    }
    void addRGB(int i, int rr, int gg, int bb) {          // additive (overlays / particles)
        if ((unsigned)i >= (unsigned)N) return;
        const int R = r[i] + rr, G = g[i] + gg, B = b[i] + bb;
        r[i] = R > 255 ? 255 : (R < 0 ? 0 : R);
        g[i] = G > 255 ? 255 : (G < 0 ? 0 : G);
        b[i] = B > 255 ? 255 : (B < 0 ? 0 : B);
    }
    void fill(uint8_t v) { memset(r, v, N); memset(g, v, N); memset(b, v, N); }
};

struct Frame    { uint8_t r[N], g[N], b[N]; };
struct Particle { float pos, vel, life, maxlife; uint8_t r, g, b; bool alive; };
// Cymbal streak: a white head runs from the strip's START toward `reach`, lighting [0, head].
struct Streak   { float age, dur, reach, bright; bool alive; };

class LightShow {
public:
    // forced indices (AUTO = autonomous): a lock, from the buttons or a ch16 cue
    uint8_t forceMood_    = AUTO;
    uint8_t forcePalette_ = AUTO;

    uint8_t playingMood()    const { return (uint8_t)(xfading_ ? next_ : cur_); }
    uint8_t playingPalette() const { return palXfading_ ? nextPal_ : curPal_; }
    uint8_t master()         const { return (uint8_t)curMaster_; }
    float   energy()         const { return c_.energy; }
    bool    idle()           const { return c_.idle; }

    // Jab to a new mood / palette WITHOUT locking — auto keeps running from a fresh dwell.
    // No-op while that axis is locked.
    void nudgeMood() {
        if (forceMood_ != AUTO) return;
        settleMood();
        Mood pick = weightedPick();
        if (pick != cur_) { startXfade(pick, MANUAL_XFADE_SEC); lastSwitchMs_ = millis(); energyAtSwitch_ = c_.energy; }
    }
    void nudgePalette() {
        if (forcePalette_ != AUTO) return;
        const uint8_t p = pickPalette();
        if (p != playingPalette()) { startPalXfade(p, MANUAL_XFADE_SEC); lastPalMs_ = millis(); }
    }
    // Lock what's playing, or unlock back to auto.
    void toggleMoodLock()    { forceMood_    = forceMood_    == AUTO ? playingMood()    : AUTO; }
    void togglePaletteLock() { forcePalette_ = forcePalette_ == AUTO ? playingPalette() : AUTO; }

    // The drop's landing: a white burst over one 8th, with mood and palette hard-cut underneath.
    void land(uint32_t now) { landMs_ = now; dropCut(now); }

    void begin(uint8_t cap = 255) {
        cap_       = cap;
        curMaster_ = cap * 0.5f;
        rng_       = 0xC0FFEEu ^ micros();
        for (int i = 0; i < 256; i++) sinLut_[i] = sinf((float)i / 256.f * 6.2831853f);
        for (int i = 0; i < N_PART; i++) part_[i].alive = false;
        for (int i = 0; i < N_STREAK; i++) streaks_[i].alive = false;
        for (int i = 0; i < 4; i++) recent_[i] = -1;
        cur_ = next_ = BREATHING;
#ifdef LIGHTSHOW_MOOD
        forceMood_ = (uint8_t)(LIGHTSHOW_MOOD);
#endif
        if (forceMood_ != AUTO) cur_ = next_ = (Mood)(forceMood_ % MOOD_COUNT);
#ifdef LIGHTSHOW_PALETTE
        forcePalette_ = (uint8_t)(LIGHTSHOW_PALETTE);
#endif
        curPal_ = nextPal_ = (forcePalette_ != AUTO) ? (forcePalette_ % PAL_COUNT) : PAL_NOCTURNE;
        bakePalette(curPal_, palTo_);
        memcpy(palLUT_, palTo_, sizeof(palLUT_));
        lastMs_ = millis();
        lastSwitchMs_ = lastMs_; lastPalMs_ = lastMs_;
        lastTrigMs_ = 0;                                   // boot = idle until music arrives
    }

    // One frame: read the music, pick, render cur_ (and next_ mid-crossfade), then the white layer.
    void update(Bar& bar, const listen::Music& m) {
        const uint32_t now = millis();
        float dt = (now - lastMs_) * 0.001f;
        lastMs_ = now;
        if (dt < 0.f)  dt = 0.f;
        if (dt > 0.1f) dt = 0.1f;

        sample(m, now, dt);
        selectAndIdle(now, dt);
        advancePalette(dt);
#if SMOOTH_SHOW
        animPhase_ += dt * (0.5f + c_.energy * 1.4f + c_.loud * 0.5f);   // calm, but busier playing moves faster
#else
        animPhase_ += dt * (0.65f + c_.energy * 2.4f + c_.loud * 0.8f);
#endif

        // One buffer is safe only because every mood writes all N pixels before it reads any.
        renderMood(cur_, frame_, animPhase_);
        for (int i = 0; i < N; i++) bar.setRGB(i, frame_.r[i], frame_.g[i], frame_.b[i]);
        if (xfading_) {
            renderMood(next_, frame_, animPhase_);
            const float x = clampf01(xfadeT_);
            for (int i = 0; i < N; i++) {
                bar.r[i] = (uint8_t)(bar.r[i] + (frame_.r[i] - bar.r[i]) * x);
                bar.g[i] = (uint8_t)(bar.g[i] + (frame_.g[i] - bar.g[i]) * x);
                bar.b[i] = (uint8_t)(bar.b[i] + (frame_.b[i] - bar.b[i]) * x);
            }
            xfadeT_ += dt / xfadeSec_;
            if (xfadeT_ >= 1.f) { cur_ = next_; xfading_ = false; }
        }
#if !SMOOTH_SHOW
        overlay(bar, dt);                                  // the white layer, on top
#endif
    }

private:
    inline float si(float turns) {                         // sin(2π·turns) via LUT
        turns -= floorf(turns);
        return sinLut_[(int)(turns * 256.f) & 255];
    }
    inline uint32_t rnd()  { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return rng_; }
    inline float    rndf() { return (rnd() >> 8) * (1.f / 16777216.f); }

    // ── palettes ─────────────────────────────────────────────────────────────
    static void bakePalette(uint8_t idx, uint8_t dst[256 * 3]) {
        const PalDef& p = kPalettes[idx % PAL_COUNT];
        int n = p.n < 1 ? 1 : p.n;
        for (int i = 0; i < 256; i++) {
            float t = (n > 1) ? (float)i / 255.f * (float)(n - 1) : 0.f;
            int j = (int)t; if (j > n - 2) j = (n > 1) ? n - 2 : 0;
            float fr = t - j;
            int j1 = (n > 1) ? j + 1 : 0;
            int dh = (int)p.h[j1] - (int)p.h[j];          // shortest-path hue lerp
            if (dh >  128) dh -= 256;
            if (dh < -128) dh += 256;
            uint8_t h = (uint8_t)((int)p.h[j] + (int)(dh * fr));
            uint8_t s = (uint8_t)(p.s[j] + (p.s[j1] - p.s[j]) * fr);
            uint8_t v = (uint8_t)(p.v[j] + (p.v[j1] - p.v[j]) * fr);
            uint8_t r, g, b; hsv2rgb(h, s, v, r, g, b);
            dst[i * 3] = r; dst[i * 3 + 1] = g; dst[i * 3 + 2] = b;
        }
    }
    inline void palSample(float t, uint8_t& r, uint8_t& g, uint8_t& b) const {
        int i = (int)(clampf01(t) * 255.f);
        const uint8_t* q = &palLUT_[i * 3];
        r = q[0]; g = q[1]; b = q[2];
    }
    // mood colour entry point: palette colour at position/heat t, scaled to value v
    inline void palRGB(float t, float v, uint8_t& r, uint8_t& g, uint8_t& b) const {
        uint8_t cr, cg, cb; palSample(t, cr, cg, cb);
        float s = clampf01(v * (1.f / 255.f));
        r = (uint8_t)(cr * s); g = (uint8_t)(cg * s); b = (uint8_t)(cb * s);
    }
    // PALETTE_AS_RAMP: heat indexes the palette AND drives a brightness floor.
    inline void fireColor(float heat, uint8_t& r, uint8_t& g, uint8_t& b) const {
        heat = clampf01(heat);
        palRGB(heat, 40.f + heat * 215.f, r, g, b);
    }
    void advancePalette(float dt) {
        if (!palXfading_) return;
        palXfadeT_ += dt / palXfadeSec_;
        float x = clampf01(palXfadeT_);
        for (int i = 0; i < 256 * 3; i++)
            palLUT_[i] = (uint8_t)(palFrom_[i] + (palTo_[i] - palFrom_[i]) * x);
        if (palXfadeT_ >= 1.f) {
            palXfading_ = false; curPal_ = nextPal_;
            memcpy(palLUT_, palTo_, sizeof(palLUT_));
        }
    }
    void startPalXfade(uint8_t to, float sec = XFADE_SEC) {
        if (to == nextPal_ && palXfading_) return;
        palXfadeSec_ = sec;
        memcpy(palFrom_, palLUT_, sizeof(palFrom_));      // snapshot the live LUT
        bakePalette(to, palTo_);
        nextPal_ = to; palXfadeT_ = 0.f; palXfading_ = true;
    }

    // ── sample the music → Ctx ───────────────────────────────────────────────
    // The chord engine's interval score, over the last four melody notes played.
    float intervalTension() const {
        float score = 0.f;
        for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) {
            if (recent_[i] < 0 || recent_[j] < 0) continue;
            int iv = abs(recent_[i] - recent_[j]) % 12;
            if (iv > 6) iv = 12 - iv;
            if      (iv == 6) score += 1.0f;   // tritone
            else if (iv == 1) score += 0.7f;   // minor 2nd
            else if (iv == 2) score += 0.2f;   // major 2nd
        }
        return score > 2.0f ? 1.0f : score * 0.5f;
    }

    void sample(const listen::Music& m, uint32_t now, float dt) {
        // melody → shooting stars + tension
        for (int n = 0; n < m.nNotes; n++) {
            const int note = m.note[n];
            recent_[recentPos_++ & 3] = (int8_t)(note % 12);
            noteDen_ += 0.06f;
            noteFlash_ = fmaxf(noteFlash_, m.vel[n] / 127.f);   // SMOOTH: a melody note lifts the light
            if (note != prevMelody_) { prevMelody_ = note; c_.melodyNote = note; onMelody(note); }
            lastTrigMs_ = now;
        }
#if SMOOTH_SHOW
        // every synth's notes jump the tension; ease it so CHORD_WAVES drifts instead of jumping
        c_.tension += (clampf01(intervalTension()) - c_.tension) * (1.f - pf(0.97f, dt));
#else
        c_.tension = clampf01(intervalTension());
#endif

        // hits → envelopes + overlay triggers
        if (m.kick)  { hitDen_ += 0.10f; c_.kickEnv  = 1.f; lastTrigMs_ = now; onKick(); }
        if (m.snare) { hitDen_ += 0.08f; c_.snareEnv = 1.f; lastTrigMs_ = now; onSnare(); }
        if (m.hat)   { hitDen_ += 0.03f; c_.hatEnv   = 1.f; lastTrigMs_ = now; }
        if (m.crash) { hitDen_ += 0.10f; spawnCymbalStreak(0.9f); lastTrigMs_ = now; }
        if (m.level > 0.1f) lastTrigMs_ = now;            // a held pad is music too
        const float half = powf(0.5f, dt);                // densities: 1 s half-life
        hitDen_  = fminf(1.f, hitDen_  * half);
        noteDen_ = fminf(1.f, noteDen_ * half);

        // energy: loudness + hit density + note density + tension + tempo
        const float bpmT = m.bpm > 0.f ? clampf01((m.bpm - 90.f) / 90.f) : 0.3f;
        float raw = 0.40f * m.level + 0.30f * hitDen_ + 0.15f * noteDen_
                  + 0.08f * c_.tension + 0.07f * bpmT;
        raw = clampf01(raw);
#if SMOOTH_SHOW
        c_.energy += (raw - c_.energy) * (1.f - pf(0.96f, dt));   // ~1 s: follows the playing, no jolts
#else
        c_.energy += (raw - c_.energy) * (1.f - pf(1.f - (c_.idle ? 0.03f : 0.18f), dt));
#endif

        // the bar's phase: the clock's, else free-running at 120 BPM
        if (m.clock) c_.barPhase = m.barPhase;
        else { c_.barPhase += dt * 0.5f; c_.barPhase -= floorf(c_.barPhase); }
        stepMs_ = m.bpm > 0.f ? (uint32_t)(15000.f / m.bpm) : 125u;

        // musical-loudness pulse = breath (energy) + transient punch; the master rides it
        float punch = c_.kickEnv;
        if (0.70f * c_.snareEnv > punch) punch = 0.70f * c_.snareEnv;
        if (0.45f * c_.hatEnv   > punch) punch = 0.45f * c_.hatEnv;
#if SMOOTH_SHOW
        c_.loud = clampf01(0.5f * c_.energy + 0.4f * punch);  // hits swell the waves, softer than full show
#else
        c_.loud = clampf01(0.5f * c_.energy + punch);
#endif
        noteFlash_  *= pf(0.70f, dt);
        noteFlash_   = fmaxf(noteFlash_, m.pressure);   // a key pressed deeper (Osmose) holds the lift
        c_.kickEnv  *= pf(0.55f, dt);
        c_.snareEnv *= pf(0.50f, dt);
        c_.hatEnv   *= pf(0.40f, dt);

        // switch wants: a phrase edge (8 bars of clock) or a section change
        phraseEdge_  = m.bar && (m.bars % 8u == 0);
        sectionEdge_ = m.sectionChanged;
        if (m.sectionChanged && m.section == listen::Section::DROP && !SMOOTH_SHOW) land(now);
    }

    // ── mood + palette selection + idle + master easing ───────────────────────
    void selectAndIdle(uint32_t now, float dt) {
        const bool idle = lastTrigMs_ == 0 || (now - lastTrigMs_) > IDLE_MS;
        c_.idle = idle;

        // The master PULSES with musical loudness, cap/2 → cap (never below half, idle included);
        // fast rise, soft fall. The landing burst runs at the cap.
#if SMOOTH_SHOW
        // SMOOTH: one soft pulse per quarter from the clock's bar phase (free-runs at 120 BPM
        // without clock): a quick eased rise, a long eased fall, 65 % → 100 % of the cap.
        {
            float bp = c_.barPhase * 4.f; bp -= floorf(bp);
            const float e = 0.5f + 0.5f * cosf(bp * 6.2831853f);   // a sine breath, peak on the beat
            float punch = c_.kickEnv;                                // MIDI drums: a soft swell on top
            if (0.7f * c_.snareEnv > punch) punch = 0.7f * c_.snareEnv;
            if (0.4f * c_.hatEnv   > punch) punch = 0.4f * c_.hatEnv;
            const float target = cap_ * fminf(1.f, 0.75f + 0.10f * e + 0.30f * punch + 0.10f * noteFlash_);
            curMaster_ += (target - curMaster_) * (1.f - pf(0.6f, dt));
        }
#else
        const float floorB = cap_ * 0.5f;
        const float target = floorB + (cap_ - floorB) * c_.loud;
        const float k = (target > curMaster_) ? 0.70f : 0.25f;
        curMaster_ += (target - curMaster_) * (1.f - pf(1.f - k, dt));
#endif
        if (landMs_) curMaster_ = cap_;

        // PALETTE axis. Locked: snap once, never drift.
        if (forcePalette_ != AUTO) {
            uint8_t fp = forcePalette_ % PAL_COUNT;
            if (fp != curPal_ && fp != nextPal_) startPalXfade(fp);
        } else if (!palXfading_) {
            if (idle && !wasIdle_ && !SMOOTH_SHOW) {       // entering idle → ambient palette
                uint8_t amb = (rndf() < 0.5f) ? PAL_VOID : PAL_NOCTURNE;
                if (amb != curPal_) { startPalXfade(amb); lastPalMs_ = now; }
            } else if (!idle && (now - lastPalMs_) >= PAL_DWELL_MS) {
                bool palForce = (now - lastPalMs_) > PAL_HOLD_MS;
                if (palForce || moodJustSwitched_) {
                    uint8_t p = pickPalette();
                    if (p != curPal_) { startPalXfade(p); lastPalMs_ = now; }
                }
            }
        }
        moodJustSwitched_ = false;

        // MOOD axis. Locked: snap once, never auto-switch.
        if (forceMood_ != AUTO) {
            Mood fp = (Mood)(forceMood_ % MOOD_COUNT);
            if (fp != cur_ && fp != next_) { settleMood(); startXfade(fp); }
            wasIdle_ = idle;
            return;
        }
        // entering idle: drift to a dimmed ambient mood immediately (ignores dwell)
        if (idle && !wasIdle_ && !xfading_ && !SMOOTH_SHOW) {
            Mood amb = (rndf() < 0.5f) ? AURORA : BREATHING;
            if (amb != cur_) startXfade(amb);
            lastSwitchMs_ = now;
        }
        wasIdle_ = idle;
        if (xfading_ || idle) return;

        const bool want  = phraseEdge_ || sectionEdge_ || fabsf(c_.energy - energyAtSwitch_) > 0.25f;
        const bool force = (now - lastSwitchMs_) > HOLD_MS;
        if ((want && (now - lastSwitchMs_) >= DWELL_MS) || force) {
            Mood pick = weightedPick();
            if (pick != cur_) {
                startXfade(pick); lastSwitchMs_ = now; energyAtSwitch_ = c_.energy;
                if (rndf() < 0.6f) moodJustSwitched_ = true;   // a mood switch may pull a re-tint
            }
        }
    }

    // Random draw weighted by how close each affinity sits to the current energy, never `exclude`.
    int affinityPick(const float* aff, const bool* ok, int n, int exclude) {
        float w[PAL_COUNT], sum = 0.f;
        for (int i = 0; i < n; i++) {
            if (i == exclude || !ok[i]) { w[i] = 0.f; continue; }
            float d = fabsf(aff[i] - c_.energy);
            w[i] = 1.f / (1.f + 4.f * d);
            sum += w[i];
        }
        float r = rndf() * sum;
        for (int i = 0; i < n; i++) { r -= w[i]; if (r <= 0.f && w[i] > 0.f) return i; }
        return exclude;
    }
    Mood    weightedPick() { return (Mood)affinityPick(kAffinity, kMoodOk, MOOD_COUNT, cur_); }
    uint8_t pickPalette()  { return (uint8_t)affinityPick(kPalAffinity, kPalOk, PAL_COUNT, playingPalette()); }

    void startXfade(Mood to, float sec = XFADE_SEC) { next_ = to; xfadeT_ = 0.f; xfading_ = true; xfadeSec_ = sec; }
    // A fade still running settles on the mood it was going to, so a new one starts from the
    // playing mood.
    void settleMood() { if (xfading_) { cur_ = next_; xfading_ = false; } }

    // The landing HARD-CUTS mood and palette under the white burst — a drop is a new section.
    // Mood: random from kAffinity >= 0.5 (weightedPick() would weight by the quiet before the drop).
    // Palette: half way round. A locked axis is left alone.
    void dropCut(uint32_t now) {
        if (forceMood_ == AUTO) {
            const Mood playing = (Mood)playingMood();
            Mood pool[MOOD_COUNT]; int n = 0;
            for (int i = 0; i < MOOD_COUNT; i++)
                if (kAffinity[i] >= 0.5f && i != (int)playing) pool[n++] = (Mood)i;
            if (n > 0) {
                const Mood mo = pool[rnd() % (uint32_t)n];
                cur_ = next_ = mo; xfading_ = false; xfadeT_ = 0.f;
                energyAtSwitch_ = kAffinity[mo];
            }
            lastSwitchMs_ = now;
        }
        if (forcePalette_ == AUTO) {
            const uint8_t p = (uint8_t)((playingPalette() + PAL_COUNT / 2) % PAL_COUNT);
            bakePalette(p, palTo_);
            memcpy(palLUT_, palTo_, sizeof(palLUT_));
            curPal_ = nextPal_ = p; palXfading_ = false;
            lastPalMs_ = now;
        }
    }

    // ── moods ────────────────────────────────────────────────────────────────
    void renderMood(int id, Frame& f, float p) {
        switch (id) {
            case CHORD_WAVES:   scChordWaves(f, p);   break;
            case PULSE_BARS:    scPulseBars(f, p);    break;
            case FIRE:          scFire(f, p);         break;
            case AURORA:        scAurora(f, p);       break;
            case PARTICLE_FLOW: scParticleFlow(f, p); break;
            case CHASE:         scChase(f, p);        break;
            case STARS:         scStars(f, p);        break;
            case SPARKS:        scSparks(f, p);       break;
            case RAINBOW_ARP:   scRainbowArp(f, p);   break;
            case MATRIX:        scMatrix(f, p);       break;
            case GLITCH:        scGlitch(f, p);       break;
            default:            scBreathing(f, p);    break;
        }
    }
    static inline void put(Frame& f, int i, uint8_t r, uint8_t g, uint8_t b) { f.r[i] = r; f.g[i] = g; f.b[i] = b; }
    inline void putPal(Frame& f, int i, float t, float v) const { uint8_t r, g, b; palRGB(t, v, r, g, b); put(f, i, r, g, b); }
    // Additive weighted pixel — splits one logical sample across two LEDs.
    static inline void addPixW(Frame& f, int i, uint8_t r, uint8_t g, uint8_t b, float w) {
        f.r[i] = clampu8(f.r[i] + r * w);
        f.g[i] = clampu8(f.g[i] + g * w);
        f.b[i] = clampu8(f.b[i] + b * w);
    }
    // Sub-pixel comet: head at `fpos` (LED units, wraps mod N), `tail` fading samples, palette at
    // `pt`. Each sample anti-aliased across two LEDs so it slides at the frame rate.
    void addComet(Frame& f, float fpos, int tail, float pt, float headV) {
        for (int tl = 0; tl < tail; tl++) {
            float v = headV * (1.f - (float)tl / (float)tail);
            uint8_t r, g, b; palRGB(pt, v, r, g, b);
            float fp = fpos - (float)tl;
            fp -= floorf(fp / (float)N) * (float)N;
            int   i0 = (int)fp;
            float frac = fp - (float)i0;
            int   a = i0 % N, c = (a + 1) % N;
            addPixW(f, a, r, g, b, 1.f - frac);
            addPixW(f, c, r, g, b, frac);
        }
    }

    // 0 — Chord Waves: standing wave, density tracks tension, palette across strip
    void scChordWaves(Frame& f, float p) {
        float waves = 2.0f + c_.tension * 4.f + c_.loud * 1.5f;
        for (int i = 0; i < N; i++) {
            float t = (float)i / (N - 1);
            float w = 0.5f + 0.5f * si(t * waves - p * 0.45f);
            w = w * w;
#if SMOOTH_SHOW
            float v = 45.f + 190.f * w * (0.45f + 0.55f * c_.energy);   // no near-black steps
#else
            float v = 18.f + 237.f * w * (0.45f + 0.55f * c_.energy);
#endif
            putPal(f, i, t, v);
        }
    }
    // 1 — Pulse Bars: 16-step grid (quarter accents) + playhead comet
    void scPulseBars(Frame& f, float p) {
        (void)p;
        float comet = c_.barPhase * (N - 1);
        for (int i = 0; i < N; i++) {
            int seg = i * 16 / N;
            float base = (seg % 4 == 0) ? 0.60f : 0.12f;
            float v = base * (0.35f + 0.65f * c_.energy) * 255.f;
            uint8_t r, g, b; palRGB(seg / 15.f, v, r, g, b);
            float d = fabsf((float)i - comet);
            if (d < 5.f) { float k = (1.f - d / 5.f); k *= k; r = clampu8(r + 255 * k); g = clampu8(g + 255 * k); b = clampu8(b + 255 * k); }
            put(f, i, r, g, b);
        }
    }
    // 2 — Fire: flickering heat field, lifted by kick (palette as heat ramp); hot at the floor
    void scFire(Frame& f, float p) {
        for (int i = 0; i < N; i++) {
            float t = (float)i / (N - 1);
            float flick = (0.5f + 0.5f * si(t * 6.f + p * 1.5f)) * (0.5f + 0.5f * si(t * 13.f - p * 2.1f));
            float heat = (1.f - t) * (0.55f + 0.45f * c_.energy) + flick * 0.4f + c_.kickEnv * 0.5f;
            uint8_t r, g, b; fireColor(heat, r, g, b); put(f, i, r, g, b);
        }
    }
    // 3 — Aurora: slow drifting palette bands (calm/idle)
    void scAurora(Frame& f, float p) {
        for (int i = 0; i < N; i++) {
            float t = (float)i / (N - 1);
            float a = si(t * 1.5f + p * 0.06f), b2 = si(t * 2.3f - p * 0.04f);
            float v = clampf01(0.35f + 0.3f * a + 0.3f * b2);
            float pt = clampf01(0.5f + 0.45f * a);
            putPal(f, i, pt, 45.f + v * 170.f * (0.6f + 0.4f * c_.energy));
        }
    }
    // 4 — Particle Flow: flowing dots with trails over a dark bed
    void scParticleFlow(Frame& f, float p) {
        for (int i = 0; i < N; i++) put(f, i, 0, 0, 0);
        int nd = 4 + (int)(c_.energy * 12.f);
        for (int k = 0; k < nd; k++) {
            float pos = p * 0.26f + (float)k / nd; pos -= floorf(pos);
            addComet(f, pos * N, 10, (float)k / nd, 200.f);
        }
    }
    // 5 — Chase: dots chasing at tempo (locked to bar phase)
    void scChase(Frame& f, float p) {
        (void)p;
        for (int i = 0; i < N; i++) put(f, i, 0, 0, 0);
        int nd = 2 + (int)(c_.energy * 4.f);
        for (int k = 0; k < nd; k++) {
            float pos = c_.barPhase + (float)k / nd; pos -= floorf(pos);
            addComet(f, pos * N, 8, 0.5f, 230.f);
        }
    }
    // 6 — Stars: sparse twinkles on near-dark, lifted by hats (palette by position)
    void scStars(Frame& f, float p) {
        for (int i = 0; i < N; i++) {
            float tw = si(p * 0.5f + i * 0.37f);
            float v = tw > 0.7f ? (tw - 0.7f) / 0.3f * (180.f + 75.f * c_.hatEnv) : 0.f;
            putPal(f, i, (float)i / (N - 1), 8.f + v);
        }
    }
    // 7 — Sparks: dark bed, snare-pulsed glow, scattered embers (overlay adds bursts)
    void scSparks(Frame& f, float p) {
        (void)p;
        float glow = 12.f + c_.snareEnv * 60.f;
        for (int i = 0; i < N; i++) {
            float v = glow + (rndf() < (0.02f + c_.energy * 0.05f) ? 200.f : 0.f);
            putPal(f, i, (float)i / (N - 1), v);
        }
    }
    // 8 — Rainbow Arp: full-spectrum sweep shifted by the melody note (IGNORE palette)
    void scRainbowArp(Frame& f, float p) {
        int off = c_.melodyNote * 8 + (int)(p * 30.f);
        for (int i = 0; i < N; i++) {
            int hue = i * 256 / N + off;
            uint8_t r, g, b; hsv2rgb((uint8_t)hue, 235, clampu8(70.f + 185.f * c_.energy), r, g, b);
            put(f, i, r, g, b);
        }
    }
    // 9 — Matrix: drops falling with decaying trails, gated by hats (palette-painted rain)
    void scMatrix(Frame& f, float p) {
        uint8_t br, bg, bb; palRGB(0.8f, 6.f + 6.f * c_.energy, br, bg, bb);
        for (int i = 0; i < N; i++) put(f, i, br, bg, bb);
        int nd = 2 + (int)(c_.hatEnv * 4.f + c_.energy * 6.f);
        for (int k = 0; k < nd; k++) {
            float pos = p * 0.4f + k * 0.137f; pos -= floorf(pos);
            addComet(f, pos * N, 14, 0.85f, 255.f);
        }
    }
    // 10 — Glitch: torn colour blocks, intensity rides tension (palette per block)
    void scGlitch(Frame& f, float p) {
        int frame = (int)(p * 12.f);
        for (int i = 0; i < N; i++) {
            int blk = i / 6;
            uint32_t hsh = (uint32_t)(blk * 2654435761u) ^ (uint32_t)(frame * 40503u);
            float n = (hsh >> 8 & 0xFFFF) / 65535.f;
            if (n > (0.7f - c_.tension * 0.4f)) putPal(f, i, n, 120.f + 135.f * c_.energy);
            else                                 putPal(f, i, (float)i / (N - 1), 20.f);
        }
    }
    // 11 — Breathing: uniform palette slowly inhaling (ambient/idle)
    void scBreathing(Frame& f, float p) {
        float br = 0.5f + 0.5f * si(p * 0.09f);
#if SMOOTH_SHOW
        float v  = 50.f + br * 150.f * (0.5f + 0.5f * c_.energy);   // no step when playing stops
#else
        float v  = 25.f + br * (c_.idle ? 110.f : 200.f) * (0.5f + 0.5f * c_.energy);
#endif
        uint8_t r, g, b; palRGB(0.5f, v, r, g, b);
        for (int i = 0; i < N; i++) {
            float edge = 1.f - 0.25f * fabsf((float)i / (N - 1) - 0.5f) * 2.f;
            put(f, i, clampu8(r * edge), clampu8(g * edge), clampu8(b * edge));
        }
    }

    // ── triggers (spawn white-layer state on the music edge) ────────────────
    void onKick() {
        if (rndf() > (0.30f + c_.energy * 0.35f)) return;   // not every hit: rises with energy
        float roll = rndf();
        if      (roll < 0.45f) { kickRingAge_ = 0.f; kickRingOn_ = true; }   // expanding ring
        else if (roll < 0.75f) { kickFlash_   = 1.f; }                       // full flash
        else if (roll < 0.90f) { strobeLeft_  = 0.12f; }                     // short strobe
        else                   { kickInvert_  = 1.f; }                       // palette-far flash
    }
    void onSnare() {
        int n = 5 + (int)(c_.energy * 8.f);
        for (int k = 0; k < n; k++) {
            bool fromEnd = (rndf() < 0.6f);
            float pos = fromEnd ? (rndf() < 0.5f ? 0.f : (float)(N - 1)) : rndf() * N;
            float vel = (rndf() - 0.5f) * 80.f;
            uint8_t r, g, b; palRGB(rndf(), 255.f, r, g, b);
            spawn(pos, vel, 0.35f + rndf() * 0.25f, r, g, b);
        }
    }
    void onMelody(int note) {
        float pos = (note % 36) / 36.f * (N - 1);
        float vel = (rndf() < 0.5f ? -1.f : 1.f) * (90.f + rndf() * 60.f);
        uint8_t r, g, b; hsv2rgb((uint8_t)(note * 8), 200, 255, r, g, b);
        spawn(pos, vel, 0.5f, r, g, b);
    }
    void spawn(float pos, float vel, float life, uint8_t r, uint8_t g, uint8_t b) {
        for (int i = 0; i < N_PART; i++) if (!part_[i].alive) { part_[i] = { pos, vel, life, life, r, g, b, true }; return; }
    }
    // Cymbal → a white streak from the strip's START (the floor); amp sets reach and brightness.
    void spawnCymbalStreak(float amp) {
        amp = clampf01(amp);
        float reach  = (0.10f + 0.90f * amp) * (float)N;
        float bright = 0.15f + 0.85f * amp;
        for (int i = 0; i < N_STREAK; i++) if (!streaks_[i].alive) { streaks_[i] = { 0.f, 0.20f, reach, bright, true }; return; }
        int oldest = 0; float amax = -1.f;                 // pool full → recycle the oldest
        for (int i = 0; i < N_STREAK; i++) if (streaks_[i].age > amax) { amax = streaks_[i].age; oldest = i; }
        streaks_[oldest] = { 0.f, 0.20f, reach, bright, true };
    }

    // ── the white layer: composited additively on top of the blended mood ────
    void overlay(Bar& bar, float dt) {
        // kick: expanding ring from the centre
        if (kickRingOn_) {
            kickRingAge_ += dt;
            float t = kickRingAge_ / 0.35f;
            if (t >= 1.f) kickRingOn_ = false;
            else {
                float rad = t * (N * 0.5f);
                int c = N / 2; float k = (1.f - t);
                uint8_t r, g, b; palRGB(0.5f, 255.f, r, g, b);
                bar.addRGB(c + (int)rad, (int)(r * k), (int)(g * k), (int)(b * k));
                bar.addRGB(c - (int)rad, (int)(r * k), (int)(g * k), (int)(b * k));
            }
        }
        // kick: full white flash
        if (kickFlash_ > 0.01f) {
            int a = (int)(kickFlash_ * 180.f);
            for (int i = 0; i < N; i++) bar.addRGB(i, a, a, a);
            kickFlash_ *= pf(0.5f, dt);
        }
        // kick: palette-far-end flash (contrast pop)
        if (kickInvert_ > 0.01f) {
            uint8_t r, g, b; palRGB(1.f, kickInvert_ * 200.f, r, g, b);
            for (int i = 0; i < N; i++) bar.addRGB(i, r, g, b);
            kickInvert_ *= pf(0.45f, dt);
        }
        // kick: strobe (on/off every 40 ms)
        if (strobeLeft_ > 0.f) {
            if (((int)(strobeLeft_ / 0.04f)) & 1) for (int i = 0; i < N; i++) bar.addRGB(i, 200, 200, 200);
            strobeLeft_ -= dt;
        }
        // hats: white glitter
        if (c_.hatEnv > 0.05f) {
            int n = (int)(c_.hatEnv * 8.f * (N / 184.f));     // ELEMENTS' density, per LED
            for (int k = 0; k < n; k++) {
                int a = (int)(c_.hatEnv * 200.f);
                bar.addRGB((int)(rndf() * N), a, a, a);
            }
        }
        // particles (snare sparks + melody shooting stars)
        for (int i = 0; i < N_PART; i++) {
            Particle& q = part_[i];
            if (!q.alive) continue;
            q.pos += q.vel * dt;
            q.life -= dt;
            if (q.life <= 0.f || q.pos < 0.f || q.pos >= N) { q.alive = false; continue; }
            float k = q.life / q.maxlife;
            bar.addRGB((int)q.pos, (int)(q.r * k), (int)(q.g * k), (int)(q.b * k));
        }
        // the drop's landing: one 8th, linear, full white
        if (landMs_) {
            const uint32_t age = millis() - landMs_, dur = stepMs_ * 2u;
            if (age < dur) {
                const int a = (int)(255.f * (1.f - (float)age / (float)dur));
                if (a > 0) for (int i = 0; i < N; i++) bar.addRGB(i, a, a, a);
            } else {
                landMs_ = 0;
            }
        }
        // cymbal streaks: the head runs 0 → reach over ~200 ms lighting [0, head], leading edge
        // brightest; LERPED toward white (not added), so they read over bright moods too.
        for (int s = 0; s < N_STREAK; s++) {
            Streak& st = streaks_[s];
            if (!st.alive) continue;
            st.age += dt;
            float u = st.age / st.dur;
            if (u >= 1.f) { st.alive = false; continue; }
            float alpha = (u < 0.85f) ? 1.f : (1.f - u) / 0.15f;
            float head  = st.reach * u;
            int   hi    = (int)head; if (hi >= N) hi = N - 1;
            float invH  = head > 1.f ? 1.f / head : 1.f;
            for (int i = 0; i <= hi; i++) {
                float a = st.bright * alpha * (0.55f + 0.45f * ((float)i * invH));
                if (a <= 0.003f) continue;
                if (a > 1.f) a = 1.f;
                float ia = 1.f - a;
                bar.r[i] = clampu8(bar.r[i] * ia + 255.f * a);
                bar.g[i] = clampu8(bar.g[i] * ia + 255.f * a);
                bar.b[i] = clampu8(bar.b[i] * ia + 255.f * a);
            }
        }
    }

    // ── state ────────────────────────────────────────────────────────────────
    Ctx      c_;
    Frame    frame_;
    Particle part_[N_PART];
    Streak   streaks_[N_STREAK];
    float    sinLut_[256];
    uint32_t rng_ = 0xC0FFEEu;

    // mood axis
    Mood     cur_ = BREATHING, next_ = BREATHING;
    bool     xfading_ = false;
    float    xfadeT_ = 0.f, animPhase_ = 0.f, xfadeSec_ = XFADE_SEC;

    // palette axis
    uint8_t  palLUT_[256 * 3];                     // live RGB LUT (what moods sample)
    uint8_t  palFrom_[256 * 3], palTo_[256 * 3];   // crossfade endpoints
    uint8_t  curPal_ = PAL_NOCTURNE, nextPal_ = PAL_NOCTURNE;
    bool     palXfading_ = false;
    float    palXfadeT_ = 0.f, palXfadeSec_ = XFADE_SEC;
    float    noteFlash_ = 0.f;                      // last melody note's velocity, decaying
    bool     moodJustSwitched_ = false;

    float    curMaster_ = 128.f, energyAtSwitch_ = 0.f;
    uint8_t  cap_ = 255;
    uint32_t lastMs_ = 0, lastSwitchMs_ = 0, lastTrigMs_ = 0, lastPalMs_ = 0;
    bool     wasIdle_ = false, phraseEdge_ = false, sectionEdge_ = false;

    // music reading
    int      prevMelody_ = 0;
    int8_t   recent_[4] = { -1, -1, -1, -1 };      // last four melody pitch classes
    uint8_t  recentPos_ = 0;
    float    hitDen_ = 0.f, noteDen_ = 0.f;
    uint32_t stepMs_ = 125;                        // a 16th, from the clock's tempo

    // white-layer state
    bool     kickRingOn_ = false;
    float    kickRingAge_ = 0.f, kickFlash_ = 0.f, kickInvert_ = 0.f, strobeLeft_ = 0.f;
    uint32_t landMs_ = 0;                          // millis() of the landing, 0 = no burst
};

}  // namespace ls
