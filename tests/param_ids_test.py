#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Phreak's stable parameter ids (firmware/src/param_ids.h) against the frozen list (tests/param_ids_frozen.txt):
every P_* parameter of core.h has exactly one id, no id is used twice (retired ones included), every id is 0..255,
engine parameters (P_E0..) are 192..223, and every frozen line still holds (an id never changes, never returns for
another parameter). A new parameter: add it to param_ids.h, then append its line to the frozen list."""
import re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
core = (ROOT / "firmware/src/core.h").read_text()
ids_h = (ROOT / "firmware/src/param_ids.h").read_text()
frozen_lines = (ROOT / "tests/param_ids_frozen.txt").read_text().splitlines()
bad = []

a = core.index("    P_LEVEL,"); b = core.index("P_COUNT", a)
enum = re.findall(r"\bP_[A-Z0-9_]+\b", re.sub(r"/\*.*?\*/", "", core[a:b], flags=re.S))
active = {n: int(i) for n, i in re.findall(r"X\((P_[A-Z0-9_]+),\s*(\d+)\)", ids_h.split("#define PARAM_RETIRED")[0])}
retired = {n: int(i) for n, i in re.findall(r"X\((P_[A-Z0-9_]+),\s*(\d+)\)", ids_h.split("#define PARAM_RETIRED")[1])}

for n in enum:
    if n not in active:
        bad.append(f"{n}: no stable id in param_ids.h")
for n in active:
    if n not in enum:
        bad.append(f"{n}: in param_ids.h but not a parameter of core.h (gone? move it to PARAM_RETIRED)")
every = list(active.items()) + list(retired.items())
seen = {}
for n, i in every:
    if not 0 <= i <= 255:
        bad.append(f"{n}: id {i} outside 0..255")
    if i in seen:
        bad.append(f"id {i}: {seen[i]} and {n}")
    seen[i] = n
for n, i in active.items():
    if re.fullmatch(r"P_E\d+", n) and not 192 <= i <= 223:
        bad.append(f"{n}: an engine parameter outside 192..223")
both = dict(every)
for ln in frozen_lines:
    if not ln.strip() or ln.startswith("#"):
        continue
    i, n = ln.split()
    if both.get(n) != int(i):
        bad.append(f"frozen '{ln}': param_ids.h has {n} at {both.get(n)} (an id never changes)")
frozen = {ln.split()[1] for ln in frozen_lines if ln.strip() and not ln.startswith("#")}
for n in both:
    if n not in frozen:
        bad.append(f"{n}: not in tests/param_ids_frozen.txt (append '{both[n]} {n}')")
for m in bad:
    print("param ids: FAIL", m)
print(f"param ids: {len(active)} parameters, {len(retired)} retired, {len(frozen)} frozen: {'FAIL' if bad else 'ok'}")
sys.exit(1 if bad else 0)
