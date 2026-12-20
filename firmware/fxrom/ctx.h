// The effects' working memory: the engine runs from the flash, so it has no writable variables of its own. Everything
// that changes sits in one block in the new sample's work memory, reached through r13 (kept free by -ffixed-r13).
// Included before every file (-include): the MPC 2500 OS's sources (asrlive.c ...) keep their names for these.
#pragma once
#include "asrlive.h"
#include "asrhall.h"
#include "vinyl.h"
#include "isolator.h"
struct bq { int32_t b0, b1, b2, a1, a2, x1, x2, y1, y2; };
struct ph { int32_t x1[2][4], y1[2][4], last[2]; uint32_t ph; };
struct fxctx {
    struct al_slot slot;                         // (the 2500's slot 2: the print)
    struct ahall tank, tank0;
    struct vsim vsim;
    struct isol isol;
    int32_t lastb[AL_BLK];
    volatile int rev;
    struct bq q[3];
    int nb;
    struct ph phs;
};
#ifdef __sh__
register struct fxctx *cx asm("r13");
#else
extern struct fxctx *cx;                         // (the host test)
#endif
#define al_s (&cx->slot - 2)
#define vs (&cx->vsim - 2)
#define is (&cx->isol - 2)
#define last (&cx->lastb - 2)
#define al_rev (cx->rev)
#define al_ptank (cx->tank)
#define al_tank (cx->tank0)
