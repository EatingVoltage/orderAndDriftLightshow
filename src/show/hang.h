#pragma once
// HANG — the install pattern, for hanging the columns. Ignores pots, audio and MIDI.
//   · each column in its own colour — L red, C green, R blue — so you can tell them apart
//   · counted from the floor: every 10th LED brighter, every 50th white
//   · the LAST LED blinks white: dark = the run is shorter than LEDS_PER_STRING, or broken before it
//   · a white dot climbs from the floor every 3 s: where it stops, the data stops
// A wrong colour on a column = an RGB (not GRB) strip; red/green/blue in the wrong places =
// swapped connectors.
#include <Arduino.h>
#include "../io/strips.h"

namespace hang {

static const uint8_t kCol[Strips::S][3] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } };

inline void render(Strips& st, uint32_t now) {
    constexpr int N = Strips::N;
    const int  dot   = (int)((now % 3000u) * N / 3000u);
    const bool blink = (now % 1000u) < 500u;
    for (int k = 0; k < Strips::S; k++)
        for (int i = 0; i < N; i++) {
            uint8_t* p = st.px[k][i];
            const int n = i + 1;                           // counted from 1 at the floor
            if (n % 50 == 0)      { p[0] = p[1] = p[2] = 230; }
            else if (n % 10 == 0) { for (int c = 0; c < 3; c++) p[c] = kCol[k][c]; }
            else                  { for (int c = 0; c < 3; c++) p[c] = (uint8_t)(kCol[k][c] * 100 / 255); }
            if (i >= dot - 1 && i <= dot + 1) { p[0] = p[1] = p[2] = 255; }
            if (i == N - 1) { const uint8_t v = blink ? 255 : 0; p[0] = p[1] = p[2] = v; }
        }
}

// At boot: each column fills upward in its own colour, once.
inline void bootSweep(Strips& st) {
    for (int step = 0; step <= 30; step++) {
        const int top = step * Strips::N / 30;
        for (int k = 0; k < Strips::S; k++)
            for (int i = 0; i < top; i++)
                for (int c = 0; c < 3; c++) st.px[k][i][c] = kCol[k][c];
        st.flush(140);
        delay(33);
    }
    delay(400);
    st.clear();
    st.flush(0);
}

}  // namespace hang
