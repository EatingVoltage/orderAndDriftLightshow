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

// The standard ws2812.pio (Pico SDK examples). T1=2, T2=5, T3=3 → 10 cycles/bit at 8 MHz
// = 800 kHz. side_set 1 bit, wrap 0→3.
static const uint16_t kWsInstr[] = {
    0x6221,  // 0: out  x, 1   side 0 [2]
    0x1123,  // 1: jmp !x, 3   side 1 [1]
    0x1400,  // 2: jmp  0      side 1 [4]
    0xa442,  // 3: nop          side 0 [4]
};
static const pio_program_t kWsProg = { kWsInstr, 4, -1 };

class Strips {
public:
    static constexpr int S = 3;                 // L, C, R
    static constexpr int N = LEDS_PER_STRING;   // index 0 = floor (data enters at the bottom)

    uint8_t px[S][N][3];                        // the frame: linear RGB 0..255, the show writes it
    uint32_t lastMa[S] = {};                    // current estimate of the last flush, after the cap

    void begin(const uint8_t pins[S]) {
        const uint off = pio_add_program(pio_, &kWsProg);
        for (int k = 0; k < S; k++) {
            sm_[k] = pio_claim_unused_sm(pio_, true);
            pio_sm_config c = pio_get_default_sm_config();
            sm_config_set_wrap        (&c, off + 0, off + 3);
            sm_config_set_sideset     (&c, 1, false, false);
            sm_config_set_sideset_pins(&c, pins[k]);
            sm_config_set_out_shift   (&c, false, true, 24);   // MSB first, autopull @24
            sm_config_set_fifo_join   (&c, PIO_FIFO_JOIN_TX);
            sm_config_set_clkdiv      (&c, (float)clock_get_hz(clk_sys) / 8000000.f);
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
        for (int k = 0; k < S; k++) if (dma_channel_is_busy(dma_[k])) return true;
        return false;
    }

    // master 0..255, applied BEFORE gamma ≈ 2.2 (x²/255) — ELEMENTS' order (_ws2812_grb), which
    // its lightshow's master pulse and white layer are tuned against. Then each column is scaled
    // down if its estimate passes STRING_BUDGET_MA (≈20 mA per colour at full, ≈1 mA idle per LED).
    void flush(uint8_t master) {
        // DMA done is not the wire done: the PIO FIFO still shifts out, then the LEDs need a
        // ≥280 µs low to latch. So wait a whole frame's wire time + the latch from the last start.
        while (busy() || time_us_32() - lastStartUs_ < kFrameUs) tight_loop_contents();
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
        lastStartUs_ = time_us_32();
        for (int k = 0; k < S; k++) dma_channel_set_read_addr(dma_[k], buf_[k], true);
    }

private:
    // Words on the wire per column: the column + LEAD_PIXELS sacrificial pixels at the box, which
    // regenerate 3.3 V data to full level when there's no 74AHCT125 (WIRING.md). Each shows a copy
    // of its column's first LED.
    static constexpr int      W = N + LEAD_PIXELS;
    static constexpr uint32_t kFrameUs = (uint32_t)W * 30u + 400u;   // 30 µs per LED + latch
    uint32_t lastStartUs_ = 0;
    PIO      pio_ = pio0;
    uint     sm_[S]  = {};
    int      dma_[S] = { -1, -1, -1 };
    uint32_t buf_[S][W] = {};

    static inline uint32_t gam(uint8_t x) { return (uint32_t)x * x / 255u; }
    static inline uint32_t scale(uint32_t w, uint32_t f) {
        return (((w >> 24) * f / 255u) << 24) | ((((w >> 16) & 255u) * f / 255u) << 16)
             | ((((w >> 8) & 255u) * f / 255u) << 8);
    }
};
