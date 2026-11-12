#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Run a firmware package in the fm1-emu bench: audio, the panel, RAM. Usage: emu.py PKG ELF NAME KEYS MS VAR...
import os, struct, subprocess, sys
import numpy as np
from PIL import Image
pkg, elf, name, keys, ms = sys.argv[1:6]
T = os.environ.get("EMU_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "emu")); os.makedirs(T, exist_ok=True)
L = '/home/combust/mvave/fm1/refs/fm1-emu/target/release/fm1-live'
nm = os.path.expanduser('~/.jieli/toolchain/pi32v2/bin/nm')
sy = {}
for l in subprocess.run([nm, '-n', elf], capture_output=True, text=True).stdout.splitlines():
    p = l.split()
    if len(p) == 3: sy.setdefault(p[2], int(p[0], 16))
e = dict(os.environ, FM1_BENCH_KEYS=keys, FM1_BENCH_WAV=f'{T}/{name}.raw', FM1_BENCH_PANEL=f'{T}/{name}.ppm', FM1_WARMUP_MS='0', FM1_DUMPRAM=f'{T}/{name}.ram', FM1_STRICT='1')
r = subprocess.run([L, '--fwsc', pkg, '--mhz', '360', '--bench', ms], env=e, capture_output=True, text=True, timeout=570)
x = np.fromfile(f'{T}/{name}.raw', dtype='<i2').reshape(-1, 2) / 32768.0
b = open(f'{T}/{name}.ram', 'rb').read(); base = 0x01C00000
u = lambda s: struct.unpack('<I', b[sy[s] - base:sy[s] - base + 4])[0]
cr = struct.unpack('<4I', b[0x01C7C000 - base:0x01C7C000 + 16 - base])
print(f'{name}: exit {r.returncode}, audio {len(x)/44100:.2f} s, peak {abs(x).max():.3f}, full-scale samples {int((abs(x) >= 0.4999).sum())}, '
      f'worst block {u("load_most")*100/(256*544):.1f}% of deadline, longest phrase build {u("build_most")/24000:.1f} ms, crash {"YES" if cr[0] == 0x43525348 else "no"}')
for v in sys.argv[6:]: print(f'  {v} = {u(v)}')
Image.open(f'{T}/{name}.ppm').crop((370, 40, 850, 520)).save(f'{T}/{name}.png')
