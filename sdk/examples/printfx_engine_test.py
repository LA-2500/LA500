# emulator test of the flash engine's effects (firmware/fxrom) inside Print FX, executed by printfx.py after the set-up part
# of printfx_test.py:  OPEN500_STANDALONE=1 python sdk/examples/printfx.py engine [effect numbers, 0..23]
# HOST (optional environment variable) = the same C built for this computer (firmware/fxrom/host.c): compared sample by sample
import subprocess, tempfile
assert FXROM
WHICH = [int(x) for x in sys.argv[2:]] or range(FX_N)
HOST = os.environ.get('HOST')
low = [1 << 32] * 2; cnt = [0]; step0 = e.step                 # the deepest stacks (its own, the OS task's); its instructions
def step():
    if 0x80000000 <= e.pc < 0x80100000:
        k = e.r[15] < 0x88400000; cnt[0] += 1
        if e.r[15] < low[k]: low[k] = e.r[15]
    step0()
e.step = step
def txt(a, w): return bytes(e.rd(a + i, 1) for i in range(w)).decode('latin-1')
def fld(slot, w): return txt(pgA.addr['strs'][fidp(pgA, slot)] + pgA.dlabels[FXTL] - pgA.addr['dlabels'][FXTL] + (FX_NT // 2) * (w + 1), w)
def title(): return t.label(FXTL, FX_TW)
def wheel(slot, d): e.wr(slot, FX_NT // 2 + d, 1); t.fire(1); assert e.rd(slot, 1) == FX_NT // 2
TAILW = struct.unpack_from('<I', FXB, struct.unpack_from('<I', FXB, 8)[0] - FX_P1)[0] - FX_P1
for fx in WHICH:
    t0 = time.time()
    # a short tail for the emulator: the engine's table in the (emulated) flash
    o = FX_OFF + TAILW + fx * FX_STRUCT + 16; full = struct.unpack_from('<i', e.flash, o)[0]; tail = min(full, 1200)
    f_ = bytearray(e.flash); struct.pack_into('<i', f_, o, tail); e.flash = bytes(f_)
    t.pg = pg; t.open(); pushes(); e.wr(TYPE, X_DLY + 1 + fx, 1); t.doit(); assert pushes() == [(0, 2), (pgA.page, 0)]
    t.pg = pgA; t.open(); t.fire(2)
    first = (title(), fld(FXNI, FX_NW), fld(FXVI, FX_VW))
    names = [first[1]]
    for _ in range(20):                                        # all its values, to the last; then back
        wheel(FXNI, 1); n_ = fld(FXNI, FX_NW)
        if n_ == names[-1]: break
        names.append(n_)
    assert names[-1].strip() == "Output", names
    ster = fld(FXVI, FX_VW); assert ster in (" STER", " MONO")
    for _ in range(6): wheel(FXNI, -4)
    assert fld(FXNI, FX_NW) == names[0], (names, fld(FXNI, FX_NW), [R32(FXU + 4 * i) for i in range(18)])
    t.pad(0, 6); t.fire(2); assert t.label(APADL, 5) == "  A07"
    end0 = list_end(); low[:] = [1 << 32] * 2; cnt[0] = 0; t.doit(); fires = jobs()
    assert t.slot(ST) == ST_PREV and t.label(APADL, 5) == " PREV"
    D1 = R32(MGR + 8); assert D1 == end0
    n = R32(D1 + 0x18); ipf = cnt[0] / (2 * n); own = R32(VA('ring')) + FX_MEM - low[0]; os_ = 0x88400000 - 64 - low[1]; assert own < 4096, own; st_ = ster == " STER"; sd = R32(D1 + 0x1C)
    assert n == t.slot(NOUT) <= len(EQS) + tail and (e.rd(D1 + 0x92, 2), sd) == ((2, n + GUARD) if st_ else (1, 0))
    GL = [s16(e.rd(D1 + 0x100 + 2 * i, 2)) for i in range(n)]; GR = [s16(e.rd(D1 + 0x100 + 2 * sd + 2 * i, 2)) for i in range(n)] if st_ else []
    assert max(map(abs, GL)) > 1000, (n, max(map(abs, GL)), GL[:8], [hex(R32(VA(x))) for x in LOOPV], txt(pgA.dlabels[FXTL], 11))
    same = ""
    if HOST:
        with tempfile.TemporaryDirectory() as d:
            open(d + '/i', 'wb').write(struct.pack('<%dh' % len(EQS), *EQS))
            subprocess.run([HOST, str(fx), d + '/i', str(len(EQS)), str(len(EQS) + tail), d + '/o'], check=True, stdout=subprocess.DEVNULL)
            b_ = open(d + '/o', 'rb').read(); H = list(struct.unpack('<%dh' % (len(b_) // 2), b_))
        assert H == GL + GR, (n, len(H), [(i, x, y) for i, (x, y) in enumerate(zip(GL + GR, H)) if x != y][:4]); same = ", = the PC build"
    # a value changed: the preview is rendered again; DO IT keeps it
    g0 = R32(FXU + FXU_GEN); v0 = fld(FXVI, FX_VW); wheel(FXVI, 1)
    if fld(FXVI, FX_VW) == v0: wheel(FXVI, -1)
    assert R32(FXU + FXU_GEN) != g0 and fld(FXVI, FX_VW) != v0
    for _ in range(DEBOUNCE + 3): t.fire(1)
    assert t.slot(ST) == ST_JOB; jobs(); assert t.slot(ST) == ST_PREV
    D1 = R32(MGR + 8); GL2 = [s16(e.rd(D1 + 0x100 + 2 * i, 2)) for i in range(min(n, t.slot(NOUT)))]
    chg = GL2 != GL[:len(GL2)]
    t.doit(); jobs(); n2 = R32(D1 + 0x18); sz = R32(D1)
    assert t.slot(ST) == ST_IDLE and sz == (0x100 + 2 * (n2 + GUARD) * (2 if st_ else 1) + 3) & ~3 and list_end() == D1 + sz
    for i, c in enumerate(b"EQTEST\0\0\0\0\0\0\0\0\0\0"): e.wr(lay(6, 0) + i, c, 1)       # the pad back for the next one
    e.wr(lay(6, 0) + 0x11, 100, 1); e.wr(lay(6, 0) + 0x13, 127, 1)
    print("  ok %2d %-11s |%s|%s%s|  %d values, %d frames%s, sound %s, stack %d + OS %d B, %d instr/frame, %.0f s" % (
        fx, FX_NAMES[fx], first[0], first[1], first[2], len(names), n, same, "follows the value" if chg else "SAME after the change", own, os_, ipf, time.time() - t0), flush=True)
