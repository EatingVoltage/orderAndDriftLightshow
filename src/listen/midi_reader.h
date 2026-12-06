#pragma once
// MIDI READER — core 0. What incoming notes MEAN. The DAW sends ALL its MIDI with no setup, so
// channels can't be trusted (.grill/lightshow-box.md):
//   · drums: today the GM map on ch10 only. drumVoice() is where per-channel learning goes, so
//     a set that sends everything on ch1 still finds its kick.
//   · every other note = melody.
//   · clock → beats and bars (4/4), Start resets the bar count.
//   · ch16 cues only with -D MIDI_CUES: with all MIDI sent, a track on ch16 would otherwise fire
//     strobes and blackouts mid-song. Momentary 36 strobe, 37 blackout, 38 white, 39 freeze;
//     latching 48+ mood, 60+ palette, 47 back to auto.
#include <Arduino.h>

namespace listen::midi {

enum Voice : uint8_t { KICK = 0, SNARE, HAT, CRASH, VOICES };

struct Cues {
    bool   strobe = false, blackout = false, white = false, freeze = false;   // held
    int8_t mood = -1, pal = -1;        // a latching pick waiting to be taken (-1 = none)
    bool   toAuto = false;
};

struct State {
    uint32_t lastActMs = 0, lastNoteMs = 0, lastTickMs = 0;
    uint32_t ticks = 0, beats = 0, bars = 0, notesIn = 0;
    uint32_t hits[VOICES] = {};        // per-voice counters (the reader diffs them)
    uint32_t lastHitMs[VOICES] = {};   // per voice: a MIDI kick overrides only the audio kick
    uint8_t  note[8] = {}, vel[8] = {};
    int      nNotes = 0;
    Cues     cue;
};
inline State s;

// Which drum voice is this note, or -1 for melody.
inline int drumVoice(uint8_t ch, uint8_t note) {
    if (ch != 10) return -1;
    switch (note) {
        case 35: case 36:                                         return KICK;
        case 37: case 38: case 39: case 40:
        case 41: case 43: case 45: case 47: case 48: case 50:     return SNARE;   // + toms
        case 49: case 51: case 52: case 53: case 55: case 57: case 59: return CRASH;
        default:                                                  return HAT;     // 42/44/46 + percussion
    }
}

#ifdef MIDI_CUES
inline bool cueOn(uint8_t note) {
    switch (note) {
        case 36: s.cue.strobe   = true; return true;
        case 37: s.cue.blackout = true; return true;
        case 38: s.cue.white    = true; return true;
        case 39: s.cue.freeze   = true; return true;
        case 47: s.cue.toAuto   = true; return true;
        default: break;
    }
    if (note >= 48 && note < 60) { s.cue.mood = (int8_t)(note - 48); return true; }
    if (note >= 60 && note < 76) { s.cue.pal  = (int8_t)(note - 60); return true; }
    return true;
}
inline void cueOff(uint8_t note) {
    switch (note) {
        case 36: s.cue.strobe   = false; break;
        case 37: s.cue.blackout = false; break;
        case 38: s.cue.white    = false; break;
        case 39: s.cue.freeze   = false; break;
        default: break;
    }
}
#endif

inline void onNoteOff(byte ch, byte note, byte) {
    s.lastActMs = millis();
#ifdef MIDI_CUES
    if (ch == 16) cueOff(note);
#else
    (void)ch; (void)note;
#endif
}

inline void onNoteOn(byte ch, byte note, byte vel) {
    if (vel == 0) { onNoteOff(ch, note, 0); return; }
    const uint32_t now = millis();
    s.lastActMs = now;
#ifdef MIDI_CUES
    if (ch == 16 && cueOn(note)) return;
#endif
    s.lastNoteMs = now;
    s.notesIn++;
    const int v = drumVoice(ch, note);
    if (v >= 0) { s.hits[v]++; s.lastHitMs[v] = now; return; }
    if (s.nNotes < 8) { s.note[s.nNotes] = note; s.vel[s.nNotes] = vel; s.nNotes++; }
}

inline void onCC(byte, byte, byte) { s.lastActMs = millis(); }

inline void onClock() {
    s.lastTickMs = millis();
    if (s.ticks % 24u == 0) s.beats++;
    if (s.ticks % 96u == 0) s.bars++;
    s.ticks++;
}

inline void onStart() { s.ticks = 0; s.bars = 0; }

}  // namespace listen::midi
