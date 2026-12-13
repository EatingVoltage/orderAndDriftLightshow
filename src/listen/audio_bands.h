#pragma once
// AUDIO BANDS — core 1, fed sample by sample by io/adc.h. Splits the mono line into bass / mid /
// high, each with a peak envelope; an onset is the envelope jumping well above its own slow
// average. Results go to `out` (single writer, 32-bit fields; core 0 only reads).
//
// The snare has its own detector: the one-pole mid band lets hats and kick clicks through, so on
// the box it fired on almost every hit (32 snares in a loop with 8). It uses a narrow band where a
// snare cracks (two 2 kHz band-passes in series) and counts an onset there only when that band
// is a real share of the whole sound (kills kick leakage) and rose more than hats would make it
// rise (kills hats). Tuned offline on the box's test signals, then on the box.
// MIDI drums still replace audio drums per voice (reader.h).
#include <Arduino.h>
#include <math.h>
#include "../io/adc.h"
#include "../io/panel.h"

namespace listen::audio {

struct Out {
    volatile float    level = 0.f;               // 0..1 loudness, normalised to the recent peak
    volatile float    bass = 0.f, mid = 0.f, high = 0.f;   // 0..1, each to its own peak
    volatile float    rawPeak = 0.f;             // un-normalised level (fraction of full scale)
    volatile float    dc = 2048.f;               // input's resting level, ADC counts: ≈ 2048 = bias OK
    volatile uint32_t kicks = 0, snares = 0, hats = 0;     // onset counters (core 0 diffs them)
    volatile bool     present = false;           // signal above the gate recently
};
inline Out out;

// Two-pole filter (RBJ cookbook, transposed direct form II): steeper than the one-poles above,
// which is what the snare detector needs.
struct Biquad {
    float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void bandpass(float f0, float q) { set(f0, q, true); }    // 0 dB at f0
    void highpass(float f0, float q) { set(f0, q, false); }
    float operator()(float x) {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
private:
    void set(float f0, float q, bool bp) {
        const float w = 6.2831853f * f0 / adc::FS, c = cosf(w), al = sinf(w) / (2.f * q), a0 = 1.f + al;
        if (bp) { b0 = al / a0; b1 = 0.f; b2 = -al / a0; }
        else    { b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; }
        a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
    }
};

// Snare detector (see the top). On the box, synthetic 120 BPM drums from a laptop's line out: snares
// alone 8/8, loop with kick + hats on the same beat 9/8 (was 32), kicks alone 0 (was 15), hats alone
// 1 (was 31), silence and steady tones 0. The loop 12 dB quieter gives 6/8: the floor rule costs
// quiet snares while the line in is this noisy.
constexpr float kSnareHz     = 2000.f;  // centre of the snare band (two band-passes, Q 0.8)
constexpr float kTopHz       = 7000.f;  // above this it's hats and cymbals
constexpr float kSnareShare  = 0.10f;   // snare band ≥ this × the overall recent peak (a kick leaks ~0.05)
constexpr float kSnareVsTop  = 0.30f;   // its rise ≥ this × the top band's rise (a hat gives ≤ ~0.2)
constexpr float kSnareFloor  = 4.0f;    // snare band ≥ this × its own resting level. On the box the line
                                        // in's noise peaks at ≈ 2× that level and a snare reaches 7–20×;
                                        // without it the noise alone fired 16 snares in 5 s of silence.

struct State {
    // coefficients (begin())
    float aDc = 0, aB = 0, aM1 = 0, aM2 = 0, aH = 0, relS = 0, slowK = 0, peakR = 0;
    float flDown = 0, flUp = 0;                          // snare band's resting-level tracker
    Biquad sn1, sn2, top;                                // snare band ×2, top band
    // per-sample filters and envelopes
    float dc = 2048.f, b1 = 0, b2 = 0, m1 = 0, m2 = 0, hl = 0;
    float eB = 0, eM = 0, eH = 0, eA = 0, eS = 0, eT = 0;
    // per-tick
    float avgB = 0, avgM = 0, avgH = 0, avgS = 0, avgT = 0;
    float floorS = 1.f;                                  // snare band at rest: falls in 50 ms, rises in 3 s
    float pkA = 1e-3f, pkB = 1e-3f, pkM = 1e-3f, pkH = 1e-3f;
    uint32_t ms = 0, lastK = 0, lastS = 0, lastHt = 0, lastLoud = 0;
    bool loudSeen = false;
};
inline State s;

inline float onePole(float fc) { return 1.f - expf(-6.2831853f * fc / adc::FS); }

inline void begin() {
    s.aDc = onePole(8.f);
    s.aB  = onePole(120.f);
    s.aM1 = onePole(1000.f);
    s.aM2 = onePole(4000.f);
    s.aH  = onePole(5000.f);
    s.sn1.bandpass(kSnareHz, 0.8f);
    s.sn2.bandpass(kSnareHz, 0.8f);
    s.top.highpass(kTopHz, 0.707f);
    s.relS  = expf(-1.f / (0.040f * adc::FS));           // envelope release 40 ms
    s.slowK = 1.f - expf(-1.f / (0.25f * adc::TICK_HZ));  // onset reference average, 250 ms
    s.peakR = expf(-1.f / (4.0f * adc::TICK_HZ));         // normalising peak release, 4 s
    s.flDown = 1.f - expf(-1.f / (0.05f * adc::TICK_HZ));  // snare floor follows dips in 50 ms
    s.flUp   = 1.f - expf(-1.f / (3.0f  * adc::TICK_HZ));  // and rises over 3 s (pads, steady noise)
}

// 32 kHz
inline void sample(uint16_t raw) {
    s.dc += (raw - s.dc) * s.aDc;
    const float x = (raw - s.dc) * (1.f / 2048.f);       // ±1 = full ADC swing
    s.b1 += (x - s.b1) * s.aB;  s.b2 += (s.b1 - s.b2) * s.aB;   // bass: 2-pole LP 120 Hz
    s.m1 += (x - s.m1) * s.aM1; s.m2 += (x - s.m2) * s.aM2;     // mid: LP 4k − LP 1k
    s.hl += (x - s.hl) * s.aH;                                  // high: x − LP 5k
    s.eB = fmaxf(fabsf(s.b2),        s.eB * s.relS);
    s.eM = fmaxf(fabsf(s.m2 - s.m1), s.eM * s.relS);
    s.eH = fmaxf(fabsf(x - s.hl),    s.eH * s.relS);
    s.eA = fmaxf(fabsf(x),           s.eA * s.relS);
    s.eS = fmaxf(fabsf(s.sn2(s.sn1(x))), s.eS * s.relS);       // snare band
    s.eT = fmaxf(fabsf(s.top(x)),        s.eT * s.relS);       // top band (hats)
}

// 1 kHz
inline void tick() {
    s.ms++;
    if (s.ms < 500u) return;                             // let the DC tracker settle after boot

    // P2 = sensitivity, as the gate: full CCW = only loud signals (5 % of full scale), full CW =
    // reacts to 0.05 %. Above the gate everything is normalised by its recent peak, so the show
    // looks the same at any input level.
    const float gate = 0.05f * powf(10.f, -2.f * panel::sensitivity());
    if (s.eA > gate) { s.lastLoud = s.ms; s.loudSeen = true; }
    const bool present = s.loudSeen && (s.ms - s.lastLoud) < 1500u;
    out.present = present;
    out.rawPeak = s.eA;
    out.dc = s.dc;

    s.pkA = fmaxf(s.eA, fmaxf(s.pkA * s.peakR, gate));
    s.pkB = fmaxf(s.eB, fmaxf(s.pkB * s.peakR, gate * 0.5f));
    s.pkM = fmaxf(s.eM, fmaxf(s.pkM * s.peakR, gate * 0.5f));
    s.pkH = fmaxf(s.eH, fmaxf(s.pkH * s.peakR, gate * 0.25f));
    if (present) {
        out.level = s.eA / s.pkA;
        out.bass  = s.eB / s.pkB;
        out.mid   = s.eM / s.pkM;
        out.high  = s.eH / s.pkH;
        // onsets: jump over the slow average, above a floor, with a refractory time
        if (s.eB > s.avgB * 1.6f && s.eB > s.pkB * 0.35f && s.ms - s.lastK  > 150u) { s.lastK  = s.ms; out.kicks  = out.kicks + 1; }
        if (s.eS > s.avgS * 1.6f && s.eS > s.pkA * kSnareShare && s.eS > s.floorS * kSnareFloor &&
            s.eS - s.avgS > kSnareVsTop * (s.eT - s.avgT) && s.ms - s.lastS > 150u) { s.lastS = s.ms; out.snares = out.snares + 1; }
        if (s.eH > s.avgH * 1.7f && s.eH > s.pkH * 0.20f && s.ms - s.lastHt >  70u) { s.lastHt = s.ms; out.hats   = out.hats + 1; }
    } else {
        out.level = 0.f; out.bass = 0.f; out.mid = 0.f; out.high = 0.f;
    }
    s.avgB += (s.eB - s.avgB) * s.slowK;
    s.avgM += (s.eM - s.avgM) * s.slowK;
    s.avgH += (s.eH - s.avgH) * s.slowK;
    s.avgS += (s.eS - s.avgS) * s.slowK;
    s.avgT += (s.eT - s.avgT) * s.slowK;
    s.floorS += (s.eS - s.floorS) * (s.eS < s.floorS ? s.flDown : s.flUp);
}

}  // namespace listen::audio
