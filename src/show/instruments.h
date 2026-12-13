#pragma once
// INSTRUMENTS — the instrument check (mode INSTR). Every MIDI channel has its own colour; the
// columns show the mix of the channels sounding right now, each weighted by its level
// (listen::Music chLevel: the velocity while keys are held, or the pressure if deeper, fading out
// in ~1 s after release).
// A note-on also marks its pitch on the column in its channel's colour (low notes at the floor),
// so a single instrument can be picked out of the mix.
// Reads only listen::Music. Names and colours: the live setup (memory / todo.md channel map).
#include <Arduino.h>
#include <math.h>
#include "../listen/music.h"
#include "lightshow.h"

namespace instruments {

struct Inst { const char* name; uint8_t r, g, b; };

// Index = MIDI channel - 1. "?" = not known yet: still its own colour, so a new one shows up.
static constexpr Inst kInst[16] = {
    { "Minilogue", 255,   0, 160 },   //  1 magenta
    { "Osmose",      0, 255,  60 },   //  2 green — its MPE channels merged onto ch2 by the mioXL
    { "ch3?",      255, 230,   0 },   //  3 yellow
    { "ch4?",        0, 110, 255 },   //  4 blue
    { "Nord",      255, 110,   0 },   //  5 amber
    { "ch6?",      130, 255,   0 },   //  6 lime
    { "ch7?",      255,   0,  30 },   //  7 red
    { "ch8?",        0, 255, 190 },   //  8 aqua
    { "Gitarre",   255, 190, 110 },   //  9 warm white
    { "Drums",     255, 255, 255 },   // 10 white
    { "ch11?",     150,   0, 255 },   // 11 violet
    { "Gitarre",   255, 190, 110 },   // 12 warm white
    { "ch13?",     255,  60,   0 },   // 13 orange
    { "ch14?",       0,  40, 255 },   // 14 deep blue
    { "Micro",       0, 210, 255 },   // 15 cyan
    { "Micro",       0, 210, 255 },   // 16 cyan
};

struct Mark { float pos = 0.f, life = 0.f; uint8_t r = 0, g = 0, b = 0; };
inline Mark marks[24];
inline int  nextMark = 0;

inline void render(ls::Bar& bar, const listen::Music& m, uint32_t now, float dt) {
    constexpr int N = ls::N;

    // the mix: colours weighted by activity; brightness follows the most active channel
    float r = 0.f, g = 0.f, b = 0.f, sum = 0.f, top = 0.f;
    for (int c = 0; c < 16; c++) {
        const float w = m.chLevel[c];
        if (w <= 0.f) continue;
        r += w * kInst[c].r; g += w * kInst[c].g; b += w * kInst[c].b;
        sum += w; if (w > top) top = w;
    }
    if (sum > 0.f) {
        const float v = (top > 1.f ? 1.f : top) / sum;      // brightness = the most active channel
        for (int i = 0; i < N; i++) bar.setRGB(i, (uint8_t)(r * v), (uint8_t)(g * v), (uint8_t)(b * v));
    } else {
        // nothing sounding: dark, with a slow faint glow on the bottom 6 LEDs (the box is alive)
        bar.fill(0);
        const uint8_t v = (uint8_t)(10 + 8 * sinf(now * 0.002f));
        for (int i = 0; i < 6; i++) bar.setRGB(i, v, v, v);
    }

    // note marks: pitch → height (MIDI 24..96 over the column), the channel's colour, 0.8 s
    for (int e = 0; e < m.nEv; e++) {
        const int c = m.evCh[e] - 1;
        if (c < 0 || c > 15) continue;
        Mark& k = marks[nextMark++ % 24];
        float t = (m.evNote[e] - 24) / 72.f; t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
        k.pos = t * (N - 1); k.life = 0.4f + 0.6f * m.evVel[e] / 127.f;
        k.r = kInst[c].r; k.g = kInst[c].g; k.b = kInst[c].b;
    }
    for (auto& k : marks) {
        if (k.life <= 0.f) continue;
        for (int d = -5; d <= 5; d++) {
            const float a = k.life * (1.f - fabsf((float)d) / 6.f);
            const int   i = (int)k.pos + d;
            bar.setRGB(i, (uint8_t)(k.r * a + (i >= 0 && i < N ? bar.r[i] : 0) * (1.f - a)),
                          (uint8_t)(k.g * a + (i >= 0 && i < N ? bar.g[i] : 0) * (1.f - a)),
                          (uint8_t)(k.b * a + (i >= 0 && i < N ? bar.b[i] : 0) * (1.f - a)));
        }
        k.life -= dt / 0.8f;
    }
}

}  // namespace instruments
