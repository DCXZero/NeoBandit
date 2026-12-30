#!/usr/bin/env python3
"""NeoBandit: builds native/shared/src/library/arcadedata.cpp, for each arcade core: the set each game is a
version of, the BIOS set it needs, and the checksums of the files in that one. Both cores find a file by its
checksum in the game's own .zip (non-merged sets), its parent's or the BIOS set's (split and merged ones).

Usage: build.py "<FBNeo>/dats/FinalBurn Neo (ClrMame Pro XML, Arcade only).dat" <mame2003-plus-libretro>/metadata/mame2003-plus.xml
"""
import collections
import os
import re
import sys


def field(text, name):
    found = re.search(rf'\b{name}="([^"]*)"', text)
    return found.group(1) if found else None


def read(path):
    text = open(path, encoding="utf-8", errors="replace").read()
    return {field(attrs, "name"): (attrs, inside) for attrs, inside in re.findall(r"<game (.*?)>(.*?)</game>", text, re.S)}


def table(games):
    """By BIOS set: the checksums of its files, and its games, with their parents. And the other games that have a parent."""
    sets = collections.defaultdict(lambda: (set(), []))
    others = []
    is_bios = lambda name: name not in games or field(games[name][0], "isbios") == "yes"
    for name, (attrs, inside) in sorted(games.items()):
        above = field(attrs, "romof") or field(attrs, "cloneof")
        if is_bios(name) or above is None:
            continue
        bios = above
        while bios is not None and not is_bios(bios):
            bios = field(games[bios][0], "romof")
        if bios is None:
            others.append(f"{name}:{above}")
            continue
        checksums, needing = sets[bios]
        needing.append(name if above == bios else f"{name}:{above}")
        # Straight from the BIOS set, so what's merged is its own.
        if above == bios:
            checksums.update(field(rom, "crc") for rom in re.findall(r"<rom [^>]*>", inside) if field(rom, "merge") and field(rom, "crc"))
    return sets, others


def lines(words, indent):
    """In several texts: some compilers have a limit for one."""
    line, result = "", []
    for word in words:
        if len(line) + len(word) > 130:
            result.append(line.rstrip())
            line = ""
        line += word + " "
    result.append(line.rstrip())
    return "{" + (",\n" + indent).join(f'"{one}"' for one in result) + "}"


out = """// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit. Built by scripts/arcade-sets/build.py: don't change it by hand.

#include "arcade.h"

namespace lemuroid::arcade {

"""
for title, path in (("FBNEO", sys.argv[1]), ("MAME2003PLUS", sys.argv[2])):
    sets, others = table(read(path))
    out += f"const Sets {title} = {{{{\n"
    for bios, (checksums, needing) in sorted(sets.items()):
        if not checksums:
            sys.exit(f"{title}: {bios} has no checksums")
        out += f'    {{"{bios}", {{{", ".join("0x" + one for one in sorted(checksums))}}},\n     {lines(needing, "      ")}}},\n'
    out += f"}},\n{lines(others, ' ')}}};\n\n"
    print(title, len(sets), "BIOS sets for", sum(len(needing) for _, needing in sets.values()), "games,", len(others), "others with a parent")
out += "} // namespace lemuroid::arcade\n"
open(os.path.join(os.path.dirname(__file__), "../../native/shared/src/library/arcadedata.cpp"), "w").write(out)
