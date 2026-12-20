#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct fxctx *cx;
static char T[12], NT_[9*11], VT[9*6]; static uint8_t ni, vi;
int32_t fx_main(int, struct fxui *, struct fxjob *, int32_t);
/* host <fx> <in.raw> <nin> <nout> <out.raw> [pass] [stereo] */
int main(int c, char **v) {
    struct fxui u = {0}; u.sel = atoi(v[1]); u.title = T; u.nidx = &ni; u.ntab = NT_; u.vidx = &vi; u.vtab = VT; ni = vi = CENTER;
    int nin = atoi(v[3]), nout = atoi(v[4]);
    fx_main(0, &u, 0, 0);
    if (c > 8) for (int k = atoi(v[8]); k; k--) { vi = CENTER + 1; fx_main(0, &u, 0, 0); }   /* [steps of the first value] */
    if (c > 7 && v[7][0] != '-') u.val[NVAL] = u.stereo = atoi(v[7]);
    int16_t *in = calloc(nin + 64, 2), *ring = calloc(MEMSIZE + 999, 1), *L = calloc(nout + 64, 2), *R = calloc(nout + 64, 2);
    FILE *f = fopen(v[2], "rb"); if (fread(in, 2, nin, f) != (size_t)nin) return 1; fclose(f);
    uint32_t G = 65536; int pk = 0, e = 0;
    for (int pass = 0; pass < 2; pass++) {
        memset(ring, 0, MEMSIZE);
        struct fxjob j = {0, ring, in, nin, L, R, 256, pass, 0, G, 0, u.stereo};
        while (!e) { j.n = nout - j.P < 256 ? nout - j.P : 256; e = fx_main(2, &u, &j, nout); }
        if (!pass) { pk = j.pk; nout = e; if (pk > 32767) G = 0x7fff0000u / pk; e = 0; }
    }
    f = fopen(v[5], "wb"); fwrite(L, 2, nout, f); if (u.stereo) fwrite(R, 2, nout, f); fclose(f);
    double rl = 0, d = 0; for (int i = 0; i < nout; i++) rl += L[i] * (double)L[i], d += abs(L[i] - R[i]);
    printf("%2d %-11.11s st%d tail %6d nout %6d pk %6d G %5.2f rms %6.0f LR %5.0f | %.11s |%.10s|%.5s|\n", u.sel, FX[u.sel].name, u.stereo, FX[u.sel].tail, nout, pk, G / 65536., __builtin_sqrt(rl / nout), d / nout, T, NT_ + 4 * 11, VT + 4 * 6);
    return 0;
}
