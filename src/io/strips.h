#pragma once
// Three WS2812 columns — one PIO state machine + one DMA channel each, all on pio0. flush()
// converts the RGB frame to GRB words (gamma, master, current budget) and starts the three
// DMAs together; 300 LEDs take 9 ms on the wire, no CPU. Driver is ELEMENTS' (hw.h), ×3.
#include <Arduino.h>
#include <string.h>
#include <hardware/pio.h>
#include <hardware/dma.h>
#include <hardware/clocks.h>
#include <hardware/gpio.h>
#include "../config.h"
#if STRIP_LIB
#include <Adafruit_NeoPixel.h>   // STRIP_LIB 1: the bitstream comes from Adafruit NeoPixel, not our PIO+DMA
#endif

// ws2812.pio as in the current Pico examples: T1=3, T2=3, T3=4 → 10 cycles/bit. side_set 1 bit,
// wrap 0→3. (Was T1=2, T2=5, T3=3: a 0-bit's high of 2 cycles = 250 ns, the bottom edge of the
// WS2812 spec — and below it with clock jitter. A missed 0 drops a bit, and every colour after it
// shifts: "another pattern shines through".) At the integer divider below (150 MHz / 19 = 7.89 MHz,
// 789 kHz): 0 = 380 ns high + 887 ns low, 1 = 760 ns high + 507 ns low.
static const uint16_t kWsInstr[] = {
    0x6321,  // 0: out  x, 1   side 0 [3]
    0x1223,  // 1: jmp !x, 3   side 1 [2]
    0x1200,  // 2: jmp  0      side 1 [2]
    0xa242,  // 3: nop          side 0 [2]
};
static const pio_program_t kWsProg = { kWsInstr, 4, -1 };

class Strips {
public:
    static constexpr int S = 3;                 // L, C, R
    static constexpr int N = LEDS_PER_STRING;   // index 0 = floor (data enters at the bottom)

    uint8_t px[S][N][3];                        // the frame: linear RGB 0..255, the show writes it
    uint32_t lastMa[S] = {};                    // current estimate of the last flush, after the cap

    void begin(const uint8_t pins[S]) {
#if STRIP_LIB
        for (int k = 0; k < S; k++) {
            np_[k] = new Adafruit_NeoPixel(W, pins[k], NEO_GRB + NEO_KHZ800);
            np_[k]->begin();
        }
        clear();
        flush(0);
        return;
#endif
        const uint off = pio_add_program(pio_, &kWsProg);
        for (int k = 0; k < S; k++) {
            sm_[k] = pio_claim_unused_sm(pio_, true);
            pio_sm_config c = pio_get_default_sm_config();
            sm_config_set_wrap        (&c, off + 0, off + 3);
            sm_config_set_sideset     (&c, 1, false, false);
            sm_config_set_sideset_pins(&c, pins[k]);
            sm_config_set_out_shift   (&c, false, true, 24);   // MSB first, autopull @24
            sm_config_set_fifo_join   (&c, PIO_FIFO_JOIN_TX);
            // INTEGER divider: a fractional one (150 MHz / 8 MHz = 18.75) dithers 18/19 clocks per
            // PIO cycle — bit-to-bit jitter on the wire. 150 / 19 → 789 kHz, well inside the LEDs' range.
            const uint32_t div = (clock_get_hz(clk_sys) + 4000000u) / 8000000u;
            sm_config_set_clkdiv_int_frac(&c, (uint16_t)div, 0);
            pio_gpio_init(pio_, pins[k]);
            // Default pads (4 mA, slow slew) give mushy edges and flicker down the chain.
            gpio_set_drive_strength(pins[k], GPIO_DRIVE_STRENGTH_12MA);
            gpio_set_slew_rate     (pins[k], GPIO_SLEW_RATE_FAST);
            pio_sm_set_consecutive_pindirs(pio_, sm_[k], pins[k], 1, true);
            pio_sm_init(pio_, sm_[k], off, &c);
            pio_sm_set_enabled(pio_, sm_[k], true);

            dma_[k] = dma_claim_unused_channel(true);
            dma_channel_config d = dma_channel_get_default_config(dma_[k]);
            channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
            channel_config_set_read_increment    (&d, true);
            channel_config_set_write_increment   (&d, false);
            channel_config_set_dreq              (&d, pio_get_dreq(pio_, sm_[k], true));
            dma_channel_configure(dma_[k], &d, &pio_->txf[sm_[k]], nullptr, W, false);
        }
        clear();
        flush(0);
    }

    void clear() { memset(px, 0, sizeof(px)); }

    bool busy() const {
#if STRIP_LIB
        return false;                           // the library's show() blocks until it's sent
#endif
        for (int k = 0; k < S; k++) if (dma_channel_is_busy(dma_[k])) return true;
        return false;
    }

    // master 0..255, applied BEFORE gamma ≈ 2.2 (x²/255) — ELEMENTS' order (_ws2812_grb), which
    // its lightshow's master pulse and white layer are tuned against. Then each column is scaled
    // down if its estimate passes STRING_BUDGET_MA (≈20 mA per colour at full, ≈1 mA idle per LED).
    void flush(uint8_t master) {
        // DMA done is not the wire done: the PIO FIFO still shifts out, then the LEDs need a
        // ≥280 µs low to latch. So wait a whole frame's wire time + the latch from the last start.
#if !STRIP_LIB
        while (busy() || time_us_32() - lastStartUs_ < kFrameUs) tight_loop_contents();
#endif
        for (int k = 0; k < S; k++) {
            uint32_t sum = 0;
            uint32_t* out = buf_[k] + LEAD_PIXELS;          // the column; lead pixels filled below
            for (int i = 0; i < N; i++) {
                const uint8_t* p = px[k][i];
                const uint32_t r = gam((uint8_t)(p[0] * master / 255u));
                const uint32_t g = gam((uint8_t)(p[1] * master / 255u));
                const uint32_t b = gam((uint8_t)(p[2] * master / 255u));
                sum += r + g + b;
                out[i] = (g << 24) | (r << 16) | (b << 8);   // GRB in bits 31:8
            }
            const uint32_t idle = (uint32_t)N;
            uint32_t ma = sum * 20u / 255u + idle;
            if (ma > (uint32_t)STRING_BUDGET_MA && STRING_BUDGET_MA > N) {
                const uint32_t f = ((uint32_t)STRING_BUDGET_MA - idle) * 255u / (ma - idle);
                for (int i = 0; i < N; i++) out[i] = scale(out[i], f);
                ma = STRING_BUDGET_MA;
            }
            // Lead pixels show the column's first LED, so the box mirrors the floor. They run on
            // the box's USB 5 V, not the column supply: not in ma (≤ 3 × 60 mA at full white).
            for (int j = 0; j < LEAD_PIXELS; j++) buf_[k][j] = out[0];
            lastMa[k] = ma;
        }
#if STRIP_LIB
        // one column after the other (≈ 9 ms each); the library waits for the latch itself
        for (int k = 0; k < S; k++) {
            for (int j = 0; j < W; j++) {
                const uint32_t w = buf_[k][j];
                np_[k]->setPixelColor(j, (uint8_t)(w >> 16), (uint8_t)(w >> 24), (uint8_t)(w >> 8));
            }
            np_[k]->show();
        }
        return;
#endif
        lastStartUs_ = time_us_32();
        for (int k = 0; k < S; k++) dma_channel_set_read_addr(dma_[k], buf_[k], true);
    }

private:
    // Words on the wire per column: the column + LEAD_PIXELS sacrificial pixels at the box, which
    // regenerate 3.3 V data to full level when there's no 74AHCT125 (WIRING.md). Each shows a copy
    // of its column's first LED.
    static constexpr int      W = N + LEAD_PIXELS;
    static constexpr uint32_t kFrameUs = (uint32_t)W * 31u + 400u;   // ≈ 30.4 µs per LED at 789 kHz + latch
    uint32_t lastStartUs_ = 0;
    PIO      pio_ = pio0;
    uint     sm_[S]  = {};
    int      dma_[S] = { -1, -1, -1 };
    uint32_t buf_[S][W] = {};
#if STRIP_LIB
    Adafruit_NeoPixel* np_[S] = {};
#endif

    static inline uint32_t gam(uint8_t x) { return (uint32_t)x * x / 255u; }
    static inline uint32_t scale(uint32_t w, uint32_t f) {
        return (((w >> 24) * f / 255u) << 24) | ((((w >> 16) & 255u) * f / 255u) << 16)
             | ((((w >> 8) & 255u) * f / 255u) << 8);
    }
};
