#pragma once
// USB-MIDI transport — core 0. Adafruit_USBD_MIDI (bundled with the core under usb_stack=tinyusb)
// under the MIDI Library's parser, as ELEMENTS. This file only moves bytes: what a note MEANS is
// listen/midi_reader.h. begin() must run AFTER usbname::apply() and BEFORE Serial.begin(), or the
// composite locks CDC-only and MIDI never enumerates. Every read holds the USB lock (usblock.h).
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
    void (*clock)();
    void (*start)();
};

inline void begin(const Handlers& h) {
    MIDIUSB.setHandleNoteOn(h.noteOn);
    MIDIUSB.setHandleNoteOff(h.noteOff);
    MIDIUSB.setHandleControlChange(h.cc);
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
