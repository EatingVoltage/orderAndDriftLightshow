#pragma once
// LAYOUT — puts the engine's one bar onto the three columns (index 0 = floor on both sides).
// MIRROR today: every column shows the same bar, as ELEMENTS' one strip would look three times.
// This is where per-column variation goes later — the centre leading and the sides answering, or
// one wide picture across L/C/R (.grill/lightshow-box.md).
#include "../io/strips.h"
#include "lightshow.h"

namespace layout {

static_assert(ls::N == Strips::N, "the engine's bar and a column must be the same length");

inline void mirror(const ls::Bar& bar, Strips& st) {
    for (int k = 0; k < Strips::S; k++)
        for (int i = 0; i < Strips::N; i++) {
            uint8_t* p = st.px[k][i];
            p[0] = bar.r[i]; p[1] = bar.g[i]; p[2] = bar.b[i];
        }
}

}  // namespace layout
