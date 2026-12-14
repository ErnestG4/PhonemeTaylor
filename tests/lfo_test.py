#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# The STYLE LFO over time: a run held 16 bars, 40 seeds, vowels carried and stacked pairs by bar (they should swell and fade with the
# LFO). Usage: lfo_test.py SCAT_HOST "POS,DEPTH,RATE"   (PT_STYLE), e.g. "1,20,8"
import os, re, subprocess, sys, collections
host = sys.argv[1]; style = sys.argv[2]
blk = collections.defaultdict(lambda: [0, 0, 0])   # per bar: vowels carried, stacked pairs, syllables
for seed in range(1, 41):
    out = subprocess.run([host, "keys", "/dev/null", "0", str(seed), "20", "53", str(16 * 2608), "300"], capture_output=True, text=True,
                         env=dict(os.environ, PT_SPLIT="53", PT_STYLE=style)).stderr
    ev = re.findall(r"@(\d+)\.(\d+) (~|\^|=)?\S+?\((\d+)\.", out)
    for (b0, s0, k0, r0), (b1, s1, k1, r1) in zip(ev, ev[1:]):
        b = int(b1)
        blk[b][2] += 1
        blk[b][0] += k1 == "^"
        blk[b][1] += k0 == "~" and k1 == "~" and r0 == r1
print("  bar:              " + " ".join(f"{b:5d}" for b in range(16)))
print("  vowels carried %: " + " ".join(f"{100 * blk[b][0] / max(1, blk[b][2]):5.1f}" for b in range(16)))
print("  stacked pairs %:  " + " ".join(f"{100 * blk[b][1] / max(1, blk[b][2]):5.1f}" for b in range(16)))
