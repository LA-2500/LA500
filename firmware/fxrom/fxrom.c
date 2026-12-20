// Print FX's second part (LA OS v3.4): the MPC 2500 LA OS's effects for the MPC500, rendered offline. Runs in place
// from the flash (cached alias 0x80000000 + file offset), called by sdk/examples/printfx.py through fx_entry:
// r4 = what, r5 = struct fxui (the page), r6 = struct fxjob (printfx.py's LOOPV variables, the same order).
#undef last
#undef is
#undef vs
#define BLK AL_BLK
#define CENTER 4                                 // the page's two lists: 9 texts, the shown one in the middle
#define NT (2 * CENTER + 1)
#define NW 10                                    // widths: the value's name, the value, the title
#define VW 5
#define TW 11
#define NVAL 15

enum { K_NUM, K_DB, K_HZ, K_Q, K_MS, K_OUT, K_SPEED, K_PRESET };
struct par { const char *name; int16_t lo, hi, def; uint8_t kind; };
struct fxui {                                    // in the add-on's scratch; cleared at install
    int32_t sel;                                 // the effect wanted (set before every call)
    char *title; uint8_t *nidx; char *ntab; uint8_t *vidx; char *vtab;   // the page's texts (set before every call)
    int32_t gen, stereo;                         // counts the changes; the Output setting
    int32_t fx, cur;                             // the effect loaded + 1; the value shown
    int16_t val[NVAL + 1];
};
struct fxjob {
    int32_t P; int16_t *ring; const int16_t *dptr; int32_t dcnt; int16_t *outL, *outR;
    int32_t n, pass, pk; uint32_t G; int32_t loud, stereo;
};

// ---- The effects ----
enum { A = 1, EQ = 32, PHS = 64 };               // .alg: A.. = AL[] of asrlive.c; EQ + k; the phaser
struct fx { const char name[TW + 1]; uint8_t alg, np, mono; int32_t tail; const struct par *p; const char (*pre)[TW + 1]; };
static const char
    V1[4][12] = {"FAVORITE   ", "SHORT      ", "MEDIUM     ", "LONG       "},
    V3[4][12] = {"SMALL ROOM ", "BRIGHT ROOM", "DARK CHAMBR", "SHORT AMB. "},
    V4[4][12] = {"BOUNCE     ", "INFINITE   ", "SLAP       ", "TWIN PEAKS "},
    V6[4][12] = {"WARM CHORUS", "ETHEREAL   ", "WIDE POLICE", "WHEEL MIX  "},
    V7[4][12] = {"MEDIUM     ", "BRIGHT     ", "DEEP       ", "FAST       "},
    V9[4][12] = {"OVERDRIVE  ", "CLEAN 122  ", "PRESSURE SW", "PATCH SELCT"},
    V10[4][12] = {"WARM CHORUS", "FAT CHORUS ", "WIDE POLICE", "WHEEL DELAY"},
    V11[4][12] = {"SCREAMING  ", "TUBE ROOM  ", "VARIATION  ", "FEEDBACK   "},
    V12[4][12] = {"SERIAL     ", "PARALLEL   ", "TRACK FILTR", "WAH PEDAL  "},
    V13[4][12] = {"SUMPN      ", "JERRYS     ", "DOWN TIME  ", "MUTRON     "},
    VJU[4][12] = {"CHORUS I   ", "CHORUS II  ", "CHORUS I+II", "SLOW WIDE  "};
static const struct par
    PHA[] = {{"Rate", 0, 127, 20, K_NUM}, {"Depth", 0, 127, 90, K_NUM}, {"Feedback", 0, 127, 50, K_NUM}},
    PEQ[] = {{"Freq", 0, 29, 17, K_HZ}, {"Gain", -12, 12, 0, K_DB}, {"Q", 0, 9, 3, K_Q}},
    KIK[] = {{"Sub", -12, 12, 4, K_DB}, {"Box", -12, 12, -5, K_DB}, {"Click", -12, 12, 3, K_DB}},
    SNR[] = {{"Body", -12, 12, 3, K_DB}, {"Ring", -12, 12, -3, K_DB}, {"Snap", -12, 12, 4, K_DB}},
    HAT[] = {{"Low Cut", 0, 17, 12, K_HZ}, {"Harsh", -12, 12, -2, K_DB}, {"Air", -12, 12, 3, K_DB}},
    CLP[] = {{"Mud", -12, 12, -3, K_DB}, {"Body", -12, 12, 2, K_DB}, {"Crisp", -12, 12, 3, K_DB}},
    TOM[] = {{"Body", -12, 12, 3, K_DB}, {"Box", -12, 12, -4, K_DB}, {"Attack", -12, 12, 3, K_DB}},
    B08[] = {{"Sub", -12, 12, 3, K_DB}, {"Mud", -12, 12, -3, K_DB}, {"Knock", -12, 12, 3, K_DB}};
#define LONG (8 * 44100)
#define SHORT (44100 / 2)
static const struct fx FX[] = {
    {"ASR-10 HALL", A + 0, 0, 0, LONG, 0, V1},    {"44K REVERB ", A + 1, 0, 0, LONG, 0, V1},
    {"ROOM REVERB", A + 2, 0, 0, LONG, 0, V3},    {"DUAL DELAYS", A + 3, 0, 0, LONG, 0, V4},
    {"44K DELAYS ", A + 4, 0, 0, LONG, 0, V4},    {"CHORUS     ", A + 5, 0, 0, SHORT, 0, V6},
    {"ASR PHASER ", A + 6, 0, 0, SHORT, 0, V7},   {"FLANGER    ", A + 7, 0, 0, SHORT, 0, V7},
    {"ROT.SPEAKER", A + 8, 0, 0, SHORT, 0, V9},   {"CHORUS+DDL ", A + 9, 0, 0, LONG, 0, V10},
    {"COMP+DIST  ", A + 10, 0, 0, SHORT, 0, V11}, {"DIST+CHORUS", A + 11, 0, 0, SHORT, 0, V12},
    {"WAH+DIST   ", A + 12, 0, 0, SHORT, 0, V13}, {"JUNO CHORUS", AL_JUNO, 0, 0, SHORT, 0, VJU},
    {"VINYL SIM  ", AL_VINYL, 0, 1, 0, 0, 0},     {"ISOLATOR   ", AL_ISOL, 0, 1, 0, 0, 0},
    {"PHASER     ", PHS, 3, 0, SHORT, PHA, 0},    {"PARAM EQ   ", EQ + 0, 3, 1, 0, PEQ, 0},
    {"KICK EQ    ", EQ + 1, 3, 1, 0, KIK, 0},     {"SNARE EQ   ", EQ + 2, 3, 1, 0, SNR, 0},
    {"HI-HAT EQ  ", EQ + 3, 3, 1, 0, HAT, 0},     {"CLAP EQ    ", EQ + 4, 3, 1, 0, CLP, 0},
    {"TOM EQ     ", EQ + 5, 3, 1, 0, TOM, 0},     {"808 EQ     ", EQ + 6, 3, 1, 0, B08, 0},
};
#define NFX ((int)(sizeof FX / sizeof FX[0]))
static int is_al(const struct fx *f) { return f->alg < EQ; }

// ---- The EQs: biquads at 44.1 kHz (the 2500's BANDS; their coefficients worked out here, whole numbers) ----
static const uint16_t HZ3[30] = {20, 25, 32, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600,
                                 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000};
static const uint16_t Q100[10] = {30, 40, 50, 70, 100, 140, 200, 300, 450, 700};
static const struct { uint8_t kind; uint16_t hz, q100; } BANDS[6][3] = {   // 1 high pass, 3 peak, 4 low shelf, 5 high shelf
    {{4, 60, 70}, {3, 400, 120}, {3, 4000, 100}},     // KICK
    {{3, 200, 100}, {3, 900, 200}, {5, 5000, 70}},    // SNARE
    {{1, 0, 70}, {3, 3500, 150}, {5, 10000, 70}},     // HI-HAT
    {{3, 300, 100}, {3, 1200, 100}, {5, 8000, 70}},   // CLAP
    {{3, 100, 100}, {3, 500, 120}, {3, 5000, 100}},   // TOM
    {{4, 50, 70}, {3, 250, 100}, {3, 1500, 100}},     // 808
};
#define Q30 (1LL << 30)
#define PI_Q30 3373259426LL
static int64_t exp2_q30(int32_t x) {             // 2^(x / 65536)
    int32_t i = x >> 16;
    int64_t f = (int64_t)(x & 0xffff) << 14, r = 1431680;
    r = 10327459 + ((r * f) >> 30), r = 59597060 + ((r * f) >> 30), r = 257941021 + ((r * f) >> 30);
    r = 744261118 + ((r * f) >> 30), r = Q30 + ((r * f) >> 30);
    return i >= 0 ? r << i : r >> -i;
}
static void sincos_q30(int64_t w, int64_t *s, int64_t *c) {   // w 0..pi
    static const uint8_t S[6] = {156, 110, 72, 42, 20, 6}, C[7] = {182, 132, 90, 56, 30, 12, 2};
    int neg = 0;
    if (w > PI_Q30 / 2) w = PI_Q30 - w, neg = 1;
    int64_t x2 = (w * w) >> 30, t = Q30, u = Q30;
    for (int i = 0; i < 6; i++) t = Q30 - ((x2 * t) >> 30) / S[i];
    for (int i = 0; i < 7; i++) u = Q30 - ((x2 * u) >> 30) / C[i];
    *s = (w * t) >> 30, *c = neg ? -u : u;
}
static int64_t isqrt64(uint64_t v) {
    uint64_t r = 0, b = 1ULL << 62;
    while (b > v) b >>= 2;
    while (b) {
        if (v >= r + b) v -= r + b, r = (r >> 1) + b;
        else r >>= 1;
        b >>= 2;
    }
    return (int64_t)r;
}
static void bq_set(struct bq *q, int kind, int32_t hz, int32_t q100, int db) {   // (RBJ's, Q28)
    int64_t A_ = exp2_q30(db * 5443), w = hz * (2 * PI_Q30) / 44100, sw, cw;     // 10^(db/40)
    sincos_q30(w, &sw, &cw);
    int64_t al = sw * 100 / (2 * q100), b0, b1, b2, a0, a1, a2;
    if (kind == 1) b0 = (Q30 + cw) / 2, b1 = -(Q30 + cw), b2 = b0, a0 = Q30 + al, a1 = -2 * cw, a2 = Q30 - al;
    else if (kind == 3) {
        int64_t alA = (al * A_) >> 30, al_A = (al << 30) / A_;
        b0 = Q30 + alA, b1 = -2 * cw, b2 = Q30 - alA, a0 = Q30 + al_A, a1 = -2 * cw, a2 = Q30 - al_A;
    } else {                                     // (the high shelf: the low one with the cosine turned over)
        int hi = kind == 5;
        int64_t k = hi ? -cw : cw, Ap = A_ + Q30, Am = A_ - Q30, sal = 2 * ((isqrt64((uint64_t)A_ << 30) * al) >> 30);
        int64_t Amc = (Am * k) >> 30, Apc = (Ap * k) >> 30;
        b0 = (A_ * (Ap - Amc + sal)) >> 30, b1 = (2 * A_ * (Am - Apc)) >> 30, b2 = (A_ * (Ap - Amc - sal)) >> 30;
        a0 = Ap + Amc + sal, a1 = -2 * (Am + Apc), a2 = Ap + Amc - sal;
        if (hi) b1 = -b1, a1 = -a1;
    }
    q->b0 = (int32_t)((b0 << 28) / a0), q->b1 = (int32_t)((b1 << 28) / a0), q->b2 = (int32_t)((b2 << 28) / a0);
    q->a1 = (int32_t)((a1 << 28) / a0), q->a2 = (int32_t)((a2 << 28) / a0);
}
static void eq_start(int k, const int16_t *v) {
    if (k == 0) {
        bq_set(&cx->q[0], 3, HZ3[v[0]], Q100[v[2]], v[1]);
        cx->nb = 1;
        return;
    }
    for (int b = 0; b < 3; b++) {
        int kind = BANDS[k - 1][b].kind;
        bq_set(&cx->q[b], kind, kind == 1 ? HZ3[v[b]] : BANDS[k - 1][b].hz, BANDS[k - 1][b].q100, kind == 1 ? 0 : v[b]);
    }
    cx->nb = 3;
}
static void eq_block(int32_t *l) {               // (a mono sound: one side; the signal << 8)
    for (int k = 0; k < BLK; k++) l[k] *= 256;
    for (int b = 0; b < cx->nb; b++) {
        struct bq *q = &cx->q[b];
        for (int k = 0; k < BLK; k++) {
            int64_t a = (int64_t)q->b0 * l[k] + (int64_t)q->b1 * q->x1 + (int64_t)q->b2 * q->x2 - (int64_t)q->a1 * q->y1 - (int64_t)q->a2 * q->y2;
            int32_t y = (int32_t)(a >> 28);
            q->x2 = q->x1, q->x1 = l[k], q->y2 = q->y1, q->y1 = y, l[k] = y;
        }
    }
    for (int k = 0; k < BLK; k++) l[k] = (l[k] + 128) >> 8;
}

// PHASER: four first-order allpasses a side, swept by a triangle (Rate 0.05-4 Hz), the right a quarter turn on
static int32_t tri(uint32_t ph) { uint32_t h = ph >> 16; return (int32_t)(h < 32768 ? h * 2 : (65535 - h) * 2); }
static void ph_block(const int16_t *v, int32_t *l, int32_t *r) {
    struct ph *s = &cx->phs;
    uint32_t inc = (uint32_t)(5 + v[0] * 395 / 127) * 974u;
    int32_t span = v[1] * 26000 / 127, fb = v[2] * 19000 / 127;
    for (int k = 0; k < BLK; k++, s->ph += inc)
        for (int c = 0; c < 2; c++) {
            int32_t *d = c ? r : l, a = 31130 - ((span * (tri(s->ph + (c ? 0x40000000u : 0)) >> 1)) >> 15);
            int32_t in = d[k] + ((s->last[c] * fb) >> 15), y = in;
            for (int i = 0; i < 4; i++) {
                y = (int32_t)(((int64_t)a * (in - s->y1[c][i])) >> 15) + s->x1[c][i];
                s->x1[c][i] = in, s->y1[c][i] = y, in = y;
            }
            y = y > 32767 ? 32767 : y < -32767 ? -32767 : y;
            s->last[c] = y, d[k] = (d[k] + y) >> 1;
        }
}

// ---- The page: its values, two lists of texts around the shown one (the wheel moves in them, then they are remade) ----
static int get(const struct fxui *u, int i, struct par *p) {   // the i-th value shown: its index in val[] (-1: none)
    const struct fx *f = &FX[u->sel];
    if (i < 0) return -1;
    if (is_al(f)) {
        const struct al_fx *a = &AL[f->alg];
        for (int k = 0; k < a->np; k++) {
            if (a->hide >> k & 1 || !(a->p[k].lo | a->p[k].hi)) continue;
            if (i--) continue;
            p->name = a->p[k].name, p->lo = a->p[k].lo, p->hi = a->p[k].hi;
            p->kind = !k ? K_PRESET : f->alg == AL_ISOL ? K_DB : p->hi == 1 ? K_SPEED : p->hi >= 150 ? K_MS : K_NUM;
            return k;
        }
    } else {
        if (i < f->np) { *p = f->p[i]; return i; }
        i -= f->np;
    }
    if (i) return -1;
    p->name = "Output", p->lo = 0, p->hi = 1, p->kind = K_OUT;
    return NVAL;
}
static int udiv10(int *v) { int q = *v / 10, d = *v - q * 10; *v = q; return d; }
static void put(char *t, int w, const char *s) { for (int i = 0; i < w; i++) t[i] = *s ? *s++ : ' '; }
static void num(char *t, int e, int v, int digits, int sign) {   // right-aligned, its last digit at t[e]
    int neg = v < 0;
    if (neg) v = -v;
    do t[e--] = (char)('0' + udiv10(&v)), digits--; while (v || digits > 0);
    if (neg) t[e] = '-';
    else if (sign) t[e] = '+';
}
static void val_text(char *t, int kind, int v) {
    put(t, VW, "");
    switch (kind) {
    case K_DB:
        if (v <= -60) put(t, VW, "  OFF");
        else num(t, 2, v, 1, v > 0), t[3] = 'd', t[4] = 'B';
        break;
    case K_HZ:
        v = HZ3[v];
        if (v < 1000) num(t, 2, v, 1, 0), t[3] = 'H', t[4] = 'z';
        else if (v < 10000) num(t, 3, v % 1000 / 10, 2, 0), t[1] = '.', t[0] = (char)('0' + v / 1000), t[4] = 'k';
        else num(t, 3, v % 1000 / 100, 1, 0), t[2] = '.', num(t, 1, v / 1000, 1, 0), t[4] = 'k';
        break;
    case K_Q: v = Q100[v]; num(t, 4, v / 10 % 10, 1, 0), t[3] = '.', num(t, 2, v / 100, 1, 0); break;
    case K_MS:
        if (v < 1000) num(t, 2, v, 1, 0), t[3] = 'm', t[4] = 's';
        else num(t, 3, v % 1000 / 10, 2, 0), t[1] = '.', t[0] = (char)('0' + v / 1000), t[4] = 's';
        break;
    case K_OUT: put(t, VW, v ? " STER" : " MONO"); break;
    case K_SPEED: put(t, VW, v ? " FAST" : " SLOW"); break;
    case K_PRESET: num(t, 4, v + 1, 1, 0); break;
    default: num(t, 4, v, 1, 0);
    }
}
static int step(int kind, int v, int d, int lo, int hi) {
    if (kind == K_MS && hi > 320) {              // the delay times: 5 ms, from 1 s 10 ms
        for (; d > 0; d--) v += v >= 1000 ? 10 : 5;
        for (; d < 0; d++) v -= v > 1000 ? 10 : 5;
    } else v += d;
    return v < lo ? lo : v > hi ? hi : v;
}
static int load(struct fxui *u) {                // another effect: its values as made
    const struct fx *f = &FX[u->sel];
    int p[AL_NP];
    for (int i = 0; i <= NVAL; i++) u->val[i] = 0;
    if (is_al(f)) { al_load_var(f->alg, 0, p); for (int i = 0; i < AL_NP; i++) u->val[i] = (int16_t)p[i]; }
    else for (int i = 0; i < f->np; i++) u->val[i] = f->p[i].def;
    u->val[NVAL] = !f->mono;
    u->fx = u->sel + 1, u->cur = 0;
    return 1;
}
static int page(struct fxui *u) {                // every fire while the page is open: 1 = draw it again
    struct par p;
    int again = 0;
    if ((unsigned)u->sel >= (unsigned)NFX) return 0;
    if (u->fx != u->sel + 1) again = load(u), u->gen++, *u->nidx = *u->vidx = CENTER;
    int d = *u->nidx - CENTER;
    if (d) {
        *u->nidx = CENTER, again = 1;
        for (; d > 0 && get(u, u->cur + 1, &p) >= 0; d--) u->cur++;
        for (; d < 0 && u->cur > 0; d++) u->cur--;
    }
    int k = get(u, u->cur, &p);
    if ((d = *u->vidx - CENTER)) {
        int v = step(p.kind, u->val[k], d, p.lo, p.hi);
        *u->vidx = CENTER, again = 1;
        if (v != u->val[k]) {
            u->val[k] = (int16_t)v, u->gen++;
            if (p.kind == K_PRESET) {
                int q[AL_NP];
                al_load_var(FX[u->sel].alg, v, q);
                for (int i = 0; i < AL_NP; i++) u->val[i] = (int16_t)q[i];
            }
        }
    }
    u->stereo = u->val[NVAL];
    if (!again) return 0;
    put(u->title, TW, p.kind == K_PRESET ? FX[u->sel].pre[u->val[0]] : FX[u->sel].name);
    for (int i = 0; i < NT; i++) val_text(u->vtab + i * (VW + 1), p.kind, step(p.kind, u->val[k], i - CENTER, p.lo, p.hi));
    int n = u->cur;
    for (int i = CENTER, c = n; i >= 0; i--) { if (get(u, c, &p) >= 0) put(u->ntab + i * (NW + 1), NW, p.name); if (c) c--; }
    for (int i = CENTER + 1, c = n; i < NT; i++) { if (get(u, c + 1, &p) >= 0) c++; get(u, c, &p), put(u->ntab + i * (NW + 1), NW, p.name); }
    return 1;
}

// ---- The render: a chunk (job->n frames). Pass 0 measures (the peak, where the tail has died away), pass 1 writes. ----
#define MEM_AT ((sizeof(struct fxctx) + 7) & ~7u)
#define STACK 8192                               // (header.S: the render's own stack, its interrupts' too)
#define MEMSIZE (MEM_AT + AL_PRINT_MEM * 2 + STACK)
#define QUIET 24                                 // -63 dB
#define GAP (2205 * 44)                          // silence longer than the longest delay (2 s): nothing comes any more
#define FADE 4096
static void start(const struct fxui *u, struct fxjob *j) {   // (the memory comes cleared)
    const struct fx *f = &FX[u->sel];
    int p[AL_NP];
    j->loud = 0;
    if (is_al(f)) {
        for (int i = 0; i < AL_NP; i++) p[i] = u->val[i];
        al_print_start(f->alg, p, (int16_t *)((char *)cx + MEM_AT));
    } else if (f->alg < PHS) eq_start(f->alg - EQ, u->val);
}
// 0: go on; or, at the end, the frames it takes (pass 0: the tail cut where it has gone quiet)
static int32_t render(const struct fxui *u, struct fxjob *j, int32_t nout) {
    const struct fx *f = &FX[u->sel];
    int dry = f->alg <= 5;                       // (the reverbs and delays give the wet only)
    if (!j->P) start(u, j);
    for (int32_t left = j->n; left > 0; left -= BLK) {
        int32_t x[BLK], l[BLK], r[BLK];
        int m = left < BLK ? left : BLK, al = is_al(f), in = j->dcnt < BLK ? j->dcnt : BLK;
        for (int k = 0; k < BLK; k++) x[k] = k < in ? j->dptr[k] : 0;
        j->dptr += in, j->dcnt -= in;
        for (int k = 0; k < BLK; k++) l[k] = r[k] = al ? x[k] * 512 : x[k];
        if (al) {
            al_print_block(l, r);
            for (int k = 0; k < BLK; k++) l[k] = (l[k] + 256) >> 9, r[k] = (r[k] + 256) >> 9;
            if (dry) for (int k = 0; k < BLK; k++) l[k] += x[k], r[k] += x[k];
        } else if (f->alg < PHS) { eq_block(l); for (int k = 0; k < BLK; k++) r[k] = l[k]; }
        else ph_block(u->val, l, r);
        if (!j->stereo) for (int k = 0; k < BLK; k++) l[k] = r[k] = (l[k] + r[k]) >> 1;
        if (!j->pass) {
            int32_t pk = 0;
            for (int k = 0; k < m; k++) {
                int32_t a = l[k] < 0 ? -l[k] : l[k], b = r[k] < 0 ? -r[k] : r[k];
                if (b > a) a = b;
                if (a > pk) pk = a;
            }
            if (pk > j->pk) j->pk = pk;
            j->P += m;
            if (in || pk > QUIET) j->loud = j->P;
            if (j->P < nout && j->P - j->loud < GAP) continue;
            int32_t e = j->loud + FADE;
            return e < nout && !j->dcnt ? e : nout;
        }
        uint32_t G = j->G;
        int32_t tail = f->tail && !in ? nout - j->P : FADE + BLK;   // (the last of the tail fades out)
        for (int c = 0; c < (j->stereo ? 2 : 1); c++) {
            int32_t *d = c ? r : l;
            int16_t *o = c ? j->outR : j->outL;
            for (int k = 0; k < m; k++) {
                int32_t v = d[k], a = v < 0 ? -v : v;
                if (tail - k < FADE) a = a * (tail - k) >> 12;
                a = (int32_t)(((uint64_t)(uint32_t)a * G) >> 16);
                if (a > 32767) a = 32767;
                o[k] = (int16_t)(v < 0 ? -a : a);
            }
        }
        j->outL += m, j->outR += m, j->P += m;
    }
    return j->P >= nout ? nout : 0;
}

enum { OP_PAGE, OP_TAIL, OP_RENDER };
int32_t fx_main(int op, struct fxui *u, struct fxjob *j, int32_t a) {
    if (op == OP_PAGE) return page(u);
    if (op == OP_TAIL) return FX[u->sel].tail;
    cx = (struct fxctx *)j->ring;
    return render(u, j, a);
}
// What printfx.py reads out of the built file (header.S points here)
const int32_t fx_info[8] = {NFX, sizeof FX[0], MEMSIZE, sizeof(struct fxui), NT, NW, VW, TW};
const void *const fx_names = FX;
