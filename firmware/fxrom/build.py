#!/usr/bin/env python3
"""Builds fxrom.bin, Print FX's effects engine that runs from the MPC500's flash (see ctx.h, fxrom.c).
Needs an SH cross compiler: SHCC, SHBIN (folder with ld / objcopy / objdump), SHLIBGCC, or the MPC 2500 OS's toolchain.
fxrom.bin is kept in the repository: building the OS itself does not need the compiler."""
import os, struct, subprocess, sys, tempfile
H = os.path.dirname(os.path.abspath(__file__)); T = os.environ.get('SHTC', os.path.expanduser('~/mpc2500-os/toolchain'))
CC = os.environ.get('SHCC', T + '/shcc'); BIN = os.environ.get('SHBIN', T + '/root/usr/bin/sh4-linux-gnu-')
LIBGCC = os.environ.get('SHLIBGCC', T + '/root/usr/lib/gcc-cross/sh4-linux-gnu/15/libgcc.a')
ENV = dict(os.environ, LD_LIBRARY_PATH=T + '/root/usr/lib/x86_64-linux-gnu')
FXROM_OFF = 0xB8000                              # its place in the OS file (firmware/build_standalone.py)
SRC = ['fxrom.c', 'asrlive.c', 'asrhall.c', 'vinyl.c', 'isolator.c', 'lib.c']
FL = ['-m4-nofpu', '-ml', '-O2', '-ffreestanding', '-nostdlib', '-fno-builtin', '-fno-pic', '-mno-fdpic', '-fwrapv', '-ffixed-r13',
      '-Wall', '-Wextra', '-Wno-array-bounds', '-Wno-volatile-register-var', '-I', H, '-include', os.path.join(H, 'ctx.h')]
def run(*a): subprocess.run(a, check=True, env=ENV)
with tempfile.TemporaryDirectory() as t:
    run(CC, '-m4-nofpu', '-ml', '-c', os.path.join(H, 'header.S'), '-o', t + '/header.o'); objs = [t + '/header.o']
    for s in SRC:
        o = os.path.join(t, s[:-2] + '.o'); run(CC, *FL, *(['-fno-tree-loop-distribute-patterns'] if s == 'lib.c' else []), '-c', os.path.join(H, s), '-o', o); objs.append(o)
    elf = t + '/fx.elf'
    run(BIN + 'ld', '-EL', '-T', H + '/fxrom.ld', '--defsym=FXROM_ADDR=%#x' % (0x80000000 + FXROM_OFF), '--no-warn-mismatch', '--no-warn-rwx-segments', *objs, LIBGCC, '-o', elf)
    run(BIN + 'objcopy', '-O', 'binary', elf, H + '/fxrom.bin')
    dis = subprocess.run([BIN + 'objdump', '-d', elf], capture_output=True, text=True, env=ENV).stdout
    if len(sys.argv) > 1: open(sys.argv[1], 'w').write(dis)
b = open(H + '/fxrom.bin', 'rb').read(); ia = struct.unpack_from('<I', b, 4)[0] - 0x80000000 - FXROM_OFF
print('fxrom.bin: %d bytes; info %s' % (len(b), struct.unpack_from('<8i', b, ia)))
