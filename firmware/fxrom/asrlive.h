// The ASR-10's ROM effects 01-13, live on Akai 1.24's FX1 / FX2 sends (asrlive.c): budget rewrites, not the
// ES5510 programs. Their controls are the ASR-10's (names, ranges, its 4 variations as Preset), less the BUS2
// and INPUT ones (a send has one input) and EARLY RFLECTION LEV; ROT.SPKR's FAST-SLOW SWITCH is a SPEED choice.
// The reverbs (01-03 and the combinations' reverb) are the ASR HALL tank (asrhall.c) at their size and decay;
// one tank: only one slot's reverb runs (al_rev). No OS headers.
#pragma once
#include <stdint.h>
#define AL_JUNO 14                               // JUNO CHORUS: not an ASR-10 effect, ours (was Print FX's; live since 2026-12-12)
#define AL_VINYL 15                              // VINYL SIM (vinyl.c), ours too; no presets (p[0] 0..0: its line not shown)
#define AL_ISOL 16                               // ISOLATOR (isolator.c), the same
#define AL_FX 17                                 // ROM-01..13 (0 unused), JUNO CHORUS, VINYL SIM, ISOLATOR
#define AL_NP 14                                 // the most values one has (Preset first)
#define AL_BLK 32
struct al_param { const char *name; short lo, hi; };   // name: short (10), as on the WINDOW page
struct al_fx {
    const char *name;                            // ours ("CHORUS": the ASR-10's CHORUS+REVRB, no reverb)
    int np;                                      // values (p[0] = Preset: the variation, 0-3)
    const struct al_param *p;
    const char *const *vname;                    // the 4 variations' names
    const int16_t (*var)[AL_NP];                 // and their values
    int reverb;                                  // 1: a reverb (01-03)
    unsigned hide;                               // values not shown (bit i: p[i]; the combinations' reverb's)
};
extern const struct al_fx AL[AL_FX];
struct al_slot {
    volatile int rom;                            // running (0: off)
    int p[AL_NP];
    int32_t c[32];                               // coefficients (al_set)
    uint32_t ph[4];                              // LFOs
    int32_t st[32];                              // filter states
    uint32_t pos;                                // its delay memory's write position
    int16_t *mem;                                // 64K words
};
void al_load_var(int rom, int v, int *p);        // a variation's values
void al_set(int s, const int *p);                // values -> coefficients (the slot's rom; the tank if it is al_rev's)
void al_start(int s, int rom, const int *p);     // stopped, cleared, set, started (not from the audio interrupt)
void al_stop(int s);
void al_take_rev(int s);                         // the tank to slot s (-1: nobody): cleared, set (not from the interrupt)
void al_block(int s, int32_t *L, int32_t *R);    // in place on a send (Akai's scale, +-2^24): its wet
// Print FX: the effect offline (not from the interrupt), its memory given: AL_PRINT_MEM words
#define AL_PRINT_MEM (65536 + 32768 + AL_BLK / 2)
void al_print_start(int rom, const int *p, int16_t *mem);
void al_print_block(int32_t *L, int32_t *R);     // as al_block: in place, Akai's scale; the wet only
