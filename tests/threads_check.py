#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Rhyme threads, generated against real: SPLIT's run held for many bars on a voice, every sung syllable labelled from the kit (its rime,
vowel, last consonant, onset, consonants, and whether it's stressed), then measured exactly as tools/rhymethreads.py measures a rapper's
acapellas, against the same syllables shuffled. Compare with that tool's numbers for the rapper whose style is set.

Usage: [PT_STYLE=POS] [PT_VOCAB=N] threads_check.py SCAT_HOST LANGUAGE KIT.json [POETRY] [SEEDS] [BARS]
  KIT.json: scatkit.py's JSON for the voice (its syllables' names are their phones). Needs the voice tools beside it (../../../tools).
"""
import os
import re
import subprocess
import sys

import numpy as np

TOOLS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "tools")
sys.path.insert(0, TOOLS)
import rhymethreads as R          # noqa: E402
from scatkit import sound_features   # noqa: E402

host, lang, kit_path = sys.argv[1], sys.argv[2], sys.argv[3]
poetry = sys.argv[4] if len(sys.argv) > 4 else "20"
seeds = int(sys.argv[5]) if len(sys.argv) > 5 else 20
bars = int(sys.argv[6]) if len(sys.argv) > 6 else 32
import json   # noqa: E402
kit = json.load(open(kit_path))["syl"]


def weak(t):
    n = [(t >> (4 * i)) & 15 for i in range(5)]
    top = max(n[:4])
    return (n[1] > n[0] and not n[2] and not n[3] and not n[4]) or (n[4] and n[4] >= top)


lab = []
for s in kit:
    base = s["name"]
    rime = sound_features(base, "en")[3]
    ph = base.split(".")
    onset = ph[0] if ph[0] not in R.VOWELS else ""
    fin = rime.split(".")
    lab.append((rime, fin[0], fin[-1] if len(fin) > 1 else "", onset, tuple(sorted(p for p in ph if p not in R.VOWELS)), weak(s["tones"])))

tracks = {}
rh = 0
for seed in range(1, seeds + 1):
    out = subprocess.run([host, "keys", "/dev/null", lang, str(seed), poetry, "53", str(bars * 2608), "300"], capture_output=True, text=True,
                         env=dict(os.environ, PT_SPLIT="53", PT_INDEX="1")).stderr
    ev = re.findall(r"@\d+\.(\d+) (~|\^|=)?\(\d+\.\d+\) #(\d+)", out)
    seq, wraps, prev = [], 0, None
    for st, how, idx in ev:
        st = int(st)
        if prev is not None and st < prev:
            wraps += 16
        prev = st
        rh += how == "~"
        r, v, last, on, cons, w = lab[int(idx)]
        if not w:
            seq.append((wraps + st, r, v, last, int(idx), on, cons))
    tracks[seed] = seq
rng = np.random.default_rng(1)
m, cv, shapes, gapc, order = R.measure(R.windows_of(tracks))
real = R.summary(m, cv, order)
base = [R.summary(*[x for i, x in enumerate(R.measure(R.windows_of(R.shuffled(tracks, rng)))) if i in (0, 1, 4)]) for _ in range(40)]
mean = {k: float(np.mean([b[k] for b in base if b[k] is not None])) for k in real if real[k] is not None}
n, v, r, c = R.lag_profile(tracks)
bn = np.zeros_like(n); bv = np.zeros_like(n); br = np.zeros_like(n); bc = np.zeros_like(n)
for _ in range(20):
    a, b, cc, d = R.lag_profile(R.shuffled(tracks, rng)); bn += a; bv += b; br += cc; bc += d
lift = lambda x, bx: [float((x[g] / max(n[g], 1)) / max(bx[g] / max(bn[g], 1), 1e-9)) for g in range(1, len(n))]
print(f"  {m['windows']} two-bar windows, {real['stressed_per_window']:.1f} stressed syllables each, rhymes marked {rh / (seeds * bars):.2f} a bar")
for k in ("threads_rime", "share_in_rime", "vowel_repeats", "consonant_repeats", "evenness_cv", "abab", "aabb", "abba"):
    print(f"  {k:18s} {real[k]:6.3f}   shuffled {mean[k]:6.3f}")
print("  rime by gap 1..16:  " + " ".join(f"{x:.2f}" for x in lift(r, br)))
print("  vowel by gap 1..16: " + " ".join(f"{x:.2f}" for x in lift(v, bv)))
