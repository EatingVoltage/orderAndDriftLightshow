#pragma once
// DEMO — a built-in 120 BPM song, so the columns show the show with nothing plugged in. It fills
// a Music exactly like the Reader, so whatever the show does with real music it does here.
// 32-bar loop, the electronic arc the sections will detect:
//   bars  0–23  GROOVE  kick 4/4, snare on 2 + 4, hats on 8ths, a melody note now and then
//   bars 24–27  BREAK   no kick, no snare, hats only
//   bars 28–31  BUILD   no kick, snare 8ths then 16ths
//   bar   0     DROP    the kick returns, with a crash
#include <Arduino.h>
#include <math.h>
#include "music.h"

namespace listen {

class Demo {
public:
    void read(Music& m, uint32_t now, float dt) {
        if (!started_) { t0_ = now; started_ = true; last16_ = UINT32_MAX; }
        const uint32_t six = (now - t0_) / 125u;            // 16ths at 120 BPM
        if (six != last16_) {                               // a late frame plays only the latest 16th
            last16_ = six;
            const uint32_t step = six % 16u, bar = (six / 16u) % 32u;
            const bool brk = bar >= 24 && bar < 28, build = bar >= 28;
            if (step % 4u == 0) m.beat = true;
            if (step == 0) { m.bar = true; bars_++; }
            if (!brk && !build && step % 4u == 0) { m.kick = true; eB_ = 1.f; }
            if (!brk && !build && (step == 4 || step == 12)) { m.snare = true; eM_ = 1.f; }
            if (build && (bar < 30 ? step % 2u == 0 : true)) { m.snare = true; eM_ = fmaxf(eM_, 0.6f + 0.1f * (bar - 28)); }
            if (step % 2u == 0) { m.hat = true; eH_ = fmaxf(eH_, 0.7f); }
            if (bar == 0 && step == 0 && six > 0) m.crash = true;
            if (!brk && step % 4u == 2 && (rnd() & 1u)) {
                static const uint8_t penta[5] = { 0, 3, 5, 7, 10 };
                m.note[0] = (uint8_t)(48 + 12 * (rnd() % 3u) + penta[rnd() % 5u]);
                m.vel[0]  = (uint8_t)(70 + rnd() % 50u);
                m.nNotes  = 1;
                eM_ = fmaxf(eM_, 0.5f);
            }
        }
        const float dec = powf(0.9f, dt * 60.f);
        eB_ *= dec; eM_ *= dec; eH_ *= dec;
        m.bass = eB_; m.mid = eM_; m.high = eH_;
        m.level = 0.8f * fmaxf(eB_, fmaxf(eM_, eH_));
        m.clock = true;
        m.bpm = 120.f;
        m.bars = bars_;
        m.barPhase = (six % 16u) / 16.f;
        m.active = true;
    }

private:
    bool     started_ = false;
    uint32_t t0_ = 0, last16_ = UINT32_MAX, bars_ = 0, rng_ = 0x2545F491u;
    float    eB_ = 0.f, eM_ = 0.f, eH_ = 0.f;
    uint32_t rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return rng_; }
};

}  // namespace listen
