#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# KEYS: how long one rhyme sound runs before moving on. Usage: keys_rime_runs.py SCAT_HOST LANGUAGE
# How long a rhyme sound runs: over many seeds, the lengths of runs of consecutive rhymes (~) on one rime, in the keys test's lines.
import os, re, subprocess, sys, collections
host, lang = sys.argv[1], sys.argv[2]
line = ";".join(["45"] * 6) + ";45/532"; presses = ";".join([line] * 12)
runs = collections.Counter(); rhymes = 0; total = 0
for seed in range(1, 41):
    out = subprocess.run([host, "keys", "/dev/null", lang, str(seed), "20", presses, "120", "206"], capture_output=True, text=True, env=dict(os.environ, PT_VOCAB="0")).stderr.split("\npeak")[0]
    rh = [m.group(1) for m in re.finditer(r"~\S+?\((\d+)\.", out)]
    total += len(re.findall(r"\S+\(\d+\.\d+\)", out)); rhymes += len(rh)
    for r, g in __import__("itertools").groupby(rh): runs[len(list(g))] += 1
print(f"  rhymes {100*rhymes/total:.0f}% of presses; runs of one rime: " + ", ".join(f"{k}: {v}" for k, v in sorted(runs.items())))
