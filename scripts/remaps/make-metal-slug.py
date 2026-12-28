#!/usr/bin/env python3
"""
NeoBandit: writes the app's RetroArch remap files (.rmp) for the Metal Slug games in FinalBurn Neo,
one per romset in the game database (originals, revisions and hacks), in
android/modules/lemuroid-app/src/main/assets/remaps/FinalBurn Neo/<romset>.rmp.

FinalBurn Neo's default layout: B (down) shoots, A (right) jumps, Y (left) throws bombs. These files
change the four face buttons, for players 1 and 2: B (down) jumps, Y (left) shoots, A (right) and
X (up) throw bombs.

Usage: scripts/remaps/make-metal-slug.py   (reads the game database in the app's assets)
"""
import os, sqlite3

DB = "android/modules/lemuroid-metadata-libretro-db/src/main/assets/libretro-db.sqlite"
OUT = "android/modules/lemuroid-app/src/main/assets/remaps/FinalBurn Neo"

# RetroPad ids: B=0, Y=1, A=8, X=9 (input_playerN_btn_<button> = "<RetroPad id it sends>").
LAYOUT = {"a": 1, "b": 8, "x": 1, "y": 0}

db = sqlite3.connect(DB)
rows = db.execute(
    "select distinct romName from games where system = 'fbneo' "
    "and (lower(romName) like 'mslug%' or lower(name) like 'metal slug%')"
).fetchall()

os.makedirs(OUT, exist_ok=True)
for (rom_name,) in rows:
    game = os.path.splitext(rom_name)[0]
    lines = [f'input_player{player}_btn_{button} = "{target}"' for player in (1, 2) for button, target in sorted(LAYOUT.items())]
    with open(os.path.join(OUT, game + ".rmp"), "w") as f:
        f.write("\n".join(lines) + "\n")
print(len(rows), "remap files in", OUT)
