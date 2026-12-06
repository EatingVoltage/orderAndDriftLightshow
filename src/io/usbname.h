#pragma once
// Names the CDC FUNCTION ("ORDER AND DRIFT LIGHTSHOW USB Serial") — the string Web Serial's picker
// shows on Windows. PATCHED, not set: Adafruit_USBD_CDC::begin() hardcodes "TinyUSB Serial"
// and bakes its index into the config descriptor before setup(). So we take the config
// buffer, add our string, and write iFunction (CDC IAD) + iInterface (CDC control).
// Never clearConfiguration(): it zeroes bDeviceClass, dropping the composite IAD class.
// Call from setup() BEFORE MIDIUSB.begin(). MIDI stays unnamed (falls back to the product).
//
// Differs from ELEMENTS' copy in one way: the name is 36 chars, past the 32 that TinyUSB's string
// callback copies (Adafruit_USBD_Device::_desc_str). -Wl,--wrap=tud_descriptor_string_cb in
// platformio.ini routes that callback through serve() below, which sends our string whole. Without
// the flag the build fails to link (__real_… undefined), so the name can't silently get cut.

#include <Arduino.h>
#if defined(USE_TINYUSB)
#include <Adafruit_TinyUSB.h>
#endif

namespace usbname {

// Windows adds " (COMn)". The product string (platformio.ini) still goes through the library's
// 32-char buffer: keep it ≤ 32.
constexpr const char* kCdcName = "ORDER AND DRIFT LIGHTSHOW USB Serial";

inline uint8_t cdcIndex = 0;   // string index apply() got for kCdcName (0 = none)

#if defined(USE_TINYUSB)

inline void apply() {
    // Static: TinyUSB keeps this pointer for the life of the device.
    static uint8_t cfg[256];

    // Silently a no-op if cfg is smaller than the live buffer; the walk then finds nothing.
    TinyUSBDevice.setConfigurationBuffer(cfg, sizeof(cfg));

    const uint16_t total = (uint16_t)cfg[2] | ((uint16_t)cfg[3] << 8);
    if (total < 9 || total > sizeof(cfg)) return;

    const uint8_t strid = TinyUSBDevice.addStringDescriptor(kCdcName);
    if (strid == 0) return;   // string table full — 0 is "no string", not slot 0
    cdcIndex = strid;

    for (uint16_t o = 9; o + 2 <= total; ) {
        const uint8_t len  = cfg[o];
        const uint8_t type = cfg[o + 1];
        if (len < 2 || o + len > total) break;

        // IAD: bFunctionClass @4, iFunction @7. TinyUSB emits iFunction = 0.
        if (type == TUSB_DESC_INTERFACE_ASSOCIATION && len >= 8 &&
            cfg[o + 4] == TUSB_CLASS_CDC) {
            cfg[o + 7] = strid;
        }
        // Interface: bInterfaceClass @5, iInterface @8. Only the CDC CONTROL
        // interface is class 0x02 — the data interface is 0x0A and the MIDI
        // pair is 0x01, so neither is touched.
        if (type == TUSB_DESC_INTERFACE && len >= 9 &&
            cfg[o + 5] == TUSB_CLASS_CDC) {
            cfg[o + 8] = strid;
        }
        o += len;
    }
}

// Our string as a USB string descriptor, whole (a descriptor holds up to 126 chars).
inline const uint16_t* serve() {
    static uint16_t d[1 + 126];
    uint8_t n = 0;
    for (const char* p = kCdcName; *p && n < 126; ++p) d[1 + n++] = (uint8_t)*p;   // ASCII → UTF-16
    d[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2u * n + 2u));
    return d;
}

#else
inline void apply() {}   // core's own USB stack — no TinyUSB descriptors to name
#endif

} // namespace usbname

#if defined(USE_TINYUSB)
// The USB stack's string request, wrapped (see the top): ours whole, the rest from the library.
extern "C" uint16_t const* __real_tud_descriptor_string_cb(uint8_t index, uint16_t langid);
extern "C" uint16_t const* __wrap_tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    if (index != 0 && index == usbname::cdcIndex) return usbname::serve();
    return __real_tud_descriptor_string_cb(index, langid);
}
#endif
