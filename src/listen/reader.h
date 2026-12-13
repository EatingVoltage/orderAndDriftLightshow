#pragma once
// READER — core 0. Merges what core 1 heard (audio_bands.h) and what MIDI said (midi_reader.h)
// into one Music per frame. Per voice: a voice MIDI has played in the last 4 s comes from MIDI
// only (exact); every other voice comes from the audio. MIDI hits also make band envelopes, so a
// MIDI-only set (no line in) still moves level/bass/mid/high. USE_AUDIO 0 (config.h) drops the
// audio entirely: MIDI is the only input.
#include <Arduino.h>
#include <math.h>
#include "music.h"
#include "audio_bands.h"
#include "midi_reader.h"

namespace listen {

class Reader {
public:
    void read(Music& m, uint32_t now, float dt) {
        namespace A = audio;
        namespace M = midi;

#if USE_AUDIO
        // audio onsets, per voice unless MIDI owns that voice right now
        const uint32_t aK = A::out.kicks, aS = A::out.snares, aH = A::out.hats;
        if (!recent(M::s.lastHitMs[M::KICK],  now, 4000u)) m.kick  = aK != pA_[0];
        if (!recent(M::s.lastHitMs[M::SNARE], now, 4000u)) m.snare = aS != pA_[1];
        if (!recent(M::s.lastHitMs[M::HAT],   now, 4000u)) m.hat   = aH != pA_[2];
        pA_[0] = aK; pA_[1] = aS; pA_[2] = aH;
#endif

        // MIDI hits
        if (M::s.hits[M::KICK]  != pM_[M::KICK])  { m.kick  = true; mB_ = 1.f; }
        if (M::s.hits[M::SNARE] != pM_[M::SNARE]) { m.snare = true; mM_ = 1.f; }
        if (M::s.hits[M::HAT]   != pM_[M::HAT])   { m.hat   = true; mH_ = fmaxf(mH_, 0.8f); }
        if (M::s.hits[M::CRASH] != pM_[M::CRASH]) { m.crash = true; mH_ = 1.f; }
        for (int v = 0; v < M::VOICES; v++) pM_[v] = M::s.hits[v];

        // melody
        m.nNotes = M::s.nNotes;
        for (int n = 0; n < M::s.nNotes; n++) {
            m.note[n] = M::s.note[n];
            m.vel[n]  = M::s.vel[n];
            mM_ = fmaxf(mM_, M::s.vel[n] / 127.f);
        }
        M::s.nNotes = 0;

        // per channel: jump to the velocity on a note-on, hold at it while keys are down, then
        // fade to dark in ~1 s
        m.nEv = M::s.nEv;
        for (int e = 0; e < M::s.nEv; e++) {
            m.evCh[e] = M::s.evCh[e]; m.evNote[e] = M::s.evNote[e]; m.evVel[e] = M::s.evVel[e];
            const int c = M::s.evCh[e] - 1;
            chEnv_[c] = fmaxf(chEnv_[c], M::s.evVel[e] / 127.f);
        }
        M::s.nEv = 0;
        const float fall = powf(0.03f, dt);              // ~1 s from full to dark
        const float pUp = 1.f - powf(0.0001f, dt);       // pressure: follows in ~0.1 s up,
        const float pDn = 1.f - powf(0.02f, dt);         //   ~0.25 s down
        m.pressure = 0.f;
        for (int c = 0; c < 16; c++) {
            // a key held over 2 min without any new note on its channel counts as stuck (lost note-off)
            const int   held = recent(M::s.chNoteMs[c], now, 120000u) ? M::heldCount(c) : 0;
            const float pT = held ? M::s.press[c] / 127.f : 0.f;
            pressEnv_[c] += (pT - pressEnv_[c]) * (pT > pressEnv_[c] ? pUp : pDn);
            if (pressEnv_[c] < 0.01f) pressEnv_[c] = 0.f;
            m.chPressure[c] = pressEnv_[c];
            if (pressEnv_[c] > m.pressure) m.pressure = pressEnv_[c];
            // held keys hold the velocity; pressing deeper lifts it
            const float hold = held ? fmaxf(M::s.chVel[c] / 127.f, pressEnv_[c]) : 0.f;
            if (chEnv_[c] < hold) chEnv_[c] = hold;      // pressure can lift a held channel, not only a note-on
            if (chEnv_[c] > hold) chEnv_[c] = hold + (chEnv_[c] - hold) * fall;
            if (chEnv_[c] < 0.01f) chEnv_[c] = 0.f;
            m.chHeld[c]  = (uint8_t)(held > 255 ? 255 : held);
            m.chLevel[c] = chEnv_[c];
        }

        // clock
        m.clock = recent(M::s.lastTickMs, now, 500u);
        m.beat  = M::s.beats != pBeat_; pBeat_ = M::s.beats;
        m.bar   = M::s.bars  != pBar_;  pBar_  = M::s.bars;
        m.bars  = M::s.bars;
        m.barPhase = (M::s.ticks % 96u) / 96.f;
        if (m.beat) {                                   // tempo from beat spacing, smoothed
            if (lastBeatMs_ && now - lastBeatMs_ < 2000u) {
                const float b = 60000.f / (float)(now - lastBeatMs_);
                bpm_ = bpm_ > 0.f ? bpm_ + (b - bpm_) * 0.3f : b;
            }
            lastBeatMs_ = now;
        }
        if (!m.clock) bpm_ = 0.f;
        m.bpm = bpm_;

        // levels: the louder of audio and the MIDI-made envelopes
        const float dec = powf(0.9f, dt * 60.f);
        mB_ *= dec; mM_ *= dec; mH_ *= dec;
#if USE_AUDIO
        m.bass  = fmaxf(A::out.bass, mB_);
        m.mid   = fmaxf(A::out.mid,  mM_);
        m.high  = fmaxf(A::out.high, mH_);
        m.level = fmaxf(A::out.level, 0.8f * fmaxf(mB_, fmaxf(mM_, mH_)));
        m.active = A::out.present || recent(M::s.lastNoteMs, now, 6000u) || m.clock;
#else
        // MIDI only (USE_AUDIO 0): the line in is ignored, levels come from the MIDI envelopes.
        m.bass  = mB_;
        m.mid   = mM_;
        m.high  = mH_;
        m.level = 0.8f * fmaxf(mB_, fmaxf(mM_, mH_));
        m.active = recent(M::s.lastNoteMs, now, 6000u) || m.clock;
#endif
    }

private:
    uint32_t pA_[3] = {}, pM_[midi::VOICES] = {}, pBeat_ = 0, pBar_ = 0, lastBeatMs_ = 0;
    float    bpm_ = 0.f;
    float    mB_ = 0.f, mM_ = 0.f, mH_ = 0.f;
    float    chEnv_[16] = {};
    float    pressEnv_[16] = {};
};

}  // namespace listen
