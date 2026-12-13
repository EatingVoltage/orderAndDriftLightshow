#pragma once
// MUSIC — the one interface between listening and the show. Everything the show knows about the
// music arrives in this struct, once per frame, filled by listen::Reader (audio + MIDI) or
// listen::Demo. New inputs (TRS MIDI, drum sorting, a beat tracker, sections) fill more of it;
// the show never reads an input directly.
#include <stdint.h>

namespace listen {

// The electronic arc (.grill/lightshow-box.md). A false DROP is worse than a missed one.
enum class Section : uint8_t { GROOVE = 0, BREAK, BUILD, DROP };
constexpr const char* kSectionName[] = { "GROOVE", "BREAK", "BUILD", "DROP" };

struct Music {
    // loudness and bands, 0..1, normalised to their own recent peaks
    float level = 0.f, bass = 0.f, mid = 0.f, high = 0.f;
    // hits this frame
    bool  kick = false, snare = false, hat = false, crash = false;
    // melody note-ons this frame
    int     nNotes = 0;
    uint8_t note[8] = {}, vel[8] = {};
    // MIDI clock (4/4 assumed)
    bool     clock = false;                 // clock running
    bool     beat = false, bar = false;     // a quarter / a bar line passed this frame
    float    barPhase = 0.f;                // 0..1 within the bar
    uint32_t bars = 0;                      // bars since Start
    float    bpm = 0.f;                     // from the clock; 0 = unknown
    // per MIDI channel (index = channel - 1), every note incl. drums: how active it is, 0..1
    // (jumps to the velocity on a note-on, holds while keys are down, fades after), keys held
    float   chLevel[16] = {};
    uint8_t chHeld[16] = {};
    // pressure (aftertouch) per channel while keys are held, 0..1, eased; and the most pressed channel
    float   chPressure[16] = {};
    float   pressure = 0.f;
    // every note-on this frame with its channel (drums too), for looks that show who played
    int     nEv = 0;
    uint8_t evCh[16] = {}, evNote[16] = {}, evVel[16] = {};
    // any music at all (audio above the gate, MIDI notes, or clock)
    bool active = false;
    // where we are in the song
    Section section = Section::GROOVE;
    bool    sectionChanged = false;
};

// A timestamp of 0 = never happened, so a fresh boot is not "just arrived".
inline bool recent(uint32_t t, uint32_t now, uint32_t ms) { return t != 0 && now - t < ms; }

}  // namespace listen
