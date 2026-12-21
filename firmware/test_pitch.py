#!/usr/bin/env python3
"""MPC60 pitching: runs the voice loop of two OS files and checks that ours only repeats or skips samples.
Usage: python test_pitch.py <factory or older MPC500.bin> <new LA500vNN.bin> <folder emu/ of the MPC2500 emulator (sh3.c, dsp.c)>"""
import math, os, struct, subprocess, sys, tempfile
OLD, NEW, EMU = sys.argv[1:4]; HERE = os.path.dirname(os.path.abspath(__file__)); BLOCKS = 200
def main():
    with tempfile.TemporaryDirectory() as t:
        exe = os.path.join(t, 'p')
        subprocess.check_call([*os.environ.get('CC', 'cc').split(), '-O2', '-fno-sanitize=all', '-w', '-I', EMU, '-o', exe, os.path.join(HERE, 'test_pitch.c'), os.path.join(EMU, 'sh3.c'), os.path.join(EMU, 'dsp.c'), '-lm'])
        src = [round(20000 * math.sin(i * 0.37)) for i in range(40000)]; raw = struct.pack('<40000h', *src)
        def run(fw, rate):
            p = subprocess.run([exe, fw, str(rate), str(BLOCKS)], input=raw, capture_output=True); assert p.returncode == 0, p.stderr
            return struct.unpack('<%dh' % (32 * BLOCKS), p.stdout), int(p.stderr)
        for semi in (-24, -12, -5, -1, 0, 1, 7, 12, 24):
            rate = round(4096 * 2 ** (semi / 12)); (a, sa), (b, sb) = run(OLD, rate), run(NEW, rate)
            def err(out, lin):          # largest distance from the ideal, the best of a few constant delays
                def ideal(n):
                    p = n * rate; i, fr = p >> 12, (p & 4095) / 4096
                    return src[i] + (src[i + 1] - src[i]) * fr if lin else src[i]
                return min(max(abs(out[n] - ideal(n + d)) for n in range(64, len(out) - 8)) for d in (-2, -1, 0, 1, 2))
            ol, od, nl, nd = err(a, 1), err(a, 0), err(b, 1), err(b, 0)
            print('%+3d semitones: old - interpolated %.0f, stepped %.0f | new - interpolated %.0f, stepped %.0f | steps %d, %d' % (semi, ol, od, nl, nd, sa, sb))
            assert ol < 8 and nd < 8 and sa == sb
            if rate % 4096 == 0: assert max(abs(x - y) for x, y in zip(a, b)) <= 1
            else: assert od > 500 and nl > 500
    print('OK')
main()
