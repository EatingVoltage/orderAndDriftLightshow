# Grill: standalone lightshow box (ORDER AND DRIFT LIGHTSHOW)

Named `orderAndDriftLightshow` on 2026-12-06; BLINKY LIGHTS was the provisional name.
Date: 2026-12-06 (two sessions, same day)

## Intent
A box that drives three WS2812 columns as a stage light show for the owner's own live sets
(laptop/DAW, electronic 4/4). It must need no setup and no playing: the set sends all its MIDI
plus clock to the box, a line feed goes in, and the lights follow the song's sections on their own.
Built on the RP2350-Zero, as ELEMENTS. For the owner first; built cleanly enough that a PCB/kit
later is a hardware job, not a rewrite.

## Constraints
- RP2350-Zero (RP2350A): 4 ADC pins only (GP26–29).
- Box powered by USB only. Each 300-LED column has its own external 5 V supply; grounds
  joined, supply +5 V never touches the box.
- USB naming law (global CLAUDE.md): manufacturer eatingVoltage, product + CDC function named.
- No setup, no active playing. One-time DAW switches (send MIDI + clock to the box) are fine.

## Key decisions
- Decision: USB MIDI from the laptop/DAW (device mode). Reason: the live set is a DAW set;
  ELEMENTS is not in it. Alternative considered: TRS MIDI in for ELEMENTS (GP0/GP1 kept free).
- Decision: the DAW sends ALL its MIDI + clock to the box; channels are unknown, assume the
  worst (everything on one channel). Reason: no setup. Consequence: drums must eventually be
  told from melody by behaviour, not by channel; ch10 still counts as drums when it's used.
- Decision: the ch16 cue channel is OFF by default (build flag MIDI_CUES). Reason: with all MIDI
  sent, any track on ch16 would fire strobes/blackouts mid-song. Alternative considered: cues on by
  default (first session's plan, made when MIDI was meant to be curated).
- Decision: MIDI overrides audio drum detection PER VOICE (a MIDI kick silences only the audio
  kick). Reason: mixed sets, MIDI kick + audio-loop hats. Alternative considered: any ch10 note
  mutes all audio drums (v1; went dark on mixed drums).
- Decision: the next show work is SECTIONS, not more moods. Pre-mortem: "boring after 20 minutes";
  the fix chosen: follow the sections. Alternatives considered: a look per song, simply more moods.
- Decision: the electronic arc: GROOVE → BREAK (4+ bars without kick) → BUILD (density and
  highs rise, snare rolls) → DROP (first kick after a break, on a bar line). Reason: owner's music.
- Decision: a false drop is worse than a missed one, so 4 bars without a kick before BREAK; 1–2 bar
  fills never count. Reason: a wrong burst draws attention to the error.
- Decision: three vertical columns L/C/R, 300 LEDs each, data in at the floor. Mono input
  (L+R summed in analog); L/C/R placement comes from the music, not the stereo field.
- Decision: two pots (P1 brightness, P2 sensitivity), two buttons, two status LEDs (USB, AUDIO).
- Decision: the show engine is ELEMENTS' lightshow, ported (show/lightshow.h): moods × palettes as
  independent crossfaded axes, energy-weighted selection, and the white layer on top for events
  (kick flash/strobe/ring, hat glitter, cymbal streaks, the drop's landing burst). Only its music
  reader is new (reads listen::Music). Reason: owner's call — a proven, tuned engine as the
  starting point. Alternative considered: the small fresh 5-mood engine of the first prototype (dropped).
- Decision: today = the LEDs light up reliably while the columns are hung, inside a layered
  structure (io → listen → Music → show) that sections, MIDI drum sorting and the ELEMENTS mood
  port grow into. Three modes: HANG (install pattern, the start mode today), DEMO (built-in
  120 BPM song), SHOW (audio + MIDI).

## Surfaced assumptions
- USB MIDI cannot come straight from ELEMENTS or another USB synth (both are devices).
- "No setup" still allows switching MIDI + clock output on once in the DAW.
- Drop detection needs the clock for bar lines; without clock it falls back to audio and gets
  coarser.
- The v1 audio snare detector fires on most beats (one-pole bands can't separate it); MIDI drums
  are exact.

## Open questions
- Where the box sits at a gig and how far the columns are: decides plain buffered lines (≤3 m)
  versus differential drivers (RS-485 per line). Venue-dependent, not decided.
- Enclosure.
- How each ported ELEMENTS mood maps onto three vertical columns.

## Out of scope (for now)
- PCB, kit, manual, Companion/devpanel integration.
- TRS MIDI in, USB host mode.
- Per-song looks and programmed light tracks.
