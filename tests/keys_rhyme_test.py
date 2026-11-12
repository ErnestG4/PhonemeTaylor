#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""KEYS' press-time rhymes: lines of seven presses on eighth notes, a breath after each (one line a bar at 92 BPM), many seeds. For each
press in a line, how often it rhymed (~), carried a vowel on (^) or flowed: rhymes should land where the words' rhyme timing favours,
counted from the last line's end (press 7 of the line before, 4 sixteenths before this line starts).

Usage: keys_rhyme_test.py SCAT_HOST LANGUAGE VOCAB POETRY [SEEDS]
"""
import os
import re
import subprocess
import sys

host, lang, vocab, poetry = sys.argv[1:5]
seeds = int(sys.argv[5]) if len(sys.argv) > 5 else 40
line = ";".join(["45"] * 6) + ";45/532"          # 120 ms held, 206 ms gaps (an eighth at 92 BPM), and a breath after the 7th
presses = ";".join([line] * 6)
counts = [[0, 0, 0] for _ in range(7)]
lines = 0
for seed in range(1, seeds + 1):
    out = subprocess.run([host, "keys", "/dev/null", lang, str(seed), poetry, presses, "120", "206"], capture_output=True, text=True,
                         env=dict(os.environ, PT_VOCAB=vocab)).stderr
    body = out.split("\npeak")[0]
    for i, ln in enumerate(body.split(" | ")[1:6]):  # (lines 2 to 6: the first has nothing to answer)
        sy = ln.split()
        if len(sy) != 7:
            continue
        lines += 1
        for j, x in enumerate(sy):
            counts[j][0 if x.startswith("~") else 1 if x.startswith("^") else 2] += 1
    if seed == 1:
        print("  seed 1:", body.strip()[:260])
print(f"  {lines} lines; per press (sixteenths after the last line's end): rhyme / vowel carried / flow")
for j, (r, v, f) in enumerate(counts):
    n = max(1, r + v + f)
    print(f"    press {j + 1} ({4 + 2 * j:2}): {100 * r / n:4.0f}%  {100 * v / n:4.0f}%  {100 * f / n:4.0f}%")
