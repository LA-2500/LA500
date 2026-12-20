// VINYL SIM, live on FX1 / FX2 (vinyl.c). No OS headers.
#pragma once
#include <stdint.h>
struct vsim {
    int32_t thr, makeup, dep, hiss, crackle, click_max;   // from the controls (vs_set)
    int32_t fast, slow, g;                       // the compressor: its gain reductions (dB as log2, Q16), the last gain
    int32_t depn, d;                             // the depth now (it glides to dep), the last delay (Q16 samples)
    uint32_t wow, f1, f2, seed, at;
    int32_t dr0, dr1, jit0, jit1, jit;           // the drift's and the jitter's random targets
    int drn, jn;
    int32_t lp[2], click, hlp;
};
void vs_reset(struct vsim *v);
void vs_set(struct vsim *v, int comp, int noise, int wf);   // each 0..127
void vs_block(struct vsim *v, int16_t *mem, int32_t *l, int32_t *r);   // 32 samples in place, the 16-bit scale
#define VS_MEM (2 * (2048 + 4))                  // words of mem
