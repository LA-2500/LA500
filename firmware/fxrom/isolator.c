// ISOLATOR: the SP-303's effect with its three controls, LOW, MID, HIGH ("extracts / deletes" a band), for FX1 / FX2
// (the user, 2026-12-15). Its manual gives no figures: the range here is the one Roland prints for its later Isolator
// (-60 .. +4 dB, -60 the band gone, 0 as it came), the crossovers (300 Hz, 3 kHz) ours. 24 dB/octave splits whose
// bands add up flat within 0.1 dB (Linkwitz-Riley).
#include "isolator.h"
#include "isolator_tab.h"
#define B 32
#define MULH(a, b) ((int32_t)(((int64_t)(a) * (b)) >> 32))
void is_reset(struct isol *v) {
    for (int c = 0; c < 2; c++) for (int i = 0; i < 8; i++) v->st[c][i] = 0;
    for (int i = 0; i < 3; i++) v->g[i] = -1;    // (the first block starts at the gains set)
}
void is_set(struct isol *v, int low, int mid, int high) {
    int d[3] = {low, mid, high};
    for (int i = 0; i < 3; i++) v->to[i] = d[i] <= -60 ? 0 : IS_DB[(d[i] > 4 ? 4 : d[i]) + 59];
}
// One 2-pole over the block: lp its low-pass, ap its allpass (the low + high of the 4-pole split it makes).
// In SH-4 assembly (17 and 25 instructions a sample; the compiler's took 31 and 45); the C is the same, for the bench.
#define K8 1518500250                            // 2 sqrt(2) / 8, Q32
static void svf_ap(const int32_t *c, int32_t *s, const int32_t *x, int32_t *lp, int32_t *ap) {
    int32_t s0 = s[0], s1 = s[1];
#ifdef __sh__
    int32_t n = B, t, u, q;
    __asm__ volatile(
        "1:\tmov.l @%[x]+,%[q]\n\tdmuls.l %[c],%[s0]\n\tmov %[q],%[t]\n\tsub %[s1],%[t]\n\tsts mach,%[u]\n\t"
        "dmuls.l %[a],%[t]\n\tsts mach,%[t]\n\tsub %[u],%[t]\n\tadd %[t],%[s0]\n\t"
        "dmuls.l %[g],%[s0]\n\tsts mach,%[u]\n\tdmuls.l %[k],%[s0]\n\tadd %[t],%[s0]\n\tadd %[u],%[s1]\n\t"
        "mov.l %[s1],@%[lp]\n\tadd #4,%[lp]\n\tsts mach,%[t]\n\tshll2 %[t]\n\tshll %[t]\n\tsub %[t],%[q]\n\t"
        "mov.l %[q],@%[ap]\n\tadd #4,%[ap]\n\tdt %[n]\n\tbf.s 1b\n\tadd %[u],%[s1]"
        : [x] "+r"(x), [lp] "+r"(lp), [ap] "+r"(ap), [s0] "+r"(s0), [s1] "+r"(s1), [n] "+r"(n), [t] "=&r"(t), [u] "=&r"(u), [q] "=&r"(q)
        : [a] "r"(c[0]), [c] "r"(c[1]), [g] "r"(c[2]), [k] "r"(K8) : "mach", "macl", "t", "memory");
#else
    for (int k = 0; k < B; k++) {
        int32_t in = x[k], u = MULH(in - s1, c[0]) - MULH(s0, c[1]), v1 = s0 + u, w = MULH(v1, c[2]);
        s0 = v1 + u, lp[k] = s1 + w, s1 += 2 * w, ap[k] = in - MULH(v1, K8) * 8;
    }
#endif
    s[0] = s0, s[1] = s1;
}
static void svf_lp(const int32_t *c, int32_t *s, const int32_t *x, int32_t *lp) {
    int32_t s0 = s[0], s1 = s[1];
#ifdef __sh__
    int32_t n = B, t, u;
    __asm__ volatile(
        "1:\tmov.l @%[x]+,%[t]\n\tdmuls.l %[c],%[s0]\n\tsub %[s1],%[t]\n\tsts mach,%[u]\n\t"
        "dmuls.l %[a],%[t]\n\tsts mach,%[t]\n\tsub %[u],%[t]\n\tadd %[t],%[s0]\n\t"
        "dmuls.l %[g],%[s0]\n\tadd %[t],%[s0]\n\tsts mach,%[u]\n\tadd %[u],%[s1]\n\t"
        "mov.l %[s1],@%[lp]\n\tadd #4,%[lp]\n\tdt %[n]\n\tbf.s 1b\n\tadd %[u],%[s1]"
        : [x] "+r"(x), [lp] "+r"(lp), [s0] "+r"(s0), [s1] "+r"(s1), [n] "+r"(n), [t] "=&r"(t), [u] "=&r"(u)
        : [a] "r"(c[0]), [c] "r"(c[1]), [g] "r"(c[2]) : "mach", "macl", "t", "memory");
#else
    for (int k = 0; k < B; k++) {
        int32_t u = MULH(x[k] - s1, c[0]) - MULH(s0, c[1]), v1 = s0 + u, w = MULH(v1, c[2]);
        s0 = v1 + u, lp[k] = s1 + w, s1 += 2 * w;
    }
#endif
    s[0] = s0, s[1] = s1;
}
void is_block(struct isol *v, int32_t *l, int32_t *r) {
    int32_t g0[3], dg[3], low[B], mid[B], t[B], ap[B];
    for (int i = 0; i < 3; i++) {
        if (v->g[i] < 0) v->g[i] = v->to[i];
        int32_t d = (v->to[i] - v->g[i]) / 8;    // (about 6 ms to a new value: no clicks)
        if (!d) d = v->to[i] - v->g[i];
        g0[i] = v->g[i] << 14, dg[i] = d * (16384 / B), v->g[i] += d;   // Q30
    }
    for (int c = 0; c < 2; c++) {
        int32_t *x = c ? r : l, *s = v->st[c], a = g0[0], b = g0[1], e = g0[2];
        for (int k = 0; k < B; k++) x[k] *= 256;
        svf_ap(IS_F1, s, x, t, ap), svf_lp(IS_F1, s + 2, t, low);
        for (int k = 0; k < B; k++) t[k] = ap[k] - low[k];      // (over 300 Hz)
        svf_ap(IS_F2, s + 4, t, mid, ap), svf_lp(IS_F2, s + 6, mid, mid);
        for (int k = 0; k < B; k++) {
            a += dg[0], b += dg[1], e += dg[2];
            x[k] = (MULH(low[k], a) + MULH(mid[k], b) + MULH(ap[k] - mid[k], e) + 32) >> 6;
        }
    }
}
