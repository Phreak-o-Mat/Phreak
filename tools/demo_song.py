#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""(Phreak 2) the power-on song: one project of a complete backup (web editor, Projects > Save backup) as
firmware/src/demo_song.h, which demo.c loads at the first start.
  tools/demo_song.py BACKUP.json SLOT [OUT]     SLOT: A..H, or CUR (the music that was playing)"""
import base64, json, sys, zlib

IDS = {"CUR": 0, **{c: 2 + i for i, c in enumerate("ABCD")}, **{c: 10 + i for i, c in enumerate("EFGH")}}

def main():
    if len(sys.argv) < 3 or sys.argv[2].upper() not in IDS:
        sys.exit(__doc__)
    arc = json.load(open(sys.argv[1]))
    want = IDS[sys.argv[2].upper()]
    obj = next((o for o in arc["objects"] if o["id"] == want), None)
    if not obj or not obj["size"]:
        sys.exit(f"slot {sys.argv[2]}: empty")
    raw = base64.b64decode(obj["data"])
    if len(raw) != obj["size"] or raw[:4] != b"PHR1":
        sys.exit("not a Phreak project (PHR1)")
    out = sys.argv[3] if len(sys.argv) > 3 else "firmware/src/demo_song.h"
    rows = [", ".join(f"{b}" for b in raw[i:i + 24]) for i in range(0, len(raw), 24)]
    with open(out, "w") as f:
        f.write("/* SPDX-License-Identifier: GPL-3.0-or-later */\n"
                f"/* (Phreak 2) the power-on song: tools/demo_song.py, slot {sys.argv[2].upper()} of a backup made with "
                f"{arc.get('firmware', '?')} ({len(raw)} bytes, crc32 {zlib.crc32(raw):08x}) */\n"
                "static const uint8_t DEMO_SONG[] = {\n    " + ",\n    ".join(rows) + "\n};\n")
    print(f"{out}: {len(raw)} bytes")

if __name__ == "__main__":
    main()
