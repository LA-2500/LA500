#!/usr/bin/env python3
"""Builds the standalone Open500 LA OS for the MPC500: Akai OS 1.31 + loader + HUB + the LA add-ons in one OS file.

Usage: python build_standalone.py <current LA MPC500.bin (with the loader)> <output folder or .bin>

After the Akai image (file offset 0x7DAAC) comes a list of blocks laid out like sample blocks (+0 size, +4 name16,
+0x18 frames, WAV data at +0x100; size 0 = end): the HUB first, then the add-ons. The loader takes the HUB from there
at power-on and the HUB installs the add-ons from there: no WAVs to LOAD. Then the version text and, at 0xB8000, the
Print FX effects (fxrom/fxrom.bin). Akai's own code changes in four places only (OS_EDITS: Version screen, MPC60 pitching). The header size and CRC cover the whole file.
The output contains Akai code: never commit or share it (share the patcher page made by build_patcher.py).
"""
import os, struct, sys, tempfile, zlib
HERE = os.path.dirname(os.path.abspath(__file__)); SDK = os.path.join(HERE, '..', 'sdk')
os.environ['OPEN500_STANDALONE'] = '1'; sys.dont_write_bytecode = True
sys.path[:0] = [os.path.join(SDK, 'examples'), SDK]
import importlib, hub
VERSION = '3.6'                                       # the one place for it: OTHER > Version, LA500v36.bin, the patcher page
VERSION_TEXT, BIN_NAME = 'LA500 v' + VERSION, 'LA500v%s.bin' % VERSION.replace('.', '')
FXROM_OFF, TEXT_OFF = 0xB8000, 0xB7FF0                # printfx.py calls the effects at this address; the text ends just before it
# OTHER > Version: (file offset, Akai's bytes, ours): the text's address; the field, 5 -> 10 letters wide; its blank text, 9 -> 10
OS_EDITS = [(0x5D5BC, struct.pack('<I', 0x88506DE4), struct.pack('<I', 0xA0000000 + TEXT_OFF)),
                 (0x76EA2, b'\x54\x02', b'\xa4\x02'), (0x720A1, b'\0', b' '),
# MPC60 pitching: the voice loop (runs at 0xA5008B80) reads the current sample again instead of the next one, movs.w @r2+,y0 ->
# movs.w @-r2,y0: no interpolation when a pad is tuned. Same change as in LA2500; test: test_pitch.py
             (0x7A634, b'\xa8\xf6', b'\xa0\xf6')]
OS_HDR, CRC_OFF, OLD_END, FILE_MAX = 0x10000, 0x10010, 0x7DAAC, 0xE0000     # bootloader: at most 0x700 pages of 512 bytes
ADDONS = [('levels25', 'pg', '25LEVELS'), ('audio_track', 'pg', 'AUDTRACK'), ('master', 'pg', 'MASTER'), ('padfx', 'pg', 'PADFX'),
          ('printfx', 'pg', 'PRINTFX'), ('program', 'pg', 'PROGRAM'), ('s500_combo', 'host', 'S500'), ('seqedit', 'pg', 'SEQEDIT'),
          ('song', 'pg', 'SONG'), ('tc3000', 'pg', 'TC3000'), ('track', 'pg', 'TRACK'), ('trim', 'pg', 'TRIM'), ('zone', 'pg', 'ZONE')]

def patch_loader(b):
    def put(addr, old, new):
        o = addr - 0xA0000000; old = b''.join(struct.pack('<H', w) for w in old); new = b''.join(struct.pack('<H', w) for w in new)
        assert len(old) == len(new) and b[o:o + len(old)] == old, 'loader is not v10 at %#x: %s' % (addr, b[o:o + len(old)].hex())
        b[o:o + len(new)] = new
    r = hub.ROM_LIST
    # search for the HUB -> always the block in flash: mov.l @(pc),r11; rts; nop; .long ROM_LIST
    put(0xA00106C6, [0x4F22, 0xD17C, 0x5A11, 0x3BA2, 0x890B], [0xDB01, 0x000B, 0x0009, r & 0xFFFF, r >> 16])
    # sample list changed while the HUB is running: do not reload it (0xA0010572 = bra to the normal path)
    put(0xA0010550, [0x8B03], [0x8B0F])
    # HUB installed: straight to the exit, no "LOADED hub": mov #1,r0; mov.l r0,@(32,r14); bra 0xA001067E; nop
    put(0xA001066A, [0xE001, 0x61E3, 0x7120, 0x2102], [0xE001, 0x1E08, 0xA006, 0x0009])

def block(wav):
    w = open(wav, 'rb').read(); i = w.index(b'data'); n = struct.unpack('<I', w[i + 4:i + 8])[0]; pcm = w[i + 8:i + 8 + n]
    n = 48 + struct.unpack('<I', pcm[8:12])[0]                              # header + body: the WAV's padding is not needed
    assert n <= len(pcm); pcm = pcm[:n] + bytes(-n % 4)
    name = os.path.splitext(os.path.basename(wav))[0].encode().ljust(16, b'\0')
    return (struct.pack('<I', 0x100 + len(pcm)) + name + bytes(4) + struct.pack('<I', len(pcm) // 2)).ljust(0x100, b'\0') + pcm

def build(src, out):
    b = bytearray(open(src, 'rb').read())
    assert len(b) == OLD_END and struct.unpack_from('<I', b, OS_HDR + 0xC)[0] == OLD_END - OS_HDR
    assert hub.ROM_LIST == 0xA0000000 + OLD_END
    patch_loader(b)
    with tempfile.TemporaryDirectory() as t:
        p = os.path.join(t, 'LA.WAV'); hub.hub.build_wav(p, hub=True); b += block(p)
        for mod, obj, name in ADDONS:
            p = os.path.join(t, name + '.WAV'); getattr(importlib.import_module(mod), obj).build_wav(p); b += block(p)
    b += bytes(4)
    assert len(b) <= TEXT_OFF, 'the add-ons reach the effects: %#x' % len(b)
    text = VERSION_TEXT.encode() + b'\0'
    assert len(VERSION_TEXT) <= 10 and len(text) <= FXROM_OFF - TEXT_OFF
    b = b.ljust(TEXT_OFF, b'\0') + text.ljust(FXROM_OFF - TEXT_OFF, b'\0') + open(os.path.join(HERE, 'fxrom', 'fxrom.bin'), 'rb').read()
    b += bytes(-len(b) % 4)
    for o, old, new in OS_EDITS:
        assert b[o:o + len(old)] == old, 'not OS 1.31 at %#x' % o
        b[o:o + len(new)] = new
    assert len(b) <= FILE_MAX, 'too big for the flash: %d' % len(b)
    struct.pack_into('<I', b, OS_HDR + 0xC, len(b) - OS_HDR); b[CRC_OFF:CRC_OFF + 4] = bytes(4)
    struct.pack_into('<I', b, CRC_OFF, zlib.crc32(bytes(b[OS_HDR:])) & 0xffffffff)
    if os.path.isdir(out): out = os.path.join(out, BIN_NAME)
    open(out, 'wb').write(b)
    print('%s: %d bytes, %d added, %d still free in flash' % (out, len(b), len(b) - OLD_END, FILE_MAX - len(b)))

if __name__ == '__main__':
    if len(sys.argv) != 3: sys.exit(__doc__)
    build(*sys.argv[1:])
