#pragma once
// SECTIONS — where we are in the song. NOT BUILT YET: always GROOVE. The next show feature
// (.grill/lightshow-box.md), the rules decided:
//   BREAK  4+ bars without a kick (1–2 bar fills never count: a false drop is worse than a missed one)
//   BUILD  after a BREAK: density and highs rising, snare rolls
//   DROP   the first kick after a BREAK/BUILD, on a bar line (clock); one frame, then GROOVE
// Bars come from MIDI clock; the DEMO song plays this exact arc, so it can be tested with nothing
// plugged in.
#include "music.h"

namespace listen {

class Sections {
public:
    void update(Music& m) {
        m.section = cur_;
        m.sectionChanged = false;
    }

private:
    Section cur_ = Section::GROOVE;
};

}  // namespace listen
