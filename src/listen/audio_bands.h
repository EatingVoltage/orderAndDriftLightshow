#pragma once
// AUDIO BANDS — core 1, fed sample by sample by io/adc.h. Splits the mono line into bass / mid /
// high, each with a peak envelope; an onset is the envelope jumping well above its own slow
// average. Results go to `out` (single writer, 32-bit fields; core 0 only reads).
//
// Bands checked offline on a synthetic 120 BPM mix (kick 16/16, hats 31/32 at line level).
// Snare is the weak one: one-pole filters can't keep the kick and hats out of the mid band, so
// from audio alone it also fires on most beats. MIDI drums replace it per voice (reader.h).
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

struct State {
    // coefficients (begin())
    float aDc = 0, aB = 0, aM1 = 0, aM2 = 0, aH = 0, relS = 0, slowK = 0, peakR = 0;
    // per-sample filters and envelopes
    float dc = 2048.f, b1 = 0, b2 = 0, m1 = 0, m2 = 0, hl = 0;
    float eB = 0, eM = 0, eH = 0, eA = 0;
    // per-tick
    float avgB = 0, avgM = 0, avgH = 0;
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
    s.relS  = expf(-1.f / (0.040f * adc::FS));           // envelope release 40 ms
    s.slowK = 1.f - expf(-1.f / (0.25f * adc::TICK_HZ));  // onset reference average, 250 ms
    s.peakR = expf(-1.f / (4.0f * adc::TICK_HZ));         // normalising peak release, 4 s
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
        if (s.eM > s.avgM * 1.6f && s.eM > s.pkM * 0.40f && s.ms - s.lastS  > 150u) { s.lastS  = s.ms; out.snares = out.snares + 1; }
        if (s.eH > s.avgH * 1.7f && s.eH > s.pkH * 0.20f && s.ms - s.lastHt >  70u) { s.lastHt = s.ms; out.hats   = out.hats + 1; }
    } else {
        out.level = 0.f; out.bass = 0.f; out.mid = 0.f; out.high = 0.f;
    }
    s.avgB += (s.eB - s.avgB) * s.slowK;
    s.avgM += (s.eM - s.avgM) * s.slowK;
    s.avgH += (s.eH - s.avgH) * s.slowK;
}

}  // namespace listen::audio
