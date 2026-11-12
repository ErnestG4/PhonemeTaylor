#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""MIDI clock in the emulator: an external clock into the TRS jack from 1 s, START at 3 s (the next pulse is the downbeat), STOP later,
the clock gone after that. Reads back the lock: sixteenths synced and the worst error after the first 16 (frames at 44.1 kHz), and the
tempo read. Results before (2026-11-08): 100 BPM worst 11 frames (0.25 ms); 123.7 BPM 36 frames (0.8 ms).

Usage: clock_test.py PACKAGE.fwsc APP.elf [BPM]
"""
import os
import subprocess
import sys

pkg, elf = sys.argv[1], sys.argv[2]
bpm = float(sys.argv[3]) if len(sys.argv) > 3 else 100.0
per = 60000.0 / bpm / 24
ev = ["200:pot:1023,800:EDIT,900:EDIT^,1200:EDIT,1300:EDIT^,1400:e4:+10,1500:e5:+3"]
t = 1000.0
while t < 9000:
    ev.append(f"{int(round(t))}:mF8")
    t += per
ev += ["2999:mFA", "7500:mFC"]
bench = os.path.join(os.path.dirname(os.path.abspath(__file__)), "emu_bench.py")
subprocess.run([sys.executable, "-I", bench, pkg, elf, f"clock_{bpm:g}", ",".join(ev), "10000", "sync_n", "sync_err_most", "clk_bpm10"], check=True)
