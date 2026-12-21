// Runs the MPC500's own voice code (one voice, up to its filter) on the SH3-DSP core of the MPC2500 emulator.
// args: OS.bin rate(4096 = original pitch) blocks; input samples s16 on stdin, output s16 on stdout. See test_pitch.py.
#include "sh3.h"
#include <stdlib.h>
#include <string.h>
static uint8_t ram[0x1000000], xy[0x20000], flash[0x100000];
static uint8_t *at(uint32_t a) {
    a = sh3_phys(a);
    if ((a >> 24) == 5) return xy + (a & 0x1FFFF);
    if ((a >> 24) == 8) return ram + (a & 0xFFFFFF);
    if (a < sizeof flash) return flash + a;
    fprintf(stderr, "address %08x\n", a); exit(3);
}
static uint32_t rd(void *c, uint32_t a, int n) { uint32_t v = 0; (void)c; memcpy(&v, at(a), n); return v; }
static void wr(void *c, uint32_t a, uint32_t v, int n) { (void)c; memcpy(at(a), &v, n); }
#define W(a, v, n) wr(0, a, v, n)
int main(int argc, char **argv) {
    enum { SRC = 0x7A464, END = 0x7AA5C, RUN = 0xA50089B0, V = 0x88010000, OUT = 0xA5007158, SMP = 0x88800000 };
    FILE *f = fopen(argv[1], "rb"); if (argc != 4 || !f || !fread(flash, 1, sizeof flash, f)) return 2;
    memcpy(at(RUN), flash + SRC, END - SRC); size_t got = fread(at(SMP), 1, 0x400000, stdin); (void)got;
    W(V, SMP >> 1, 4); W(V + 8, 0x7FFFFFFF, 4); W(V + 16, atoi(argv[2]), 2);         // position, end, rate
    W(V + 20, 0x7FFF, 2); W(V + 26, 0x7FFF, 2); W(V + 28, 0x7FFF0000, 4); W(V + 32, 0x7FFF0000, 4);   // levels: full
    W(V + 18, 0, 2); W(V + 22, 0, 2); W(V + 24, 0, 2);
    unsigned long steps = 0;
    for (int b = atoi(argv[3]); b--;) {
        SH3 c; memset(&c, 0, sizeof c); sh3_reset(&c); c.bus = (Bus){ rd, wr, 0 };
        c.sr = SR_MD | SR_DSP | SR_S; c.r[13] = V; c.r[14] = 0xA5007010; c.r[15] = 0x88008000;
        W(0xA5007044, OUT, 4); c.pc = RUN + 0x7A57C - SRC;
        for (int n = 0; c.pc != RUN + 0x7A6D4 - SRC; n++, steps++) {
            sh3_step(&c);
            if (c.illegal || n > 5000) { fprintf(stderr, "stopped at %08x (%d)\n", c.pc, c.illegal); return 4; }
        }
        fwrite(at(OUT), 2, 32, stdout);
    }
    fprintf(stderr, "%lu", steps); return 0;
}
