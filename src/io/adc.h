#pragma once
// ADC — core 1 owns it. Free-running round-robin over GP26 (audio), GP27 (P1), GP28 (P2) at
// 96 kHz total = 32 kHz each, into the FIFO. run() drains it forever: every audio sample goes to
// onSample; every 32 of them (1 kHz) the pots are averaged and onTick runs.
// Core 0 must NEVER call analogRead(): the ADC belongs to this loop.
#include <Arduino.h>
#include <hardware/adc.h>
#include "../config.h"

namespace adc {

constexpr float FS      = 32000.f;   // audio samples per second
constexpr float TICK_HZ = 1000.f;    // onTick rate

struct Shared {                       // written by core 1, read by core 0
    volatile float    pot1 = 0.5f, pot2 = 0.5f;   // 0..1
    volatile uint32_t overruns = 0;               // FIFO overflows (core 1 fell behind)
};
inline Shared g;

namespace detail {
inline void start() {
    adc_run(false);
    while (!(adc_hw->cs & ADC_CS_READY_BITS)) tight_loop_contents();
    adc_fifo_drain();
    adc_hw->fcs = adc_hw->fcs | ADC_FCS_OVER_BITS | ADC_FCS_UNDER_BITS;   // write-1-to-clear
    adc_select_input(0);                          // round-robin starts at AIN0 = GP26
    adc_set_round_robin(0b0111);                  // AIN0, AIN1, AIN2
    adc_run(true);
}
}  // namespace detail

inline void begin() {
    adc_init();
    adc_gpio_init(PIN_AUDIO);
    adc_gpio_init(PIN_POT1);
    adc_gpio_init(PIN_POT2);
    adc_fifo_setup(true, false, 1, true, false);  // FIFO on, no DMA, err flag in bit 15, 12-bit
    adc_set_clkdiv(499.f);                        // 48 MHz / 500 = 96 kHz total
    detail::start();
}

using SampleFn = void (*)(uint16_t raw);
using TickFn   = void (*)();

// Never returns. Call from loop1().
[[noreturn]] inline void run(SampleFn onSample, TickFn onTick) {
    int ch = 0, n = 0;
    uint32_t acc1 = 0, acc2 = 0;
    float p1 = 0.5f, p2 = 0.5f;
    for (;;) {
        if (adc_hw->fcs & ADC_FCS_OVER_BITS) {     // fell behind: resync the channel order
            g.overruns = g.overruns + 1;
            detail::start();
            ch = 0;
            continue;
        }
        const uint16_t raw = adc_fifo_get_blocking() & 0x0FFF;
        const int c = ch;
        if (++ch == 3) ch = 0;
        if (c == 1) { acc1 += raw; continue; }
        if (c == 2) { acc2 += raw; continue; }

        onSample(raw);
        if (++n < 32) continue;
        n = 0;
        p1 += ((float)acc1 / (32.f * 4095.f) - p1) * 0.08f;   // average of 32, lightly smoothed
        p2 += ((float)acc2 / (32.f * 4095.f) - p2) * 0.08f;
        acc1 = acc2 = 0;
        g.pot1 = p1;
        g.pot2 = p2;
        onTick();
    }
}

}  // namespace adc
