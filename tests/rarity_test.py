#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""RARITY: a run held 16 bars, 20 seeds, at RARITY 0, 10 and 20: where the sung syllables sit in the voice's frequency order (the kit is in
corpus order, 0 the commonest), how many distinct ones, and rhymes a bar (rarity shouldn't cost the rhymes).

Usage: [PT_VOCAB=N] rarity_test.py SCAT_HOST LANGUAGE"""
import os
import re
import subprocess
import sys

import numpy as np

host, lang = sys.argv[1], sys.argv[2]
for rare in (0, 10, 20):
    idx, rh, bars = [], 0, 0
    for seed in range(1, 21):
        out = subprocess.run([host, "keys", "/dev/null", lang, str(seed), "20", "53", str(16 * 2608), "300"], capture_output=True, text=True,
                             env=dict(os.environ, PT_SPLIT="53", PT_INDEX="1", PT_RARITY=str(rare))).stderr
        ev = re.findall(r"@(\d+)\.\d+ (~|\^|=)?\(\d+\.\d+\) #(\d+)", out)
        ev = [e for e in ev if int(e[0]) < 16]
        idx += [int(e[2]) for e in ev]; rh += sum(e[1] == "~" for e in ev); bars += 16
    a = np.array(idx)
    print(f"  RARITY {rare:2}: median place in the frequency order {int(np.median(a)):4d}, from the 100 commonest {100 * (a < 100).mean():4.1f}%,"
          f" {len(set(idx))} distinct syllables, {rh / bars:.2f} rhymes a bar")
