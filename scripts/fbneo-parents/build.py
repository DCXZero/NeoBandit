#!/usr/bin/env python3
"""Lemuroid-S: builds modules/lemuroid-app/src/main/assets/fbneo-parents.txt, one "clone parent" line
per FBNeo clone, from libretro-database's FBNeo DAT. FBNeo uses a parent's cheat file for a clone that
has none, so the app downloads the parent's too.

Usage: build.py "<libretro-database>/metadat/fbneo-split/FinalBurn Neo (ClrMame Pro XML, Arcade only).dat"
"""
import os
import re
import sys

dat = open(sys.argv[1], encoding="utf-8", errors="replace").read()
pairs = sorted(
    (name, m.group(1))
    for name, attrs in re.findall(r'<game name="([^"]+)"([^>]*)>', dat)
    for m in [re.search(r'cloneof="([^"]+)"', attrs)]
    if m
)
out = os.path.join(os.path.dirname(__file__), "../../modules/lemuroid-app/src/main/assets/fbneo-parents.txt")
with open(out, "w") as f:
    f.writelines(f"{clone} {parent}\n" for clone, parent in pairs)
print(len(pairs), "clones")
