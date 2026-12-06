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
};

}  // namespace listen
