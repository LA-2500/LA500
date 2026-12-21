#!/usr/bin/env python3
"""Emulator test of the standalone OS against the WAV set it replaces.
Usage: python test_standalone.py <LA MPC500.bin with the loader> <standalone MPC500.bin> <folder with the LA WAVs>
The WAVs: LA v3.1, but PRINTFX.WAV built now with OPEN500_STANDALONE=1 (the one with the effects in flash)."""
import glob, os, struct, sys, zlib
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__)); SDK = os.path.join(HERE, '..', 'sdk')
sys.path[:0] = [os.path.join(SDK, 'examples'), SDK]
LA, STD, WAVS = sys.argv[1:4]
os.environ['OPEN500_FIRMWARE'] = LA
import hub, validate
from validate import Harness
from mpcmod import EVQ, SCRATCH
from build_standalone import FXROM_OFF, TEXT_OFF, OS_EDITS, VERSION_TEXT      # after hub: hub is the normal build here
from tc3000 import NR_SITES
MAIN = hub.SL_MAINPG; KEYS = 0x881C0640

def boot(fw, dirty=False, limit=None):
    h = Harness(fw, limit=limit); e = h.emu; img = open(fw, 'rb').read(); h.scratch_mirror = False
    orig = validate.HOOKS[h.hook][1]
    for src, end, dst in ((0xA0010900, 0xA006CB52, 0x884A525C), (0xA006CB54, 0xA0072D30, 0x885014B0)):   # Akai code and constants
        buf, off = e._region(dst); n = end - src; buf[off:off + n] = img[src - 0xA0000000:end - 0xA0000000]
    e.wr(orig, 0x000B, 2); e.wr(orig + 2, 0x0009, 2)
    h.setup_other()
    if dirty: h.fill_scratch(n=0x3000)
    return h

def page(h, p): h.ram_w32(EVQ + 0x68, p)

def slots(h):
    L = h.hub_lay(); out = []
    for k in range(16):
        if h.ram_r32(L.INST(k)):
            nm = b''.join(struct.pack('<I', h.ram_r32(L.NAME(k) + 4 * i)) for i in (0, 1)).decode()
            out.append((nm, h.ram_r32(L.INST(k)), h.ram_r32(L.BASE(k)), h.ram_r32(L.SCR(k)), h.ram_r32(L.LEN(k)), h.ram_r32(L.SUMC(k)), h.ram_r32(L.PAGE(k))))
    return out

def keys(h, v): h.ram_w32(KEYS, v)
def msg(h): L = h.hub_lay(); return h.ram_r32(L.SHOW), h.ram_r32(L.MSGKIND)

b = open(STD, 'rb').read(); n = struct.unpack_from('<I', b, 0x1000C)[0]; t = bytearray(b[0x10000:]); t[0x10:0x14] = bytes(4)
assert n == len(t) and zlib.crc32(bytes(t)) & 0xffffffff == struct.unpack_from('<I', b, 0x10010)[0], 'header'
pages = (len(b) - 0x10000 + 511) >> 9; assert pages <= 0x700 - 1, pages
la = open(LA, 'rb').read(); d = [i for i in range(len(la)) if la[i] != b[i]]
assert all(0x1000C <= i < 0x10014 or 0x103EC <= i < 0x10900 or any(o <= i < o + len(n) for o, _, n in OS_EDITS) for i in d), 'Akai code changed'
assert b[FXROM_OFF:].startswith(open(os.path.join(HERE, 'fxrom', 'fxrom.bin'), 'rb').read()), 'effects'
assert b[TEXT_OFF:FXROM_OFF].rstrip(b'\0') == VERSION_TEXT.encode(), 'version text'
print('file: header, CRC, size (%d pages) OK; Akai code untouched but for OS_EDITS' % pages)

wavs = sorted(glob.glob(os.path.join(WAVS, '*.WAV')))
def wavset(h):
    for w in wavs:
        if os.path.basename(w) != 'LA.WAV': h.load_wav(w)
a = boot(LA); page(a, MAIN); a.fire(2); a.load_wav(os.path.join(WAVS, 'LA.WAV')); a.fire(3); wavset(a); a.fire(3)
ref = slots(a); assert len(ref) == 13, [r[0] for r in ref]
menu = a.other_menu()

for dirty in (False, True):
    s = boot(STD, dirty); e = s.emu; e.wlog.clear()
    page(s, 0); s.fire(5); assert slots(s) == [] and s.lcd_text() == ''
    page(s, MAIN); steps = s.fire(1)[0]; s.fire(300)
    assert slots(s) == ref, '\n'.join('%s\n%s' % z for z in zip(ref, slots(s)) if z[0] != z[1])
    for ad_, _, new in NR_SITES: assert [e.rd(ad_ + 2 * i, 2) for i in range(len(new))] == new, 'TC 3000: OS patch at %#x' % ad_
    assert s.other_menu() == menu; assert s.ram_r32(s.MGR) == s.LIST_HEAD and s.list_end() == s.LIST_HEAD
    txt = s.lcd_text(); assert 'LOADED' not in txt and 'OPEN' not in txt, txt
    print('power-on (RAM %s): 13 add-ons, same addresses, code and OTHER menu as with the WAVs; silent; install fire = %d steps' % ('dirty' if dirty else 'zero', steps))

# quick off/on: the black box marker survived in RAM and the splash flag is not 0 -> the tools must still run on every page
s = boot(STD); L = s.hub_lay(); s.ram_w32(L.BB_MAGIC, hub.BB_MAGIC_V); s.ram_w32(L.SPL_ON, 1); s.ram_w32(L.HMAGIC, hub.HM_MAGIC_V); s.ram_w32(L.HBASE(3), 0x12345678)
page(s, 0); s.fire(5); page(s, MAIN); s.fire(300); assert slots(s) == ref and s.ram_r32(L.BOOTED) == 1 and s.ram_r32(L.SPL_ON) == 0
print('power-on with left-over RAM markers: 13 add-ons, awake on every page')

# samples added, project change (list emptied)
k = s.load_window(); s.fire(3); assert slots(s) == ref
s.remove_sample(k); s.fire(3); assert slots(s) == ref; print('sample loaded / list emptied: add-ons stay')
# old LA set in a project: ignored, also with another code (sum) under the same name
s.load_wav(os.path.join(WAVS, 'LA.WAV')); wavset(s); s.fire(5); assert slots(s) == ref and s.ram_r32(s.B() + 0x20) == 1
p = s.load_wav(os.path.join(WAVS, 'ZONE.WAV')); s.ram_w32(p + 0x10C, 0x12345); s.fire(5); assert slots(s) == ref and msg(s)[0] == 0, msg(s)
print('old LA WAVs (same and different version) in the sample list: ignored')
while s.list_end() > s.LIST_HEAD: s.remove_sample(s.LIST_HEAD)
s.fire(2); assert slots(s) == ref
# a third-party add-on still loads and leaves
q = s.load_wav(os.path.join(HERE, '..', 'docs', 'addons', 'SCALEPAD.WAV')); s.fire(3); r = slots(s)
third = len(r) == 14
assert r[:13] == ref and (third or msg(s)[1] == 2), (r[13:], msg(s)); print('third-party SCALEPAD.WAV:', 'installed' if third else 'NO FREE SLOT message (memory full)')
s.remove_sample(q); s.fire(3); assert slots(s) == ref
# SHIFT+ERASE
s.fire(600); s.lcd_text(); keys(s, 0); s.fire(2); keys(s, 2); s.fire(1); keys(s, 0x4000002); s.fire(1)
print('SHIFT+ERASE: state %d' % s.ram_r32(s.B() + 0x20)); keys(s, 0); s.fire(60); assert slots(s) == ref
t_ = s.lcd_text(); assert 'LA OS RELOADED' in t_, t_; print('SHIFT+ERASE: reinstalled from flash, message shown')
# RAM limit of a machine with more memory
x = boot(STD, limit=0x89000000 + validate.RESERVE) if hasattr(validate, 'RESERVE') else None
if x: page(x, MAIN); x.fire(6); assert len(slots(x)) == 13; print('other sample memory limit: 13 add-ons')
print('OK')
