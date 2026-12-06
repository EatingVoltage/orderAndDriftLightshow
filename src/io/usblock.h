#pragma once

// usb::Lock — hold TinyUSB's __usb_mutex around every thread-mode call that can claim an
// endpoint (MIDI writes/reads). tu_edpt_claim() takes a real pico mutex WAIT_FOREVER, and
// the USB task runs in a soft IRQ on the same core: an IRQ landing mid-claim deadlocks
// core 0. usb_task_irq() skips tud_task() while we hold __usb_mutex, so the destructor
// runs it before letting go. A failed try = this thread already holds it (nested no-op).
// (Copied from ELEMENTS SYNTH src/usblock.h.)

#if defined(USE_TINYUSB) && !defined(SIM)
#include <Adafruit_TinyUSB.h>
#include <pico/mutex.h>

extern mutex_t __usb_mutex;   // Adafruit_TinyUSB_rp2040.cpp — usb_task_irq()'s guard

namespace usb {
struct Lock {
    bool held;
    Lock() : held(mutex_try_enter(&__usb_mutex, nullptr)) {}
    ~Lock() {
        if (!held) return;
        tud_task();
        mutex_exit(&__usb_mutex);
    }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;
};
}  // namespace usb
#else
namespace usb { struct Lock { Lock() {} }; }
#endif
