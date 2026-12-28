#!/usr/bin/env python3
"""
NeoBandit: builds the cheat index the app ships with (android/modules/lemuroid-app/src/main/assets/cheats-index.txt):
the names of libretro's cheat files (libretro-database, cht/), for the systems whose cores support cheats.
The app matches a game to these names, then downloads just that file from libretro-database on GitHub.

Usage: scripts/cheats/make-index.py <cheats.zip>   (https://buildbot.libretro.com/assets/frontend/cheats.zip)
Format: "#<system folder>" lines, each followed by that folder's file names without ".cht".
"""
import sys, zipfile, collections

# libretro system folders whose cores implement retro_cheat_set (checked in the core libraries).
SYSTEMS = [
    "Nintendo - Nintendo Entertainment System", "Nintendo - Super Nintendo Entertainment System",
    "Nintendo - Game Boy", "Nintendo - Game Boy Color", "Nintendo - Game Boy Advance",
    "Nintendo - Nintendo 64", "Nintendo - Nintendo DS",
    "Sega - Mega Drive - Genesis", "Sega - Master System - Mark III", "Sega - Game Gear",
    "Sega - SG-1000", "Sega - Mega-CD - Sega CD", "Sega - 32X",
    "Sony - PlayStation", "Sony - PlayStation Portable",
    "NEC - PC Engine - TurboGrafx 16", "Bandai - WonderSwan", "Bandai - WonderSwan Color",
]

names = collections.defaultdict(list)
with zipfile.ZipFile(sys.argv[1]) as archive:
    for entry in archive.namelist():
        folder, _, file = entry.partition("/")
        if folder in SYSTEMS and file.endswith(".cht") and "/" not in file:
            names[folder].append(file[:-4])

out = "android/modules/lemuroid-app/src/main/assets/cheats-index.txt"
with open(out, "w", encoding="utf-8") as f:
    for system in SYSTEMS:
        f.write(f"#{system}\n")
        for name in sorted(set(names[system]), key=str.lower):
            f.write(name + "\n")
print(out, sum(len(v) for v in names.values()), "files")
