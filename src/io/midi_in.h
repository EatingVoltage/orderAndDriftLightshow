#pragma once
// USB-MIDI transport — core 0. Adafruit_USBD_MIDI (bundled with the core under usb_stack=tinyusb)
// under the MIDI Library's parser, as ELEMENTS. This file only moves bytes: what a note MEANS is
// listen/midi_reader.h. begin() must run AFTER usbname::apply() and BEFORE Serial.begin(), or the
// composite locks CDC-only and MIDI never enumerates. Every read holds the USB lock (usblock.h).
//
// MIDI_PORTS (platformio.ini): virtual ports in the one USB cable. 2 = TEST for the mioXL: does its
// host jack show the box's second port as its own routable port (for the Osmose's MPE)? Today the
// parser reads both ports merged, so port 2 plays exactly like port 1.
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <MIDI.h>
#include "usblock.h"

Adafruit_USBD_MIDI usbMidi;
MIDI_CREATE_INSTANCE(Adafruit_USBD_MIDI, usbMidi, MIDIUSB);

namespace midi_in {

struct Handlers {
    void (*noteOn)(byte ch, byte note, byte vel);
    void (*noteOff)(byte ch, byte note, byte vel);
    void (*cc)(byte ch, byte num, byte val);
    void (*pressure)(byte ch, byte val);              // channel aftertouch (MPE: per note, one channel each)
    void (*polyPressure)(byte ch, byte note, byte val);
    void (*clock)();
    void (*start)();
};

#ifndef MIDI_PORTS
#define MIDI_PORTS 1
#endif

inline void begin(const Handlers& h) {
#if MIDI_PORTS > 1
    usbMidi.setCables(MIDI_PORTS);                // before MIDIUSB.begin(): it adds the descriptor
    usbMidi.setCableName(1, "LIGHTSHOW 1");
    usbMidi.setCableName(2, "LIGHTSHOW 2");
#endif
    MIDIUSB.setHandleNoteOn(h.noteOn);
    MIDIUSB.setHandleNoteOff(h.noteOff);
    MIDIUSB.setHandleControlChange(h.cc);
    MIDIUSB.setHandleAfterTouchChannel(h.pressure);
    MIDIUSB.setHandleAfterTouchPoly(h.polyPressure);
    MIDIUSB.setHandleClock(h.clock);
    MIDIUSB.setHandleStart(h.start);
    MIDIUSB.begin(MIDI_CHANNEL_OMNI);
    MIDIUSB.turnThruOff();                        // never echo
}

// A few messages per pass; each read under the USB lock.
inline void poll() {
    for (int i = 0; i < 16 && tud_midi_available(); i++) { usb::Lock l; MIDIUSB.read(); }
}

inline bool mounted() { return TinyUSBDevice.mounted(); }

}  // namespace midi_in
