// ASR HALL, live (asrhall.c): a budget rewrite of the ASR-10's ROM-01 HALL REVERB for Akai 1.24's FX sends.
// Not the ES5510 program: the same kind of tank (input diffusers -> two cross-fed halves, each a modulated
// allpass, a delay, high damping, low/high decay, an allpass, a delay; taps from both for L and R) run at half
// rate (22.05 kHz), int16 delay memory, its controls named and ranged as the ASR-10's and tuned to its decay
// times (tools/asrfx: ref.c measures the exact one, bud.c ours). No OS headers.
#pragma once
#include <stdint.h>
#define AH_BLK 32                                // samples a block (Akai 1.24's)
enum { AH_MIX, AH_DECAY, AH_LF, AH_DIFF, AH_HFD, AH_HFBW, AH_DRATE, AH_DAMT, AH_PRE, AH_N };
// The ASR-10's controls: REVERB MIX (here the wet level) 0-99, DECAY TIME 0-99, LOW FREQ DECAY -99..99,
// DIFFUSION 0-99, HI FREQ DAMPING 0-99, HI FREQ BANDWIDTH 0-99, DETUNE RATE 0-99, DETUNE AMT 0-99, PRE-DELAY 0-320 ms
extern const short AH_LO[AH_N], AH_HI[AH_N], AH_DEF[AH_N];
extern const char *const AH_NAME[AH_N];
struct ahall {
    int32_t c[16];                               // coefficients (ah_set)
    int16_t ln[22];                              // the lines' lengths and the taps, at the tank's size (ah_size)
    const int16_t *g;                            // 0: ASR HALL's decay; or the decay gain for DECAY 0-99 (ah_size)
    int32_t gtrim;                               // (with g) the wet level, x 4096
    int32_t s[12];                               // filter states, the LFO
    int32_t pl, pr;                              // the previous half-rate output (interpolation)
    uint32_t pos;                                // the delay memory's write position (counts down)
    int16_t *mem;                                // its memory, AH_MEM words (0: the live tank's own)
};
#define AH_MEM (32768 + AH_BLK / 2)
// The tank's size (256: ASR HALL's; down to 64) and its decay gains (0: ASR HALL's), before ah_set. Others
// (ASR ROOM, 44K REVERB, the combinations' reverb) use the same tank smaller, their decay fitted (tools/asrfx).
void ah_size(struct ahall *h, int s256, const int16_t *g, int gtrim);
void ah_set(struct ahall *h, const int p[AH_N]);
void ah_reset(struct ahall *h);                  // silence: the memory cleared (not from the audio interrupt: slow)
// One block in place on a send: L, R in Akai 1.24's scale (+-2^24) in, the wet out (the dry is not kept:
// Akai's return adds the send to the main mix).
void ah_block(struct ahall *h, int32_t *L, int32_t *R);
void ah_core(struct ahall *h, const int32_t *in, const int32_t *in2, int32_t *yl, int32_t *yr, int nap);   // (half rate: 16 in, 16 out)
