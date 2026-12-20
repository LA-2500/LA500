// VINYL SIM: the Boss SP-303's effect, with its three controls (COMP, NOISE, WOW FLUT), for FX1 / FX2.
// Nobody has published the SP-303's own numbers (looked 2026-12-15: Boss's manuals, Goodhertz, the forums), so
// this follows what is known of it, not its code: one compressor for both sides, high ratio, loud makeup, slow to let go, so
// it pumps; the surface noise after it; then the turntable: 33 1/3 rpm = a 0.556 Hz wow.
// The wow and flutter are made as tape does it: all of the sound is read back from a moving place (no dry beside
// it, or it would be a chorus), and the movement never repeats: the wow, a random drift, two flutters (6.3 and
// 10.4 Hz) and a random jitter. The highs are rounded a little and peaks bend (as tape does). Both sides move
// together: one tape.
#include "vinyl.h"
#include "vinyl_tab.h"                           // VS_LOG2, VS_EXP2, VS_IP (tools/gen_vinyl.py)
#define N 32
int32_t al_sinq(uint32_t ph);                    // (asrlive.c) Q15 sine, a turn = 2^32
#define HZ(f) (uint32_t)((f) * 4294967296.0 * N / 44100)   // a phase's step a block
static int32_t rnd(struct vsim *v) { v->seed = v->seed * 1664525u + 1013904223u; return (int32_t)(v->seed >> 16) - 32768; }   // Q15
static int32_t log2_16(uint32_t x) {             // log2 Q16 (x 0: 0)
    if (!x) return 0;
    int n = 31 - __builtin_clz(x);
    return n * 65536 + VS_LOG2[((x << (31 - n)) << 1) >> 26];
}
void vs_reset(struct vsim *v) {
    uint8_t *b = (uint8_t *)v;
    for (unsigned i = 0; i < sizeof *v; i++) b[i] = 0;
    v->seed = 22222, v->depn = -1;
}
#define DB 10885                                 // a dB in log2 Q16
void vs_set(struct vsim *v, int comp, int noise, int wf) {
    v->thr = 15 * 65536 - comp * 34 * DB / 127;  // Comp: threshold 0 to -34 dB
    v->makeup = comp * 24 * DB / 127;            // and its makeup, 0 to +24 dB
    v->dep = (wf * wf + wf * 127) * 32767 / (2 * 127 * 127);
    v->hiss = noise * 5, v->crackle = noise ? 1 + noise / 24 : 0, v->click_max = noise * 40;
}
void vs_block(struct vsim *v, int16_t *mem, int32_t *l, int32_t *r) {
    // The compressor: the louder side's peak; 8:1 over the threshold. A fast part (in over ~2 ms, so a hit's
    // edge gets by; out ~150 ms) and a slow one (in ~60 ms, out ~0.7 s) at 3/4: the deeper of the two
    int32_t pk = 0;
    for (int k = 0; k < N; k++) {
        int32_t a = l[k] < 0 ? -l[k] : l[k], b = r[k] < 0 ? -r[k] : r[k];
        if (a > pk) pk = a;
        if (b > pk) pk = b;
    }
    int32_t over = log2_16((uint32_t)pk) - v->thr, gr = over > 0 && v->makeup ? over - (over >> 3) : 0, e;
    e = gr - v->fast, v->fast += e > 0 ? e / 3 : e / 205;
    e = gr - v->slow, v->slow += e > 0 ? e / 82 : e / 964;
    e = v->slow - (v->slow >> 2);
    if (v->fast > e) e = v->fast;
    e = v->makeup - e + 12 * 65536;              // the gain, Q12
    int32_t g = e < 0 ? 0 : (int32_t)((uint32_t)VS_EXP2[(e >> 10) & 63] << 1 >> (16 - (e >> 16)));
    int32_t gq = v->g ? v->g : g, gs = (g - gq) / N;
    v->g = g;

    int16_t *w = mem + 2 * (v->at & 2047);
    for (int c = 0; c < 2; c++) {                // gain, the bend (x - x^3 / 3, its top at 2/3), the highs (~11 kHz)
        int32_t *x = c ? r : l, q = gq, y = v->lp[c];
        int16_t *o = w + c;
        for (int k = 0; k < N; k++, q += gs, o += 2) {
            int32_t s = (x[k] * q) >> 12;
            s = s > 32767 ? 32767 : s < -32767 ? -32767 : s;
            int32_t s2 = (s * s) >> 15;
            s = (s * (32767 - ((s2 * 10923) >> 15))) >> 15;
            y += ((s - y) * 25900) >> 15;
            *o = (int16_t)y;
        }
        v->lp[c] = y;
    }
    if (v->hiss) {                               // the surface: hiss and clicks, both sides the same
        int32_t h = v->hlp, cl = v->click;
        for (int k = 0; k < N; k++) {
            int32_t n = rnd(v);
            h += ((n * v->hiss >> 15) - h) >> 1;
            if ((int32_t)((v->seed >> 3) & 0xffff) < v->crackle) cl = (rnd(v) * v->click_max) >> 15;
            int32_t a = w[2 * k] + h + cl, b = w[2 * k + 1] + h + cl;
            w[2 * k] = (int16_t)(a > 32767 ? 32767 : a < -32767 ? -32767 : a);
            w[2 * k + 1] = (int16_t)(b > 32767 ? 32767 : b < -32767 ? -32767 : b);
            cl = cl * 5 / 8;
        }
        v->hlp = h, v->click = cl;
    }
    if (!(v->at & 2047)) for (int i = 0; i < 8; i++) mem[4096 + i] = mem[i];   // (the ring's start again past its end)

    // The transport: where it reads (samples behind, Q16)
    v->wow += HZ(0.5556), v->f1 += HZ(6.3), v->f2 += HZ(10.4);
    if (--v->drn < 0) v->drn = 2047, v->dr0 = v->dr1, v->dr1 = rnd(v);          // the drift: a new place every 1.5 s
    if (--v->jn < 0) v->jn = 31, v->jit0 = v->jit1, v->jit1 = rnd(v);           // the jitter: every 23 ms
    int32_t s = 16384 - (al_sinq((uint32_t)(v->drn + 1) * (1u << 20) + 0x40000000u) >> 1);   // (0 to 1, eased: half a cosine)
    s = s < 0 ? 0 : s;
    int32_t drift = v->dr0 + (int32_t)(((int64_t)(v->dr1 - v->dr0) * (32768 - s)) >> 15);
    int32_t jt = v->jit1 + (v->jit0 - v->jit1) * (v->jn + 1) / 32;
    v->jit += (jt - v->jit) / 8;
    int32_t m = 2 * (290 * al_sinq(v->wow) + 24 * al_sinq(2 * v->wow + 0x30000000u) + 190 * drift
                   + 6 * al_sinq(v->f1) + 2 * al_sinq(v->f2) + 4 * v->jit);
    if (v->depn < 0) v->depn = v->dep << 8;      // (the depth glides: no jump as the knob turns)
    v->depn += ((v->dep << 8) - v->depn) / 512;
    int32_t d1 = (int32_t)(((int64_t)(m + (520 << 16)) * v->depn) >> 23) + (4 << 16);
    int32_t d = v->d ? v->d : d1, st = (d1 - d) / N;
    v->d = d1;
    // (the whole block is written already, and d is 4 at the least: the four samples around it are always there)
    uint32_t at = v->at;
    for (int k = 0; k < N; k++, at++) {
        d += st;
        uint32_t p = (at << 16) - (uint32_t)d;   // (its fraction up from the sample before it)
        const int16_t *q = VS_IP[(p >> 8) & 255], *a = mem + 2 * (((p >> 16) - 1) & 2047);
        l[k] = (a[0] * q[0] + a[2] * q[1] + a[4] * q[2] + a[6] * q[3]) >> 14;
        r[k] = (a[1] * q[0] + a[3] * q[1] + a[5] * q[2] + a[7] * q[3]) >> 14;
    }
    v->at = (v->at + N) & 2047;
}
