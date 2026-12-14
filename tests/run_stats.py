#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPLIT: one run key held for 16 bars, 30 seeds: syllables a bar, rhymes a bar and where in the bar, runs of one rime.
# Usage: [PT_VOCAB=N] [PT_STYLE=POS,DEPTH,RATE] run_stats.py SCAT_HOST LANGUAGE [POETRY]   (the host renderer; PT_SPLIT=53 is set here; PT_VOCAB: the words, default 0)
# The run held for 16 bars, many seeds: syllables a bar, where in the bar rhymes land, how many a bar, longest run of one rime.
import os, re, subprocess, sys, collections, itertools
host, lang = sys.argv[1], sys.argv[2]
pos = collections.Counter(); kinds = collections.Counter(); bars = 0; syl = 0; runs = collections.Counter(); lines = 0
for seed in range(1, 31):
    out = subprocess.run([host, "keys", "/dev/null", lang, str(seed), sys.argv[3] if len(sys.argv) > 3 else "20", "50", "41740", "300"], capture_output=True, text=True,
                         env=dict(os.environ, PT_SPLIT="53", PT_VOCAB=os.environ.get("PT_VOCAB", "0"))).stderr
    ev = re.findall(r"@(\d+)\.(\d+) (~|\^|=)?\S+?\((\d+)\.", out)
    ev = [(int(b), int(s), k, r) for b, s, k, r in ev if int(b) < 16]
    bars += 16; syl += len(ev)
    for b, s, k, r in ev:
        kinds[k or "flow"] += 1
        if k == "~": pos[s] += 1
    rh = [r for b, s, k, r in ev if k == "~"]
    for (b0, s0, k0, r0), (b1, s1, k1, r1) in zip(ev, ev[1:]):   # stacked: two rhymes back to back on one rime
        kinds["stack"] += k0 == "~" and k1 == "~" and r0 == r1
    for r, g in itertools.groupby(rh): runs[len(list(g))] += 1
print(f"  {syl / bars:.1f} syllables a bar; rhymes {kinds['~'] / bars:.2f} a bar, vowels carried {kinds['^'] / bars:.2f} a bar, stacked pairs {kinds['stack'] / bars:.2f} a bar")
print("  rhymes by sixteenth in the bar:", " ".join(f"{s}:{pos[s]}" for s in range(16)))
print("  runs of one rime:", ", ".join(f"{k}:{v}" for k, v in sorted(runs.items())))
