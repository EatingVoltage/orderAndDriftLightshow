#pragma once
// PANEL — core 0. Two buttons (to GND, internal pull-ups), two status LEDs (PWM), and what the
// pots mean (they're sampled on core 1 by io/adc.h). With FITTED_POTS 0 the pots are ignored.
#include <Arduino.h>
#include "../config.h"
#include "adc.h"

namespace panel {

enum Event : uint8_t { NONE = 0, B1_TAP, B2_TAP, B1_LONG, B2_LONG, BOTH_LONG };

struct Btn {
    uint8_t  pin;
    bool     down = false, used = false;    // used = this press already fired something
    uint32_t t0 = 0, lastChange = 0;
};
inline Btn  b1{ PIN_BTN1 }, b2{ PIN_BTN2 };
inline bool bothFired = false;

inline void begin() {
    pinMode(PIN_BTN1, INPUT_PULLUP);
    pinMode(PIN_BTN2, INPUT_PULLUP);
    pinMode(PIN_LED_USB, OUTPUT);
    pinMode(PIN_LED_AUDIO, OUTPUT);
}

namespace detail {
inline bool edge(Btn& b, uint32_t now) {      // debounced change, 25 ms
    const bool d = !digitalRead(b.pin);
    if (d == b.down || now - b.lastChange <= 25u) return false;
    b.lastChange = now;
    b.down = d;
    if (d) { b.t0 = now; b.used = false; }
    return true;
}
}  // namespace detail

// Taps fire on release, and only after a press held ≥ 50 ms (a noise spike on the pin is shorter);
// a long press fires once at 1 s. Both held 1 s = BOTH_LONG, and then neither fires anything until
// both are up.
inline Event poll(uint32_t now) {
#if !FITTED_BUTTONS
    (void)now; return NONE;                   // buttons off: their pins can't fire anything
#endif
    const bool c1 = detail::edge(b1, now), c2 = detail::edge(b2, now);
    if (b1.down && b2.down && !bothFired) {
        const uint32_t later = b1.t0 > b2.t0 ? b1.t0 : b2.t0;
        if (now - later >= 1000u) { bothFired = true; b1.used = true; b2.used = true; return BOTH_LONG; }
        return NONE;
    }
    if (!b1.down && !b2.down) bothFired = false;
    if (c1 && !b1.down && !b1.used && now - b1.t0 >= 50u) return B1_TAP;
    if (c2 && !b2.down && !b2.used && now - b2.t0 >= 50u) return B2_TAP;
    if (b1.down && !b2.down && !b1.used && now - b1.t0 >= 1000u) { b1.used = true; return B1_LONG; }
    if (b2.down && !b1.down && !b2.used && now - b2.t0 >= 1000u) { b2.used = true; return B2_LONG; }
    return NONE;
}

// Raw pin state for the status line: 1 = reads as pressed (low).
inline bool rawDown1() { return !digitalRead(PIN_BTN1); }
inline bool rawDown2() { return !digitalRead(PIN_BTN2); }

// P1, or a fixed level when no pots are fitted. Linear: the strips square it (gamma after master).
inline uint8_t brightness() {
#if FITTED_POTS
    return (uint8_t)(MAX_BRIGHT * adc::g.pot1);
#else
    return DEFAULT_BRIGHT;
#endif
}

// P2, 0..1: how quiet a signal the audio still reacts to.
inline float sensitivity() {
#if FITTED_POTS
    return adc::g.pot2;
#else
    return 0.5f;
#endif
}

inline void leds(uint8_t usb, uint8_t audio) {
    analogWrite(PIN_LED_USB, usb);
    analogWrite(PIN_LED_AUDIO, audio);
}

}  // namespace panel
