// ISOLATOR, live on FX1 / FX2 (isolator.c). No OS headers.
#pragma once
#include <stdint.h>
struct isol {
    int32_t to[3], g[3];                         // the bands' gains (Q16): set, now (gliding)
    int32_t st[2][8];                            // the filters, a side each
};
void is_reset(struct isol *v);
void is_set(struct isol *v, int low, int mid, int high);   // dB, -60 (the band gone) .. +4
void is_block(struct isol *v, int32_t *l, int32_t *r);     // 32 samples in place, the 16-bit scale
