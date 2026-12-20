// ASR HALL, live: see asrhall.h. The tank is the figure-eight plate/hall the ASR-10's HALL is built as (the
// ES5510 program's lines and taps, tools/asrfx), at 22.05 kHz: block pairs in, one step per pair, the wet
// back by linear interpolation. Integers only: samples in the 16-bit scale, coefficients Q15.
// ASR HALL itself (2026-12-12) has the exact one's input section: stereo, each side its own pre-delay, bandwidth
// and two diffusers, heard directly as the early echoes (the left in on the right, the right in on the left
// 10.5 ms later) and feeding a half of the tank each. The others (ah_size's g) keep one mono chain of four, no early echoes.
//
// The cost (the audio interrupt's): every line is longer than a block's 16 steps, so nothing a block writes is
// read in the same block. So each stage runs over the whole block before the next (16 values in a stack array),
// and each line is read and written as 16 neighbouring words: a pointer stepping, no masking per access.
// Memory: one int16 ring (32K words, 1.49 s), pos counting up a step; line i written at pos + base, read l steps
// later at pos + base - l. The 16 words past the ring's end repeat its first 16 (a block read never wraps;
// a block write that reaches past the end or into the start puts them right: put()).
#include "asrhall.h"
#include "asrhall_tab.h"

const short AH_LO[AH_N] = {0, 0, -99, 0, 0, 0, 0, 0, 0}, AH_HI[AH_N] = {99, 99, 99, 99, 99, 99, 99, 99, 320},
            AH_DEF[AH_N] = {99, 40, 6, 78, 31, 86, 26, 9, 30};   // ROM-01 variation 1 FAVORITE REVERB (MIX: all wet)
const char *const AH_NAME[AH_N] = {"Level", "Decay Time", "Low Freq Decay", "Diffusion", "Hi Freq Damping",
                                   "Hi Freq Bandwidth", "Detune Rate", "Detune Amt", "Pre-Delay"};

#define N 32768
#define NB (AH_BLK / 2)                                  // steps a block
// The lines, in 22.05 kHz steps (Dattorro's figure at 29761 Hz, the ASR-10's rate, x 0.741)
enum {
    PRE_N = 7060,                                    // pre-delay, up to 320 ms
    I1 = 105, I2 = 79, I3 = 281, I4 = 205,           // input diffusers (the mono chain)
    E_L1 = 152, E_L2 = 244, E_R1 = 177, E_R2 = 290,  // ASR HALL's: the right in's two (205, 329 at 29761 Hz), the left in's (239, 392)
    E_LATE = 231,                                    // the right in's start later (312)
    LA = 498, LD1 = 3300, LB = 1334, LD2 = 2757,     // left half: modulated allpass, delay, allpass, delay
    RA = 673, RD1 = 3125, RB = 1968, RD2 = 2344,     // right half
    EXC = 200,                                       // room for the modulation (DETUNE AMT 99: 188 steps)
};
// each line's base: after the one before, its length and a block on
#define NEXT(b, n) ((b) + (n) + NB + 2)
enum {
    B_PRE = PRE_N + NB + 2, B_I1 = NEXT(B_PRE, E_L1), B_I2 = NEXT(B_I1, E_L2), B_I3 = NEXT(B_I2, E_R2), B_I4 = NEXT(B_I3, I4),
    B_LA = NEXT(B_I4, LA + EXC + 1), B_LD1 = NEXT(B_LA, LD1), B_LB = NEXT(B_LD1, LB), B_LD2 = NEXT(B_LB, LD2),
    B_RA = NEXT(B_LD2, RA + EXC + 1), B_RD1 = NEXT(B_RA, RD1), B_RB = NEXT(B_RD1, RB), B_RD2 = NEXT(B_RB, RD2),
    B_PRE2 = NEXT(B_RD2, PRE_N + E_LATE),            // (ASR HALL: the right in's pre-delay)
};
typedef char ah_fits[B_PRE2 < N ? 1 : -1];

enum { L_I1, L_I2, L_I3, L_I4, L_LA, L_LD1, L_LB, L_LD2, L_RA, L_RD1, L_RB, L_RD2,
       T_A0, T_A1, T_A2, T_A3, T_B0, T_B1, T_B2, T_B3, L_N };             // ln[]
static const int16_t LEN[L_N] = {I1, I2, I3, I4, LA, LD1, LB, LD2, RA, RD1, RB, RD2, 2204, 1418, 1479, 1475, 2688, 910, 1981, 1564};
void ah_size(struct ahall *h, int s, const int16_t *g, int gtrim) {
    s = s < 64 ? 64 : s > 256 ? 256 : s;
    for (int i = 0; i < L_N; i++) { int l = (LEN[i] * s + 128) >> 8; h->ln[i] = (int16_t)(l < NB + 1 ? NB + 1 : l); }
    if (!g) {                                                // ASR HALL's first taps where the exact one's are: its tail starts
        static const int16_t LATE[4] = {3102, 3021, 2820, 2897};   // 128-141 ms after the early echoes (T_A0, A3, B0, B3)
        h->ln[T_A0] = LATE[0], h->ln[T_A3] = LATE[1], h->ln[T_B0] = LATE[2], h->ln[T_B3] = LATE[3];
    }
    h->g = g, h->gtrim = gtrim;
}
enum { C_PRE, C_BW, C_G1, C_G2, C_DAMP, C_GH, C_GL, C_DD2, C_EXC, C_INC, C_OUT, C_EARLY };   // c[]
enum { S_BW, S_DL, S_LL, S_DR, S_LR, S_PH, S_BW2 };                                     // s[]
#define CLIP(v) ((v) < -32768 ? -32768 : (v) > 32767 ? 32767 : (v))
#define M15(a, b) (((a) * (b)) >> 15)

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int k127(int v) { return (clampi(v, 0, 99) * 127 + 49) / 99; }   // 0-99 -> the ASR-10's 0-127
void ah_set(struct ahall *h, const int p[AH_N]) {
    int32_t *c = h->c;
    if (!h->ln[0]) ah_size(h, 256, 0, 4096);
    int x = AH_X[clampi(p[AH_DECAY], 0, 99)];                // DECAY TIME, LOW FREQ DECAY: as the ASR-10's OS
    int lf = clampi(p[AH_LF], -99, 99), t = (lf < 0 ? -lf : lf) * 254 / 99;
    t = (t + 1) / 2, t = clampi(x + (lf < 0 ? -t : t), 0, 127);
    if (h->g) {                                              // (another's decay: its 0-99 steps)
        int d = clampi(p[AH_DECAY], 0, 99), e = clampi(d + lf / 2, 0, 99);
        c[C_GH] = h->g[d], c[C_GL] = h->g[e] - h->g[d];
    } else c[C_GH] = AH_G[x], c[C_GL] = AH_G[t] - AH_G[x];  // (GL: the low's extra)
    int dd2 = c[C_GH] + 4915;                                // decay diffusion 2: decay + 0.15, 0.25..0.5 (Dattorro)
    c[C_DD2] = clampi(dd2, 8192, 16384);
    int d = k127(p[AH_DIFF]);                                // DIFFUSION: input diffusion 1, 2 (0.8 of it)
    c[C_G1] = d << 8, c[C_G2] = d * 205;
    c[C_DAMP] = 32768 - AH_POLE[k127(p[AH_HFD])];            // HI FREQ DAMPING, BANDWIDTH: one-pole, 22.05 kHz
    c[C_BW] = 32768 - AH_POLE[clampi(128 - k127(p[AH_HFBW]), 0, 127)];   // (its pole: 1 - the value)
    c[C_EXC] = AH_EXC[clampi(p[AH_DAMT], 0, 99)];
    c[C_INC] = AH_INC[clampi(p[AH_DRATE], 0, 99)];
    c[C_PRE] = clampi(p[AH_PRE], 0, 320) * 2205 / 100;       // ms -> steps
    if (c[C_PRE] < NB) c[C_PRE] = NB;                       // (at least a block: see ah_block)
    c[C_OUT] = (AH_OUTG * (h->g ? h->gtrim : AH_TRIM[x]) >> 12) * k127(p[AH_MIX]) >> 7;   // REVERB MIX: the wet level (x 2^9: Akai's scale),
                                                             // the level the exact one has at this decay
    c[C_EARLY] = h->g ? 0 : AH_EARLY * k127(p[AH_MIX]) >> 7;  // ASR HALL's early echoes (the exact one's level)
}
void ah_reset(struct ahall *h) {                         // (now, in the caller: 32K words, too long for an audio block)
    for (int i = 0; i < 12; i++) h->s[i] = 0;
    h->pl = h->pr = 0;
}

// The triangle LFO, -32768..32767 at phase ph
static int32_t tri(uint32_t ph) { int32_t v = (int32_t)(ph >> 15) - 65536; return (v < 0 ? -v : v) - 32768; }

// A block's 16 words of a line: read from (r), written to (w, then put)
static inline const int16_t *r(int16_t *mem, uint32_t pos, int b, int l) { return mem + ((pos + b - l) & (N - 1)); }
static inline int16_t *w(int16_t *mem, uint32_t pos, int b) { return mem + ((pos + b) & (N - 1)); }
static void put(int16_t *mem, int16_t *p) {                            // after a block written at p: the ring's repeat kept
    int i = (int)(p - mem);
    if (i > N - NB) for (int j = N; j < i + NB; j++) mem[j - N] = mem[j];
    if (i < NB || i > N - NB) for (int j = 0; j < NB; j++) mem[N + j] = mem[j];
}
// an allpass on x[] in place: line at b, n long, coefficient g
static void ap(int16_t *mem, uint32_t pos, int b, int n, int32_t g, int32_t *x) {
    const int16_t *z = r(mem, pos, b, n);
    int16_t *o = w(mem, pos, b);
    for (int k = 0; k < NB; k++) {
        int32_t zz = z[k], v = x[k] - M15(g, zz);
        v = CLIP(v), o[k] = (int16_t)v, x[k] = zz + M15(g, v);
    }
    put(mem, o);
}
// one half of the tank: x[] in (the diffused input), e the other half's end (read before either half ran);
// a, d1, bb, d2: its lines' bases; m: the modulated allpass's length in 1/256 steps; st: damping, low states
static void half(int16_t *mem, const int32_t *c, uint32_t pos, const int32_t *x, const int16_t *e, int a, int d1, int nd1,
                 int bb, int nbb, int d2, int m, int32_t *st) {
    const int32_t gh = c[C_GH];
    {   // the modulated allpass (decay diffusion 1: 0.7) -> the first delay
        const int16_t *z = r(mem, pos, a, (m >> 8) + 1);
        int16_t *o = w(mem, pos, a), *o1 = w(mem, pos, d1);
        const int f = m & 255;
        for (int k = 0; k < NB; k++) {
            int32_t z1 = z[k + 1], zz = z1 + (((z[k] - z1) * f) >> 8);   // (z[k]: one step longer)
            int32_t v = x[k] + M15(gh, e[k]) + M15(22938, zz);
            v = CLIP(v), o[k] = (int16_t)v, o1[k] = (int16_t)(zz - M15(22938, v));
        }
        put(mem, o), put(mem, o1);
    }
    {   // the first delay -> damping, the decay (low and high) -> the allpass (decay diffusion 2) -> the second delay
        const int16_t *y = r(mem, pos, d1, nd1), *z = r(mem, pos, bb, nbb);
        int16_t *o = w(mem, pos, bb), *o2 = w(mem, pos, d2);
        const int32_t damp = c[C_DAMP], gl = c[C_GL], dd2 = c[C_DD2];
        int32_t dm = st[0], lo = st[1];                  // (st: S_DL, S_LL or S_DR, S_LR)
        for (int k = 0; k < NB; k++) {
            dm += M15(y[k] - dm, damp), lo += M15(dm - lo, AH_LOWC);
            int32_t v = M15(dm, gh) + M15(lo, gl), zz = z[k];
            v -= M15(dd2, zz), o[k] = (int16_t)v;
            v = zz + M15(dd2, v), o2[k] = (int16_t)CLIP(v);
        }
        st[0] = dm, st[1] = lo;
        put(mem, o), put(mem, o2);
    }
}

// the pre-delay (d steps: at least a block) on the line at b, and the bandwidth's one-pole: in -> x; lift: the highs
// the half rate loses (the pairs averaged, the linear interpolation back: -3 dB at 8 kHz) put back (ASR HALL)
static void pre(int16_t *mem, uint32_t pos, int b, int d, int32_t bwc, int32_t *st, const int32_t *in, int32_t *x, int lift) {
    int16_t *o = w(mem, pos, b);
    for (int k = 0; k < NB; k++) o[k] = (int16_t)CLIP(in[k]);
    put(mem, o);
    const int16_t *y = r(mem, pos, b, d);
    int32_t bw = *st;
    if (lift) for (int k = 0; k < NB; k++) { int32_t e = M15(y[k] - bw, bwc); bw += e, x[k] = bw + (e >> 2); }
    else for (int k = 0; k < NB; k++) bw += M15(y[k] - bw, bwc), x[k] = bw;
    *st = bw;
}
// the tank at half rate: in[] 16 samples (6 dB under 16 bits), out yl, yr (Akai's scale); nap input diffusers (4, 2).
// in2: 0 (mono in), or ASR HALL's right in (in: the left): its own input section, the early echoes
void ah_core(struct ahall *h, const int32_t *in, const int32_t *in2, int32_t *yl, int32_t *yr, int nap) {
    int16_t *mem = h->mem;
    const int32_t *c = h->c;
    int32_t *s = h->s;
    uint32_t pos = h->pos;
    int32_t x[NB], x2[NB];
    pre(mem, pos, B_PRE, c[C_PRE], c[C_BW], &s[S_BW], in, x, in2 != 0);
    const int16_t *ln = h->ln;
    const int32_t *xb = x;                       // the right half's input
    if (in2) {
        pre(mem, pos, B_PRE2, c[C_PRE] + E_LATE, c[C_BW], &s[S_BW2], in2, x2, 1);
        // (the exact one's polarity: -g straight through)
        ap(mem, pos, B_I4, E_R1, -c[C_G1], x), ap(mem, pos, B_I3, E_R2, -c[C_G2], x);
        ap(mem, pos, B_I1, E_L1, -c[C_G1], x2), ap(mem, pos, B_I2, E_L2, -c[C_G2], x2);
        xb = x2;
    } else {
        if (nap > 0) ap(mem, pos, B_I1, ln[L_I1], c[C_G1], x), ap(mem, pos, B_I2, ln[L_I2], c[C_G1], x);   // the input diffusers
        if (nap > 2) ap(mem, pos, B_I3, ln[L_I3], c[C_G2], x), ap(mem, pos, B_I4, ln[L_I4], c[C_G2], x);
    }
    // the modulation, once a block: each half's allpass length in 1/256 steps
    uint32_t ph = (uint32_t)s[S_PH] + (uint32_t)c[C_INC] * NB;
    s[S_PH] = (int32_t)ph;
    int32_t ml = (ln[L_LA] << 8) + ((c[C_EXC] * (tri(ph) + 32768)) >> 16), mr = (ln[L_RA] << 8) + ((c[C_EXC] * (tri(ph + 0x40000000) + 32768)) >> 16);
    // each half's input from the other's end (older than a block: what either half writes now is not in it)
    half(mem, c, pos, x, r(mem, pos, B_RD2, ln[L_RD2]), B_LA, B_LD1, ln[L_LD1], B_LB, ln[L_LB], B_LD2, ml, &s[S_DL]);
    half(mem, c, pos, xb, r(mem, pos, B_LD2, ln[L_LD2]), B_RA, B_RD1, ln[L_RD1], B_RB, ln[L_RB], B_RD2, mr, &s[S_DR]);
    {   // the taps: 4 a side, as the ASR-10's (Dattorro's longest)
        const int16_t *a0 = r(mem, pos, B_RD1, ln[T_A0]), *a1 = r(mem, pos, B_RB, ln[T_A1]), *a2 = r(mem, pos, B_RD2, ln[T_A2]), *a3 = r(mem, pos, B_LD1, ln[T_A3]);
        const int16_t *b0 = r(mem, pos, B_LD1, ln[T_B0]), *b1 = r(mem, pos, B_LB, ln[T_B1]), *b2 = r(mem, pos, B_LD2, ln[T_B2]), *b3 = r(mem, pos, B_RD1, ln[T_B3]);
        const int32_t og = c[C_OUT];
        for (int k = 0; k < NB; k++)
            yl[k] = (a0[k] - a1[k] + a2[k] - a3[k]) * og, yr[k] = (b0[k] - b1[k] + b2[k] - b3[k]) * og;
    }
    if (in2) {                                   // the early echoes: the left in's on the right, the right in's on the left
        const int32_t eg = c[C_EARLY];
        for (int k = 0; k < NB; k++) yl[k] += x2[k] * eg, yr[k] += x[k] * eg;
    }
    h->pos = pos + NB;
}
void ah_block(struct ahall *h, int32_t *L, int32_t *R) {
    int32_t x[NB], x2[NB], yl[NB], yr[NB];
    if (!h->g) {                                 // ASR HALL: stereo in
        for (int k = 0; k < NB; k++) x[k] = (L[2 * k] + L[2 * k + 1]) >> 11, x2[k] = (R[2 * k] + R[2 * k + 1]) >> 11;
        ah_core(h, x, x2, yl, yr, 4);
    } else {
        for (int k = 0; k < NB; k++) x[k] = (L[2 * k] + R[2 * k] + L[2 * k + 1] + R[2 * k + 1]) >> 12;   // each pair
        ah_core(h, x, 0, yl, yr, 4);
    }
    int32_t pl = h->pl, pr = h->pr;              // back to 44.1 kHz by linear interpolation
    for (int k = 0; k < NB; k++) {
        L[2 * k] = (pl + yl[k]) >> 1, R[2 * k] = (pr + yr[k]) >> 1, L[2 * k + 1] = yl[k], R[2 * k + 1] = yr[k];
        pl = yl[k], pr = yr[k];
    }
    h->pl = pl, h->pr = pr;
}
