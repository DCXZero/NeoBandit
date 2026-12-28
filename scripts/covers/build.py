#!/usr/bin/env python3
"""Lists the covers libretro has, for the app to find the closest one to each game (native/shared/src/library/covers.cpp).

    scripts/covers/build.py WORK_FOLDER

Reads the file lists of the libretro-thumbnails repositories (a few MB, no pictures) and writes covers.txt next
to the game database: "#<system>" and then a name per line. A picture under several names of the same game
and region is listed once. "<name>\t<real name>": the file only holds another cover's name.
A third part, T or S, is for games with no cover: their title screen, or a picture of the game.
"""
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
OUTPUT = REPO / "android/modules/lemuroid-metadata-libretro-db/src/main/assets/covers.txt"


def systems():
    """(our name, libretro's), from the catalog."""
    text = (REPO / "native/shared/src/catalog/systems.cpp").read_text(encoding="utf-8")
    names = re.findall(r'\.dbName = "([^"]*)",.*?\.libretroFullName = "([^"]*)"', text, re.S)
    # The MAME version used has no covers of its own.
    return [(name, "MAME" if name == "mame2003plus" else full) for name, full in names]


def git(folder, *arguments, data=None):
    return subprocess.run(["git", "-C", str(folder), *arguments], input=data, capture_output=True, check=True).stdout


def simple(name):
    return re.sub(r"[\W_]", "", re.sub(r"\([^)]*\)|\[[^\]]*\]", "", name)).lower()


def pictures(folder, kind):
    """(name, name of the picture it stands for, its content), files before links to them."""
    files, links = {}, {}
    for line in git(folder, "ls-tree", "-z", "HEAD", kind + "/").decode("utf-8", "replace").split("\0"):
        if not line:
            continue
        (mode, _, blob), path = line.split("\t", 1)[0].split(), line.split("\t", 1)[1]
        name = path[len(kind) + 1:-4]
        if path.endswith(".png") and "\t" not in name and "\n" not in name:
            (links if mode == "120000" else files)[name] = blob
    if links:
        blobs = sorted(set(links.values()))
        # What git itself does for missing files, but in one request instead of one per file.
        git(folder, "-c", "fetch.negotiationAlgorithm=noop", "fetch", "-q", "origin", "--no-tags", "--no-write-fetch-head",
            "--filter=blob:none", "--stdin", data="\n".join(blobs).encode())
        output, texts, at = git(folder, "cat-file", "--batch", data="\n".join(blobs).encode()), {}, 0
        while at < len(output):
            end = output.index(b"\n", at)
            blob, _, size = output[at:end].decode().split()
            texts[blob] = output[end + 1:end + 1 + int(size)].decode("utf-8", "replace").strip()
            at = end + 2 + int(size)
        links = {name: texts[blob] for name, blob in links.items()}
    for name in sorted(files, key=lambda one: (len(one), one)):
        yield name, name, files[name]
    for name in sorted(links, key=lambda one: (len(one), one)):
        real = name
        for _ in range(5):
            if real in files:
                yield name, real, files[real]
                break
            real = links.get(real, "").removeprefix("./").removesuffix(".png")


def covers(work, system, full):
    folder = work / f"{system}.git"
    if not folder.exists():
        url = "https://github.com/libretro-thumbnails/" + full.replace(" ", "_")
        subprocess.run(["git", "clone", "-q", "--bare", "--filter=blob:none", "--depth", "1", url, str(folder)], check=True)
    total, kept, titles, result = 0, set(), set(), []
    for kind, mark in ("Named_Boxarts", ""), ("Named_Titles", "T"), ("Named_Snaps", "S"):
        added = set()
        for name, real, blob in pictures(folder, kind):
            total += 1
            title, region = simple(name), re.search(r"\(([^)]*)\)", name)
            key = (title, region and region[1], blob)
            if key in kept or title in titles:
                continue
            kept.add(key)
            added.add(title)
            real = "" if real == name else real
            result.append("\t".join([name, real, mark]).rstrip("\t"))
        # A screen is only for games with no cover at all.
        titles |= added
    return total, sorted(result)


def main():
    work = Path(sys.argv[1])
    work.mkdir(parents=True, exist_ok=True)
    known = systems()
    with ThreadPoolExecutor(6) as pool:
        lists = list(pool.map(lambda system: covers(work, *system), known))
    text = "".join(f"#{system}\n" + "".join(name + "\n" for name in names) for (system, _), (_, names) in zip(known, lists, strict=True))
    OUTPUT.write_text(text, encoding="utf-8")
    for (system, _), (total, names) in zip(known, lists, strict=True):
        print(f"{system:14} {total:6} pictures, {len(names):6} listed")
    print(f"{OUTPUT}: {len(text) // 1024} KB")


main()
