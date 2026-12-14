#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# SPLIT controls on the host: a run key held with each control (DOUBLE, LAY BACK, SCAT, a vowel held), 10 seeds of 4 bars: syllables
# a bar, rhymes a bar, commonest vowel groups. Usage: controls_test.py SCAT_HOST LANGUAGE
# SPLIT's controls on the host (PT_SPLIT=53: run 53.., BREATH 54, LAND 56, DOUBLE 58, LAY BACK 61, SCAT 63, AH 66 EE 68 OO 70 OH 73 AY 75
# EYE 78, taps 67..79 white). Each case: a press (or chord) held 4 bars, 10 seeds: syllables a bar, rhymes, and the vowels sung.
import os, re, subprocess, sys, collections
host, lang = sys.argv[1], sys.argv[2]
bar = 2608
cases = [("run", "53"), ("run + DOUBLE", "53,58"), ("run + LAY BACK", "53,61"), ("run + SCAT", "53,63"), ("run + OO held", "70,53"),
         ("run + EYE held", "78,53")]
for name, notes in cases:
    n = rh = 0; fams = collections.Counter(); onsets = collections.Counter(); scat = 0
    for seed in range(1, 11):
        out = subprocess.run([host, "keys", "/dev/null", lang, str(seed), "20", notes, str(4 * bar), "300"], capture_output=True, text=True,
                             env=dict(os.environ, PT_SPLIT="53")).stderr
        ev = re.findall(r"@(\d+)\.(\d+) (~|\^|=)?(\S+?)\((\d+)\.(\d+)\)", out)
        ev = [e for e in ev if int(e[0]) < 4]
        n += len(ev); rh += sum(e[2] == "~" for e in ev)
        for e in ev: fams[int(e[5]) >> 3] += 1
    top = ", ".join(f"{k}:{v}" for k, v in fams.most_common(3))
    print(f"  {name:16s} {n / 40:5.1f} syllables a bar, rhymes {rh / 40:4.1f} a bar; commonest vowel groups (of 15) {top}")
