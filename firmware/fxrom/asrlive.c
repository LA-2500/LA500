// The ASR-10's ROM effects 01-13 live (see asrlive.h). Each block (32 samples) runs in Akai's audio interrupt,
// in place on its send: integers only, samples in the 16-bit scale inside, coefficients Q15; the modulation
// (LFOs, rotor speeds, envelopes) once a block, a delay's length stepped across the block.
//
// What was measured on the exact ones (tools/asrfx/probe: the MPC 600 S port of the ES5510 programs) and kept:
//  - MIX as a send: wet = (MIX / 50) ^ 1.27, all wet from 50 (AL_W).
//  - DUAL DELAYS, 44KHZ DELAYS: one line, its input L + R at -3 dB; L's tap at TIME L, R's at TIME R; the
//    feedback from L's tap, inverted, FEEDBACK / 100.  DUAL DELAYS at half rate (2 s in 44100 words).
//  - The chorus: through each side on its own, ~9 ms, its dry kept inside (CHORUS MIX 99: dry 0.36, wet 0.66).
//  - The reverbs' RT60 against DECAY (fit2: AL_G_44K, AL_G_ROOM); ROOM nearly mono, as the exact one.
// The rest (phaser, flanger, rotor, distortion, compressor, wah) is made to the controls' names and ranges.
#include "vinyl.h"
#include "isolator.h"
#include "asrlive.h"
#include "asrhall.h"
#include "asrlive_tab.h"

// ---- The effects and their controls ----
static const char *const VN01[4] = {"FAVORITE REVERB", "SHORT REVERB", "MEDIUM REVERB", "LONG REVERB"};
static const char *const VN02[4] = {"FAVORITE REVERB", "SHORT REVERB", "MEDIUM REVERB", "LONG REVERB"};
static const char *const VN03[4] = {"SMALL ROOM", "BRIGHT ROOM", "DARK CHAMBER", "SHORT AMBIENCE"};
static const char *const VN04[4] = {"STEREO BOUNCE", "INFINITE LOOP", "SLAP", "TWIN PEAKS"};
static const char *const VN06[4] = {"WARM CHORUS", "ETHEREAL WASH", "WIDE POLICE", "WHEEL-MIX CHORUS"};
static const char *const VN07[4] = {"MEDIUM PHASE", "BRIGHT PHASE", "DEEP PHASE", "FAST PHASE"};
static const char *const VN08[4] = {"MEDIUM FLANGE", "BRIGHT FLANGE", "DEEP FLANGE", "FAST FLANGE"};
static const char *const VN09[4] = {"ROTORY OVERDRIVE", "CLEAN 122", "PRESSURE SWITCH", "PATCH SEL SWITCH"};
static const char *const VN10[4] = {"WARM CHORUS", "FAT CHORUS", "WIDE POLICE", "WHEEL-DELAY"};
static const char *const VN11[4] = {"SCREAMING LEAD", "TUBE AMP IN ROOM", "NUTHER VARIATION", "WHEEL FEEDBACK"};
static const char *const VN12[4] = {"SERIAL DIST+CHOR", "PARALLEL EFFECTS", "TRACKING FILTER", "WAH-WAH ON PEDAL"};
static const char *const VN13[4] = {"SUMPN FOR NUTHIN", "JERRYS PATCH", "DOWN TIME", "MUTRON LIVES"};
#define PRESET {"Preset", 0, 3}
#define REV(mix, pre) PRESET, {mix, 0, 99}, {"Decay", 0, 99}, {"LF Decay", -99, 99}, {"Diffusion", 0, 99}, \
    {"HF Damp", 0, 99}, {"HF Bandw", 0, 99}, {"Det Rate", 0, 99}, {"Det Amt", 0, 99}, {"Pre-Dly", 0, pre}
static const struct al_param P01[] = {REV("Level", 320)}, P02[] = {REV("Mix", 150)}, P03[] = {REV("Mix", 320)};
static const struct al_param P04[] = {PRESET, {"Mix", 0, 99}, {"Feedback", 0, 99}, {"Time L", 0, 2000}, {"Time R", 0, 2000}};
static const struct al_param P05[] = {PRESET, {"Mix", 0, 99}, {"Feedback", 0, 99}, {"Time L", 0, 1300}, {"Time R", 0, 1300}};
#define CREV PRESET, {"Rev Mix", 0, 99}, {"Decay", 0, 99}, {"LF Decay", -99, 99}, {"Diffusion", 0, 99}, \
    {"HF Damp", 0, 99}, {"HF Bandw", 0, 99}, {"Det Rate", 0, 99}, {"Det Amt", 0, 99}
static const struct al_param P06[] = {CREV, {"Ch Rate", 0, 99}, {"Ch Amt", 0, 99}, {"Ch Mix", 0, 99}, {"Ch Fdbk", -99, 99}};
static const struct al_param P07[] = {CREV, {"Ph Center", 0, 99}, {"Ph Rate", 0, 99}, {"Ph Width", 0, 99}, {"Ph Fdbk", -99, 99}, {"Ph Depth", 0, 99}};
static const struct al_param P08[] = {CREV, {"Fl Center", 0, 99}, {"Fl Rate", 0, 99}, {"Fl Width", 0, 99}, {"Fl Fdbk", -99, 99}, {"Fl Depth", 0, 99}};
static const struct al_param P09[] = {PRESET, {"Rev Mix", 0, 99}, {"Decay", 0, 99}, {"HF Damp", 0, 99}, {"Diffusion", 0, 99},
    {"Rotor Fast", 0, 99}, {"Rotor Slow", 0, 99}, {"Speed", 0, 1}, {"Dist In", 0, 99}, {"Dist Out", 0, 99}, {"Spkr Gain", 0, 99}, {"Dist Filt", 0, 99}};
static const struct al_param P10[] = {PRESET, {"Rev Mix", 0, 99}, {"Decay", 0, 99}, {"LF Decay", -99, 99}, {"HF Damp", 0, 99},
    {"Det Rate", 0, 99}, {"Det Amt", 0, 99}, {"Ch Rate", 0, 99}, {"Ch Amt", 0, 99}, {"Ch Mix", 0, 99}, {"Ch Fdbk", -99, 99},
    {"DDL L", 0, 1480}, {"DDL R", 0, 1480}, {"DDL Fdbk", 0, 99}};
static const struct al_param P11[] = {PRESET, {"Rev Mix", 0, 99}, {"Decay", 0, 99}, {"HF Damp", 0, 99}, {"Comp Thr", 0, 99},
    {"Dist In", 0, 99}, {"Dist Out", 0, 99}, {"Dist LPF", 0, 99}, {"Dist HPF", 0, 99}, {"Flange Rt", 0, 99}, {"Sys Fdbk", -99, 99}};
static const struct al_param P12[] = {PRESET, {"Dist>Chor", 0, 99}, {"Chor>Rev", 0, 99}, {"Dist In", 0, 99}, {"Dist Out", 0, 99},
    {"Filt Fc", 0, 99}, {"Filt Q", 1, 25}, {"Dist Mix", 0, 99}, {"Decay", 0, 99}, {"LF Decay", -99, 99}, {"HF Damp", 0, 99},
    {"Ch Rate", 0, 99}, {"Ch Amt", 0, 99}, {"Ch Mix", 0, 99}};
static const struct al_param P13[] = {PRESET, {"Rev Mix", 0, 99}, {"Decay", 0, 99}, {"Rev Damp", 0, 99}, {"Comp Thr", 0, 99},
    {"Dist In", 0, 99}, {"Dist Out", 0, 99}, {"Wah Center", 0, 99}, {"Wah Range", -99, 99}, {"Sys Fdbk", -99, 99}};
// JUNO CHORUS (round 19's, from Print FX): the Juno-60's two switches, both, and Print FX's own setting
static const char *const VNJ[4] = {"CHORUS I", "CHORUS II", "CHORUS I+II", "SLOW AND WIDE"};
static const int16_t VJ[4][AL_NP] = {{0, 7, 127, 127}, {1, 12, 127, 127}, {2, 127, 12, 127}, {3, 6, 80, 127}};
static const struct al_param PJ[] = {PRESET, {"Rate", 0, 127}, {"Depth", 0, 127}, {"Mix", 0, 127}};
static const char *const VNV[4] = {"", "", "", ""};
static const int16_t VV[4][AL_NP] = {{0, 64, 0, 64}, {0, 64, 0, 64}, {0, 64, 0, 64}, {0, 64, 0, 64}};
static const struct al_param PV[] = {{"Preset", 0, 0}, {"Comp", 0, 127}, {"Noise", 0, 127}, {"Wow/Flut", 0, 127}};
static const int16_t VI[4][AL_NP];               // (all 0 dB)
static const struct al_param PI[] = {{"Preset", 0, 0}, {"Low", -60, 4}, {"Mid", -60, 4}, {"High", -60, 4}};
#define N(a) (int)(sizeof a / sizeof a[0])
const struct al_fx AL[AL_FX] = {
    {0},
    {"ASR HALL", N(P01), P01, VN01, V01, 1, 0},     {"44KHZ REVERB", N(P02), P02, VN02, V02, 1, 0},
    {"ROOM REVERB", N(P03), P03, VN03, V03, 1, 0},  {"DUAL DELAYS", N(P04), P04, VN04, V04, 0, 0},
    {"44KHZ DELAYS", N(P05), P05, VN04, V05, 0, 0},
    // the combinations without their reverb (the user, 2026-12-11): its values kept, hidden (hide: their bits)
    {"CHORUS", N(P06), P06, VN06, V06, 0, 0x1fe},    {"PHASER", N(P07), P07, VN07, V07, 0, 0x1fe},
    {"FLANGER", N(P08), P08, VN08, V08, 0, 0x1fe},   {"ROT.SPEAKER", N(P09), P09, VN09, V09, 0, 0x1e},
    {"CHORUS+DDL", N(P10), P10, VN10, V10, 0, 0x7e}, {"CMP+DIST", N(P11), P11, VN11, V11, 0, 0xe},
    {"DIST+CHORUS", N(P12), P12, VN12, V12, 0, 0x704}, {"WAH+DIST", N(P13), P13, VN13, V13, 0, 0xe},
    {"JUNO CHORUS", N(PJ), PJ, VNJ, VJ, 0, 0},
    {"VINYL SIM", N(PV), PV, VNV, VV, 0, 0},
    {"ISOLATOR", N(PI), PI, VNV, VI, 0, 0},
};


static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
#define CLIP(v) ((v) < -32767 ? -32767 : (v) > 32767 ? 32767 : (v))
#define M15(a, b) (((a) * (b)) >> 15)
#define R15(a, b) (((a) * (b) + 16384) >> 15)

void al_load_var(int rom, int v, int *p) {
    const struct al_fx *f = &AL[rom];
    v = clampi(v, 0, f->p[0].hi);
    for (int i = 0; i < AL_NP; i++) p[i] = i < f->np ? f->var[v][i] : 0;
    p[0] = v;
}

// ---- Coefficients (c[]) and states (st[]) ----
enum {
    C_W, C_FB, C_TL, C_TR,                       // the delays: input gain, feedback, the taps
    C_CINC, C_CDEP, C_CDRY, C_CWET, C_CFB,       // chorus
    C_MINC, C_MBASE, C_MDEP, C_MFB, C_MMIX,      // phaser / flanger: LFO step, centre, swing, feedback, depth
    C_DRV, C_DOUT, C_DLP, C_DHP, C_DMIX, C_DQ,   // distortion: drive, out level, filters, mix, Q
    C_THR, C_SFB, C_WC, C_WR,                    // compressor threshold, system feedback, wah centre, range
    C_HI, C_LO, C_SG, C_X1, C_X2,                // rotor: horn / drum targets (phase steps), speaker gain; R12 routing
    C_REV,                                       // the reverb's level (Q15: 0 = not run)
    C_EL,                                        // the effect's out level (Q12: LVL)
};
enum { S_HPOS, S_DPOS, S_OL, S_OR, S_ENV, S_GAIN, S_LP0, S_LP1, S_HP0, S_HP1, S_B0, S_B1, S_L0, S_L1,
       S_HINC, S_DINC, S_XO, S_XO1, S_AP };      // (S_AP: 8 allpass states; S_FB: 32 past outputs follow)

// The reverb part's tank values (asrhall.h's order), size and decay table
static void rev_params(int rom, const int *p, int *q) {
    static const int DEF[AH_N] = {99, 40, 0, 50, 30, 86, 30, 12, 0};
    for (int i = 0; i < AH_N; i++) q[i] = DEF[i];
    switch (rom) {
    case 1: case 2: case 3: for (int i = 0; i < AH_N; i++) q[i] = p[1 + i]; q[AH_MIX] = rom == 1 ? p[1] : 99; break;
    case 6: case 7: case 8: for (int i = 1; i < 8; i++) q[i] = p[1 + i]; break;   // decay .. det amt
    case 9: q[AH_DECAY] = p[2], q[AH_HFD] = p[3], q[AH_DIFF] = p[4]; break;
    case 10: q[AH_DECAY] = p[2], q[AH_LF] = p[3], q[AH_HFD] = p[4], q[AH_DRATE] = p[5], q[AH_DAMT] = p[6]; break;
    case 11: q[AH_DECAY] = p[2], q[AH_HFD] = p[3]; break;
    case 12: q[AH_DECAY] = p[8], q[AH_LF] = p[9], q[AH_HFD] = p[10]; break;
    case 13: q[AH_DECAY] = p[2], q[AH_HFD] = p[3]; break;
    }
}
// the reverb's wet level x 4096 (44K, ROOM, the combinations': tools/asrfx probe vs live, noise gains)
static const int16_t REV_TRIM[AL_FX] = {0, 4096, 3100, 1710, 0, 0, 2125, 1994, 1630, 1096, 938, 1600, 2000, 1600};
// the out level of 04-13 (Q12, 4096 = as made): to the exact ones' wet gain (tools/asrfx probe vs live, noise)
// (2026-12-11, the user: "raise level for the presets ... still low": DUAL DELAYS +3 dB, CHORUS +3, CHORUS+DDL +2,
// DIST+CHORUS +2; ROOM +1.5 in REV_TRIM; ROT.SPEAKER's dist path +3 dB)
static const int16_t LVL[AL_FX] = {0, 4096, 4096, 4096, 5786, 4096, 5786, 4096, 4096, 4096, 5157, 4096, 5157, 4096, 4096, 4096, 4096};
static int rev_level(int rom, const int *p) {    // the reverb's own MIX (Q15), as the ASR-10's curve
    if (rom == 1) return 32767;
    if (rom == 12) return 32767;                 // (its CHOR INTO REV MIX is the routing: al_block)
    return AL_W[clampi(p[1], 0, 99)];
}
static struct ahall *tank_of(int s) { return s == 2 ? &al_ptank : &al_tank; }
static void rev_set(int s) {
    struct al_slot *a = &al_s[s];
    struct ahall *t = tank_of(s);
    int rom = a->rom, q[AH_N];
    rev_params(rom, a->p, q);
    t->gtrim = REV_TRIM[rom] * rev_level(rom, a->p) >> 15;
    ah_set(t, q);
}
static void rev_size(struct ahall *t, int rom) {
    if (rom == 1) ah_size(t, 256, 0, 4096);
    else if (rom == 3) ah_size(t, 96, AL_G_ROOM, 4096);
    else ah_size(t, 192, AL_G_44K, 4096);
}

static int32_t sinq(uint32_t ph) {               // Q15 sine of a phase (a turn = 2^32)
    int i = ph >> 24, f = (ph >> 8) & 0xffff;
    return AL_SIN[i] + (((AL_SIN[i + 1] - AL_SIN[i]) * f) >> 16);
}

int32_t al_sinq(uint32_t ph) { return sinq(ph); }
static void setc(int s, int rom, const int *p) {
    struct al_slot *a = &al_s[s];
    for (int i = 0; i < AL_NP; i++) a->p[i] = p[i];
    int32_t *c = a->c;
    switch (rom) {
    case 4: case 5: {
        c[C_W] = M15(23170, AL_W[clampi(p[1], 0, 99)]);          // L + R at -3 dB, the MIX
        c[C_FB] = clampi(p[2], 0, 99) * 32768 / 100;
        int k = rom == 4 ? 2205 : 4410;                          // steps a 100 ms
        c[C_TL] = clampi(p[3] * k / 100, 1, 65535 - 64), c[C_TR] = clampi(p[4] * k / 100, 1, 65535 - 64);
        break;
    }
    case 6: case 10: case 12: {                  // the chorus
        int r = rom == 6 ? 9 : rom == 10 ? 7 : 11;               // its controls: rate, amt, mix, feedback
        c[C_CINC] = (int32_t)AL_LFO[clampi(p[r], 0, 99)];
        c[C_CDEP] = clampi(p[r + 1], 0, 99) * (95 * 256 / 99);    // +-4.3 ms at 99 (x256 half-rate steps)
        int m = clampi(p[r + 2], 0, 99);
        c[C_CDRY] = m <= 50 ? 32768 - m * 25 : 23003 - (m - 50) * 227;   // (exact: 50 dry .70 wet .50; 99 .36 .66)
        c[C_CWET] = m <= 50 ? m * 328 : 16400 + (m - 50) * 106;
        c[C_CFB] = rom == 12 ? 0 : clampi(p[r + 3], -99, 99) * 26000 / 99;
        if (rom == 10) {                                         // the DDL after it: half rate, 1.48 s at most
            c[C_TL] = clampi(p[11] * 2205 / 100, 1, 32767 - 64), c[C_TR] = clampi(p[12] * 2205 / 100, 1, 32767 - 64);
            c[C_FB] = clampi(p[13], 0, 99) * 32768 / 100;
        }
        if (rom == 12) {
            c[C_DRV] = AL_DRV[clampi(p[3], 0, 99)], c[C_DOUT] = clampi(p[4], 0, 99) * 330;
            c[C_DLP] = AL_TGL[clampi(p[5], 0, 99)];               // (50 Hz x Fc, as the exact one)
            c[C_DQ] = 65536 / clampi(p[6], 1, 25), c[C_DMIX] = clampi(p[7], 0, 99) * 330;
            c[C_X1] = clampi(p[1], 0, 99) * 330, c[C_X2] = clampi(p[2], 0, 99) * 330;
        }
        break;
    }
    case 7: case 8: {                            // the phaser, the flanger: centre, rate, width, feedback, depth
        c[C_MINC] = (int32_t)AL_LFO[clampi(p[10], 0, 99)];
        int ce = clampi(p[9], 0, 99), w = clampi(p[11], 0, 99);
        if (rom == 7) c[C_MBASE] = 8 + ce, c[C_MDEP] = w * 48 / 99;        // the allpasses' step (AL_APC): up 6 octaves
        else c[C_MBASE] = (8 + ce * 4) << 8, c[C_MDEP] = (c[C_MBASE] - (4 << 8)) / 99 * w;   // flanger: 0.2-9 ms (x256)
        c[C_MFB] = clampi(p[12], -99, 99) * (rom == 7 ? 26000 : 30000) / 99;
        c[C_MMIX] = clampi(p[13], 0, 99) * 16384 / 99;
        break;
    }
    case AL_VINYL: vs_set(&vs[s], clampi(p[1], 0, 127), clampi(p[2], 0, 127), clampi(p[3], 0, 127)); break;
    case AL_ISOL: is_set(&is[s], clampi(p[1], -60, 4), clampi(p[2], -60, 4), clampi(p[3], -60, 4)); break;
    case AL_JUNO:                                // a triangle, 0.1-8 Hz; the line 1.7 ms + Depth to 3.6 ms
        c[C_CINC] = (10 + clampi(p[1], 0, 127) * 800 / 127) * 974 * AL_BLK;
        c[C_CDEP] = clampi(p[2], 0, 127) * 160 / 127, c[C_CWET] = clampi(p[3], 0, 127) * 32768 / 127;
        break;
    case 9:
        c[C_HI] = (int32_t)AL_ROT[clampi(p[7] ? p[5] : p[6], 0, 99)];
        c[C_LO] = c[C_HI] / 8 * 7;
        c[C_DRV] = AL_DRV[clampi(p[8], 0, 99)], c[C_DOUT] = clampi(p[9], 0, 99) * 330;
        c[C_SG] = clampi(p[10], 0, 99) * 655;
        c[C_DLP] = AL_OP[24 + clampi(p[11], 0, 99) * 73 / 99];   // (200 Hz x 40^(v/99), as the exact one: 10 ~300 Hz, 90 ~6 kHz)
        break;
    case 11: case 13:
        c[C_THR] = AL_THR[clampi(p[4], 0, 99)];
        c[C_DRV] = AL_DRV[clampi(p[5], 0, 99)], c[C_DOUT] = clampi(p[6], 0, 99) * 330;
        c[C_SFB] = clampi(p[rom == 11 ? 10 : 9], -99, 99) * 22000 / 99;
        if (rom == 11) {
            c[C_DLP] = AL_OP[clampi(p[7], 0, 99)], c[C_DHP] = AL_OP[clampi(p[8], 0, 99)];
            c[C_MINC] = (int32_t)AL_LFO[clampi(p[9], 0, 99)], c[C_MBASE] = 60 << 8, c[C_MDEP] = 50 << 8;
        } else c[C_WC] = clampi(p[7], 0, 99), c[C_WR] = clampi(p[8], -99, 99);
        break;
    }
    if (AL[rom].reverb) c[C_REV] = rev_level(rom, p);
    c[C_EL] = LVL[rom];
}
void al_set(int s, const int *p) {
    setc(s, al_s[s].rom, p);
    if (al_rev == s || s == 2) rev_set(s);
}
void al_stop(int s) {
    if (al_rev == s) al_rev = -1;
    al_s[s].rom = 0;
}
void al_start(int s, int rom, const int *p) {
    struct al_slot *a = &al_s[s];
    al_stop(s);
    for (int i = 0; i < 32; i++) a->st[i] = 0;
    for (int i = 0; i < 4; i++) a->ph[i] = 0;
    a->pos = 0, a->st[S_GAIN] = 32767;
    if (rom == AL_VINYL) vs_reset(&vs[s]);
    if (rom == AL_ISOL) is_reset(&is[s]);
    setc(s, rom, p);
    a->rom = rom;                                // (last: the interrupt runs it from here)
}
void al_take_rev(int s) {
    al_rev = -1;
    ah_reset(&al_tank);
    if (s < 0 || !al_s[s].rom || !AL[al_s[s].rom].reverb) return;
    rev_size(&al_tank, al_s[s].rom);
    rev_set(s);
    al_rev = s;
}

// ---- The stages, 32 samples at 44.1 kHz, the 16-bit scale. The combinations (06-13) at full rate and stereo in
// since 2026-12-11 (they ran at half rate, mono in, before: dull and one chorus voice a side). DUAL DELAYS and
// CHORUS+DDL's delay stay at half rate (2 s / 1.48 s in their memory) ----
#define B AL_BLK
#define H (AL_BLK / 2)
// a line of mask + 1 words: written at at, read d (x256) steps back
static inline int32_t rd(const int16_t *m, int mask, uint32_t at, int32_t d) {
    int i = d >> 8, f = d & 255;
    int32_t x = m[(at - i) & mask], y = m[(at - i - 1) & mask];
    return x + (((y - x) * f) >> 8);
}
// the chorus: each side its own line (2048 words, half rate: its voices to 11 kHz; the dry at full rate), two
// voices on it (opposite phases; the right side a quarter turn on), its feedback from the first; the dry kept per
// its mix. xl == xr (mono in, DIST+CHORUS): one line, one voice a side
static void chorus(struct al_slot *a, const int32_t *xl, const int32_t *xr, int32_t *ol, int32_t *orr) {
    const int32_t *c = a->c;
    uint32_t ph = a->ph[0], ph2 = ph + (uint32_t)c[C_CINC];
    const int32_t base = 198 << 8, dep = c[C_CDEP], fb = c[C_CFB], dry = c[C_CDRY], wet = M15(c[C_CWET], 23170);   // (two voices: -3 dB each)
    uint32_t at0 = (uint32_t)a->st[S_HPOS];
    if (xl == xr) {                              // mono in: one line, a voice a side (opposite phases), full wet
        int16_t *m = a->mem;
        int32_t s0 = M15(dep, sinq(ph)), s1 = M15(dep, sinq(ph2)), w2 = c[C_CWET];
        int32_t d0 = base + s0, d1 = base - s0, e0 = ((base + s1) - d0) / H, e1 = ((base - s1) - d1) / H;
        int32_t pl = a->st[S_XO], pr = a->st[S_XO1];
        uint32_t at = at0;
        for (int k = 0; k < H; k++, at++) {
            int32_t t0 = rd(m, 2047, at, d0), t1 = rd(m, 2047, at, d1);
            int32_t w = ((xl[2 * k] + xl[2 * k + 1]) >> 1) + M15(fb, t0);
            m[at & 2047] = (int16_t)CLIP(w);
            int32_t wl = M15(w2, t0), wr = M15(w2, t1), y0 = M15(dry, xl[2 * k]), y1 = M15(dry, xl[2 * k + 1]);
            ol[2 * k] = y0 + ((pl + wl) >> 1), ol[2 * k + 1] = y1 + wl, orr[2 * k] = y0 + ((pr + wr) >> 1), orr[2 * k + 1] = y1 + wr;
            pl = wl, pr = wr, d0 += e0, d1 += e1;
        }
        a->st[S_XO] = pl, a->st[S_XO1] = pr, a->st[S_HPOS] = (int32_t)at, a->ph[0] = ph2;
        return;
    }
    for (int ch = 0; ch < 2; ch++) {
        const int32_t *x = ch ? xr : xl;
        int32_t *o = ch ? orr : ol;
        int16_t *m = a->mem + ch * 2048;
        uint32_t q = ch ? 0x40000000u : 0, at = at0;
        int32_t s0 = M15(dep, sinq(ph + q)), s1 = M15(dep, sinq(ph2 + q));
        int32_t d0 = base + s0, d1 = base - s0, e0 = ((base + s1) - d0) / H, e1 = ((base - s1) - d1) / H;
        int32_t pw = a->st[S_XO + ch];
        for (int k = 0; k < H; k++, at++) {
            int32_t t0 = rd(m, 2047, at, d0), t1 = rd(m, 2047, at, d1);
            int32_t w = ((x[2 * k] + x[2 * k + 1]) >> 1) + M15(fb, t0);
            m[at & 2047] = (int16_t)CLIP(w);
            int32_t wv = M15(wet, t0 + t1);
            o[2 * k] = M15(dry, x[2 * k]) + ((pw + wv) >> 1), o[2 * k + 1] = M15(dry, x[2 * k + 1]) + wv;
            pw = wv, d0 += e0, d1 += e1;
        }
        a->st[S_XO + ch] = pw;
    }
    a->st[S_HPOS] = (int32_t)(at0 + H), a->ph[0] = ph2;
}
// the flanger (a voice a side on its own line, the right a quarter on): feedback, depth = the wet's share
static void flanger(struct al_slot *a, const int32_t *xl, const int32_t *xr, int32_t *ol, int32_t *orr, int32_t mix, int32_t fb) {
    const int32_t *c = a->c;
    uint32_t ph = a->ph[1], ph2 = ph + (uint32_t)c[C_MINC], at0 = (uint32_t)a->st[S_HPOS];
    for (int ch = 0; ch < 2; ch++) {
        const int32_t *x = ch ? xr : xl;
        int32_t *o = ch ? orr : ol;
        int16_t *m = a->mem + 8192 + ch * 2048;
        uint32_t q = ch ? 0x40000000u : 0, at = at0;
        int32_t d = c[C_MBASE] + M15(c[C_MDEP] >> 4, sinq(ph + q)) * 16, e = c[C_MBASE] + M15(c[C_MDEP] >> 4, sinq(ph2 + q)) * 16;
        if (d < 256) d = 256;
        if (e < 256) e = 256;
        int32_t st = (e - d) / B;
        for (int k = 0; k < B; k++, at++) {
            int32_t t = rd(m, 2047, at, d), w = x[k] + M15(fb, t);
            m[at & 2047] = (int16_t)CLIP(w);
            o[k] = x[k] + M15(mix, t - x[k]);
            d += st;
        }
    }
    a->st[S_HPOS] = (int32_t)(at0 + B), a->ph[1] = ph2;
}
// the phaser: 6 first-order allpasses a side (the right's sweep a quarter turn on), feedback from its end
static void phaser(struct al_slot *a, const int32_t *xl, const int32_t *xr, int32_t *ol, int32_t *orr) {
    const int32_t *c = a->c;
    uint32_t ph = a->ph[1] + (uint32_t)c[C_MINC];
    a->ph[1] = ph;
    const int32_t fb = c[C_MFB], mix = c[C_MMIX];
    for (int ch = 0; ch < 2; ch++) {
        const int32_t *x = ch ? xr : xl;
        int32_t *o = ch ? orr : ol, *st = &a->st[S_AP + ch * 7];
        int i = c[C_MBASE] + M15(c[C_MDEP], sinq(ph + (ch ? 0x40000000u : 0)) + 32767);   // (from the centre up)
        int32_t g = AL_APC[clampi(i, 0, 143)], y = st[6], z0 = st[0], z1 = st[1], z2 = st[2], z3 = st[3], z4 = st[4], z5 = st[5];
        for (int k = 0; k < B; k++) {
            int32_t v = x[k] + M15(fb, y), u;
            v = CLIP(v);
            u = M15(g, v) + z0, z0 = v - M15(g, u), v = u;
            u = M15(g, v) + z1, z1 = v - M15(g, u), v = u;
            u = M15(g, v) + z2, z2 = v - M15(g, u), v = u;
            u = M15(g, v) + z3, z3 = v - M15(g, u), v = u;
            u = M15(g, v) + z4, z4 = v - M15(g, u), v = u;
            u = M15(g, v) + z5, z5 = v - M15(g, u), v = CLIP(u);
            y = v, o[k] = x[k] + M15(mix, v - x[k]);
        }
        st[6] = y, st[0] = z0, st[1] = z1, st[2] = z2, st[3] = z3, st[4] = z4, st[5] = z5;
    }
}
// JUNO CHORUS: one line (both sides in), swept by a triangle; its two outputs the sweep (left) and its opposite
// (right), added to each side's dry
static int32_t tri16(uint32_t ph) { int32_t v = (int32_t)(ph >> 15); return v < 65536 ? v : 131071 - v; }   // 0..65535
static void juno(struct al_slot *a, const int32_t *xl, const int32_t *xr, int32_t *ol, int32_t *orr) {
    const int32_t *c = a->c;
    int16_t *m = a->mem;
    const int32_t base = 75 << 8, dep = c[C_CDEP], wet = c[C_CWET];
    uint32_t ph2 = a->ph[0] + (uint32_t)c[C_CINC], at = (uint32_t)a->st[S_HPOS];
    int32_t s0 = (dep * tri16(a->ph[0])) >> 8, s1 = (dep * tri16(ph2)) >> 8, st = (s1 - s0) / B;
    int32_t d0 = base + s0, d1 = base + (dep << 8) - s0;
    for (int k = 0; k < B; k++, at++) {
        m[at & 2047] = (int16_t)((xl[k] + xr[k]) >> 1);
        ol[k] = xl[k] + M15(wet, rd(m, 2047, at, d0)), orr[k] = xr[k] + M15(wet, rd(m, 2047, at, d1));
        d0 += st, d1 -= st;
    }
    a->st[S_HPOS] = (int32_t)at, a->ph[0] = ph2;
}
static inline int32_t clipc(int32_t v) {         // a soft clip: 1.5 x - 0.5 x^3 on +-1
    v = CLIP(v);
    int32_t v2 = (v * v) >> 15;
    return (v * (98304 - v2)) >> 16;
}
// drive (x256) -> soft clip -> out level (Q15, x 2), in place; sh: the headroom before the clip (2^sh)
static void dist(int32_t g, int32_t o, int32_t *x, int sh) {
    for (int k = 0; k < B; k++) x[k] = M15(o, clipc((x[k] * g) >> (8 + sh))) * 2;
}
// the compressor: a peak envelope, the gain to bring it to the threshold (2:1), once a block
static void comp(struct al_slot *a, int32_t *x) {
    int32_t e = a->st[S_ENV];
    for (int k = 0; k < B; k++) { int32_t v = x[k] < 0 ? -x[k] : x[k]; e = v > e ? v : e - (e >> 9); }
    a->st[S_ENV] = e;
    int32_t t = a->c[C_THR], g = 32767;
    if (e > t) g = ((t << 15) / e + 32768) >> 1;
    int32_t g0 = a->st[S_GAIN], sg = (g - g0) / B;
    for (int k = 0; k < B; k++) x[k] = M15(g0, x[k]), g0 += sg;
    a->st[S_GAIN] = g;
}
// a state-variable filter (trapezoidal): g = tan(pi fc / fs) Q16 (AL_TG, AL_TGL), damping kd (Q15, 2 / Q);
// mode 0 low-pass, 1 band-pass
static void svf(int32_t *x, int32_t g, int32_t kd, int32_t *s, int mode) {
    int32_t den = 32768 + (int32_t)(((int64_t)g * ((g >> 1) + kd)) >> 16);
    int32_t a1 = (int32_t)((1 << 30) / den), a2 = (int32_t)(((int64_t)g * a1) >> 16);
    int32_t i1 = s[0], i2 = s[1];
    for (int k = 0; k < B; k++) {                // (v2 = i2 + g v1: a3 = g a2; rounded, so no drift at low fc)
        int32_t v1 = R15(a1, i1) + R15(a2, x[k] - i2);
        v1 = CLIP(v1);
        int32_t v2 = i2 + ((g * v1 + 32768) >> 16);
        i1 = 2 * v1 - i1, i2 = 2 * v2 - i2;
        x[k] = mode ? v1 : CLIP(v2);
    }
    s[0] = i1, s[1] = i2;
}
// the rotor: a horn (over 800 Hz: Doppler + level) and a drum (level), each speeding to its target
static void rotor(struct al_slot *a, const int32_t *x, int32_t *ol, int32_t *orr) {
    const int32_t *c = a->c;
    int32_t *st = a->st;
    st[S_HINC] += (c[C_HI] - st[S_HINC]) >> 5, st[S_DINC] += (c[C_LO] - st[S_DINC]) >> 7;   // (inertia: horn ~0.7 s, drum ~3 s)
    uint32_t hp = a->ph[2], hp2 = hp + (uint32_t)st[S_HINC], dp = a->ph[3] + (uint32_t)st[S_DINC];
    a->ph[3] = dp;
    int16_t *m = a->mem + 12288;
    int32_t base = 88 << 8, dep = 18 << 8;                       // 2 ms +- 0.4 ms
    int32_t dl = base + M15(dep, sinq(hp)), el = base + M15(dep, sinq(hp2));
    int32_t dr = base + M15(dep, sinq(hp + 0x40000000u)), er = base + M15(dep, sinq(hp2 + 0x40000000u));
    int32_t sl = (el - dl) / B, sr = (er - dr) / B, g = c[C_SG];
    int32_t aml = M15(g, 24576 + M15(8192, sinq(hp2 + 0x40000000u))), amr = M15(g, 24576 + M15(8192, sinq(hp2 + 0x80000000u)));
    int32_t dml = M15(g, 28672 + M15(4096, sinq(dp))), dmr = M15(g, 28672 + M15(4096, sinq(dp + 0x40000000u)));
    int32_t lo = st[S_XO];
    uint32_t at = (uint32_t)st[S_HPOS];
    for (int k = 0; k < B; k++, at++) {
        lo += M15(x[k] - lo, 3651);              // (800 Hz, one pole)
        m[at & 2047] = (int16_t)CLIP(x[k] - lo);
        int32_t hl = rd(m, 2047, at, dl), hr = rd(m, 2047, at, dr);
        ol[k] = M15(aml, hl) + M15(dml, lo), orr[k] = M15(amr, hr) + M15(dmr, lo);
        dl += sl, dr += sr;
    }
    st[S_XO] = lo, st[S_HPOS] = (int32_t)at, a->ph[2] = hp2;
}
static void onepole_lp(int32_t *x, int32_t g, int32_t *s) { int32_t y = *s; for (int k = 0; k < B; k++) y += M15(x[k] - y, g), x[k] = y; *s = y; }
static void onepole_hp(int32_t *x, int32_t g, int32_t *s) { int32_t y = *s; for (int k = 0; k < B; k++) y += M15(x[k] - y, g), x[k] -= y; *s = y; }

// a half-rate stereo-tap delay on one line (DUAL DELAYS, the DDL): in[] (H, its gain in), out at the taps (H)
static void delay_h(struct al_slot *a, const int32_t *in, int mask, int off, int inv, int32_t *ol, int32_t *orr) {
    const int32_t *c = a->c;
    int16_t *m = a->mem + off;
    uint32_t at = (uint32_t)a->st[S_DPOS];
    int32_t fb = inv ? -c[C_FB] : c[C_FB], tl0 = c[C_TL], tr0 = c[C_TR];
    for (int k = 0; k < H; k++, at++) {
        int32_t tl = m[(at - tl0) & mask], tr = m[(at - tr0) & mask];
        int32_t w = in[k] + M15(fb, tl);
        m[at & mask] = (int16_t)CLIP(w);
        ol[k] = tl, orr[k] = tr;
    }
    a->st[S_DPOS] = (int32_t)at;
}
// half rate (H) to full (B), linear: into l, r (16-bit scale) with gain g (Q15), added when add
static void up16(struct al_slot *a, const int32_t *lh, const int32_t *rh, int32_t g, int32_t *l, int32_t *r, int add) {
    int32_t pl = a->st[S_OL], pr = a->st[S_OR];
    for (int k = 0; k < H; k++) {
        int32_t vl = M15(g, lh[k]), vr = M15(g, rh[k]);
        int32_t l0 = (pl + vl) >> 1, r0 = (pr + vr) >> 1;
        if (add) l[2 * k] += l0, r[2 * k] += r0, l[2 * k + 1] += vl, r[2 * k + 1] += vr;
        else l[2 * k] = l0, r[2 * k] = r0, l[2 * k + 1] = vl, r[2 * k + 1] = vr;
        pl = vl, pr = vr;
    }
    a->st[S_OL] = pl, a->st[S_OR] = pr;
}
void al_block(int s, int32_t *L, int32_t *R) {
    struct al_slot *a = &al_s[s];
    int rom = a->rom;
    if (!rom) return;
    if (AL[rom].reverb == 1) {                   // a reverb: the tank, if it is this slot's
        if (s == 2) ah_block(&al_ptank, L, R);
        else if (al_rev == s) ah_block(&al_tank, L, R);
        else for (int k = 0; k < B; k++) L[k] = R[k] = 0;
        return;
    }
    int32_t *c = a->c;
    if (rom == 5) {                              // 44KHZ DELAYS: full rate
        int16_t *m = a->mem;
        uint32_t at = a->pos;
        for (int k = 0; k < B; k++, at++) {
            int32_t in = M15(c[C_W], (L[k] + R[k]) >> 9), tl = m[(at - c[C_TL]) & 65535], tr = m[(at - c[C_TR]) & 65535];
            int32_t w = in - M15(c[C_FB], tl);
            m[at & 65535] = (int16_t)CLIP(w);
            L[k] = tl << 9, R[k] = tr << 9;
        }
        a->pos += B;
        return;
    }
    int32_t xl[B], xr[B], x[B], l[B], r[B];
    if (rom == 4) {                              // DUAL DELAYS: L + R at -3 dB x the mix in, half rate
        for (int k = 0; k < H; k++) { int32_t v = (L[2 * k] + L[2 * k + 1] + R[2 * k] + R[2 * k + 1]) >> 10; x[k] = M15(c[C_W], CLIP(v)); }
        delay_h(a, x, 65535, 0, 1, xl, xr);
        up16(a, xl, xr, 32767, l, r, 0);
        int32_t el = c[C_EL] >> 3;
        for (int k = 0; k < B; k++) L[k] = l[k] * el, R[k] = r[k] * el;
        return;
    }
    if (rom == 6 || rom == 7 || rom == 8 || rom == 10 || rom >= AL_JUNO) for (int k = 0; k < B; k++) {   // stereo in
        int32_t u = L[k] >> 9, v = R[k] >> 9;
        xl[k] = CLIP(u), xr[k] = CLIP(v);
    } else for (int k = 0; k < B; k++) { int32_t v = (L[k] + R[k]) >> 10; x[k] = CLIP(v); }   // mono in: (L + R) / 2
    switch (rom) {
    case 6: chorus(a, xl, xr, l, r); break;
    case 7: phaser(a, xl, xr, l, r); break;
    case 8: flanger(a, xl, xr, l, r, c[C_MMIX], c[C_MFB]); break;
    case AL_JUNO: juno(a, xl, xr, l, r); break;
    case AL_VINYL: for (int k = 0; k < B; k++) l[k] = xl[k], r[k] = xr[k];
        vs_block(&vs[s], a->mem, l, r); break;
    case AL_ISOL: for (int k = 0; k < B; k++) l[k] = xl[k], r[k] = xr[k];
        is_block(&is[s], l, r); break;
    case 9: {                                    // the distortion (blended in by Dist Out), its filter, the rotor
        if (c[C_DOUT]) {                         // (none at Dist Out 0)
            int32_t d[B];
            for (int k = 0; k < B; k++) d[k] = x[k];
            dist(c[C_DRV], 23170, d, 0);   // (+3 dB: the exact one's dist path, 9.3)
            onepole_lp(d, c[C_DLP], &a->st[S_LP0]);
            for (int k = 0; k < B; k++) x[k] += M15(c[C_DOUT], d[k] - x[k]);
        }
        rotor(a, x, l, r);
        break;
    }
    case 10: {                                   // chorus -> the DDL (half rate, added at -9 dB)
        chorus(a, xl, xr, l, r);
        int32_t dl[H], dr[H];
        for (int k = 0; k < H; k++) x[k] = (l[2 * k] + l[2 * k + 1] + r[2 * k] + r[2 * k + 1]) >> 2;
        delay_h(a, x, 32767, 32768, 0, dl, dr);
        up16(a, dl, dr, 11600, l, r, 1);
        break;
    }
    case 11: case 13: {                          // (+ the system feedback: the last block's out) comp -> dist -> ...
        for (int k = 0; k < B; k++) x[k] += M15(c[C_SFB], last[s][k]);
        comp(a, x);
        dist(c[C_DRV], c[C_DOUT] >> 2, x, 0);
        if (rom == 11) {
            onepole_lp(x, c[C_DLP], &a->st[S_LP0]);
            onepole_hp(x, c[C_DHP], &a->st[S_HP0]);
            {                                    // a light flange: a voice a side (the right a quarter on)
                uint32_t ph = a->ph[1], ph2 = ph + (uint32_t)c[C_MINC];
                int16_t *m = a->mem + 8192;
                int32_t d0 = c[C_MBASE] + M15(c[C_MDEP] >> 4, sinq(ph)) * 16, s0 = (c[C_MBASE] + M15(c[C_MDEP] >> 4, sinq(ph2)) * 16 - d0) / B;
                int32_t d1 = c[C_MBASE] + M15(c[C_MDEP] >> 4, sinq(ph + 0x40000000u)) * 16;
                int32_t s1 = (c[C_MBASE] + M15(c[C_MDEP] >> 4, sinq(ph2 + 0x40000000u)) * 16 - d1) / B;
                uint32_t at = (uint32_t)a->st[S_HPOS];
                for (int k = 0; k < B; k++, at++) {
                    m[at & 2047] = (int16_t)x[k];
                    int32_t t0 = rd(m, 2047, at, d0), t1 = rd(m, 2047, at, d1);
                    l[k] = x[k] + ((t0 - x[k]) >> 2), r[k] = x[k] + ((t1 - x[k]) >> 2);
                    d0 += s0, d1 += s1;
                }
                a->st[S_HPOS] = (int32_t)at, a->ph[1] = ph2;
            }
        } else {                                 // the wah: band-pass, its centre moved by the envelope (Wah Range)
            int i = c[C_WC] + c[C_WR] * (a->st[S_ENV] >> 7) / 64;   // (comp's envelope)
            svf(x, AL_TG[clampi(i, 0, 99)], 8192, &a->st[S_L0], 1);
            for (int k = 0; k < B; k++) { int32_t v = 2 * x[k]; l[k] = r[k] = CLIP(v); }   // (+6 dB: the band-pass's loss)
        }
        for (int k = 0; k < B; k++) last[s][k] = (l[k] + r[k]) >> 1;
        break;
    }
    case 12: {                                   // dist (its filter, mix) -> chorus (Dist>Chor); the dist past it
        int32_t d[B], q[B];
        const int32_t g = c[C_DRV], o = c[C_DOUT] >> 1, dm = c[C_DMIX], x1 = c[C_X1], el = c[C_EL] >> 3;
        for (int k = 0; k < B; k++) d[k] = M15(o, clipc((x[k] * g) >> 11)) * 2;   // (dist(): the exact one's -18 dB in)
        svf(d, c[C_DLP], c[C_DQ], &a->st[S_L0], 0);
        for (int k = 0; k < B; k++) { int32_t v = x[k] + M15(dm, d[k] - x[k]); q[k] = M15(x1, v), d[k] = v - q[k]; }
        chorus(a, q, q, l, r);
        for (int k = 0; k < B; k++) { int32_t u = l[k] + d[k], w = r[k] + d[k]; L[k] = CLIP(u) * el, R[k] = CLIP(w) * el; }
        a->pos += B;
        return;
    }
    }
    a->pos += B;
    int32_t el = c[C_EL] >> 3;                   // (Q12 -> x 2^9: Akai's scale)
    for (int k = 0; k < B; k++) L[k] = l[k] * el, R[k] = r[k] * el;
}

// The print (Print FX, printfx.c): the same effect offline, from the main loop, on its own slot and tank
void al_print_start(int rom, const int *p, int16_t *mem) {
    struct al_slot *a = &al_s[2];
    a->rom = 0, a->mem = mem, al_ptank.mem = mem + 65536;
    for (int i = 0; i < B; i++) last[2][i] = 0;
    al_start(2, rom, p);
    if (AL[rom].reverb) { ah_reset(&al_ptank); rev_size(&al_ptank, rom); rev_set(2); }
}
void al_print_block(int32_t *L, int32_t *R) { al_block(2, L, R); }
