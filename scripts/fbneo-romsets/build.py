#!/usr/bin/env python3
"""NeoBandit: builds android/modules/lemuroid-app/src/main/assets/fbneo-romsets.tsv from libretro-database's
FBNeo DAT: for each FBNeo romset that is a clone, needs a BIOS, or is a BIOS, one tab-separated line

    romset  parent  bios

parent: the set it's a clone of (empty for a parent). bios: the BIOS set it needs (neogeo, pgm...),
following romof through its parent; a BIOS set has its own name there. Sets with neither are left
out. FBNeo uses a parent's cheat file for a clone without one, so the app downloads the parent's too.

Usage: build.py "<libretro-database>/metadat/fbneo-split/FinalBurn Neo (ClrMame Pro XML, Arcade only).dat"
"""
import os
import re
import sys

dat = open(sys.argv[1], encoding="utf-8", errors="replace").read()
games = {}
for attrs in re.findall(r"<game ([^>]*)>", dat):
    fields = dict(re.findall(r'(\w+)="([^"]*)"', attrs))
    games[fields["name"]] = fields
bioses = {name for name, fields in games.items() if fields.get("isbios") == "yes"}


def bios_of(name):
    if name in bioses:
        return name
    current = games[name].get("romof")
    for _ in range(5):
        if current is None or current in bioses:
            return current
        current = games.get(current, {}).get("romof")
    return None


rows = []
for name in sorted(games):
    parent = games[name].get("cloneof", "")
    bios = bios_of(name) or ""
    if parent or bios:
        rows.append(f"{name}\t{parent}\t{bios}\n")
out = os.path.join(os.path.dirname(__file__), "../../android/modules/lemuroid-app/src/main/assets/fbneo-romsets.tsv")
with open(out, "w") as f:
    f.write("romset\tparent\tbios\n")
    f.writelines(rows)
print(len(rows), "romsets,", len(bioses), "BIOS sets")
