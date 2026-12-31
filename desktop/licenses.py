#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""
Writes THIRD-PARTY-LICENSES.txt, which goes with the app: the licences of everything in it, and of
the cores and their own libraries, from their source code. Run it when one of them changes:

  desktop/licenses.py WORK_FOLDER QTBASE_SOURCE SDL_SOURCE

WORK_FOLDER keeps what's downloaded. The two libraries' folders are what build-qt.sh and CMake got.
On Ubuntu, with the packages of desktop.yml: the notices of the libraries for Linux are from there.
"""
import configparser
import json
import re
import subprocess
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
RAW = "https://raw.githubusercontent.com/"
NAMED = re.compile(r"(^|/)(un)?(licen[cs]es?|copying|copyright)([-_. ][^/]*)?$", re.I)
NOT_TEXT = re.compile(r"\.(c|h|cc|cpp|hpp|java|py|png|html|sh|cmake|js|in|rtf|xml|cs|ini|kt|svg|rb|yml|pl|dox|cfg)$|\.DOC$", re.I)
# Other systems' parts, tests and tools: not in the cores.
NOT_BUILT = re.compile(r"(^|/)(tests?|docs?|samples|apps|apple|ios|debian|contrib|ci|utils|tools|gcw0|gx|open-content|cinema|shaders|qt_themes|cli|build|scripts|"
                       r"discord-rpc|games-performance-tuner|qt|android|spout|syphon|gamesdk|sdl2?|catch2|googletest|cubeb|libusb|moltenvk|openxr|libadrenotools|oboe|"
                       r"compatibility_list|debugger|naett-lib|platforms/shared/dependencies/imgui|pspautotests|ppsspp-mac-sdl|breakpad|frametest[^/]*)(/|$)", re.I)
# What a core's build downloads by itself.
DOWNLOADED = {"melonds-ds": {"melonDS": "JesseTG/melonDS", "libslirp": "JesseTG/libslirp-mirror", "fmt": "fmtlib/fmt", "glm": "g-truc/glm", "pntr": "robloach/pntr",
                             "yamc": "yohhoy/yamc", "span-lite": "martinmoene/span-lite", "date": "HowardHinnant/date", "embed-binaries": "andoalon/embed-binaries",
                             "zlib": "madler/zlib", "libretro-common": "libretro/libretro-common"}}
# Of Qt's own list: other systems', and what build-qt.sh leaves out.
NOT_IN_QT = re.compile(r"wayland|android|gradle|wasm|cocoa|macOS|testinternal|testlib|dbus|VulkanMemoryAllocator|gui/vulkan")
SHARED = {"GPL-2.0": ("GNU GENERAL PUBLIC LICENSE Version 2, June 1991", "GPL-2.0-only"), "GPL-3.0": ("GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007", "GPL-3.0-only"),
          "LGPL-2.1": ("GNU LESSER GENERAL PUBLIC LICENSE Version 2.1, February 1999", "LGPL-2.1-or-later"),
          "LGPL-3.0": ("GNU LESSER GENERAL PUBLIC LICENSE Version 3, 29 June 2007", "LGPL-3.0-only"),
          "Apache-2.0": ("Apache License Version 2.0, January 2004", "Apache-2.0"), "MPL-2.0": ("Mozilla Public License Version 2.0", "MPL-2.0")}


def plain(text):
    return re.sub(r"\W+", " ", text).strip().lower()


def readable(data):
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("latin-1")
    lines = [line.rstrip() for line in text.replace("\r\n", "\n").replace("\r", "\n").replace("\f", "\n").split("\n")]
    return re.sub(r"\n{3,}", "\n\n", "\n".join(lines)).strip("\n")


def git(folder, *arguments):
    return subprocess.run(["git", "-C", str(folder), *arguments], capture_output=True, check=True).stdout


def clone(url, folder):
    if not (folder / ".git").exists():
        subprocess.run(["git", "clone", "-q", "--depth", "1", "--filter=blob:none", "--no-checkout", url, str(folder)], check=True)
    return folder


def texts_in(folder):
    """(path, text) of the licences in a repository."""
    paths = git(folder, "ls-tree", "-r", "--name-only", "HEAD").decode().splitlines()
    # The ones at the top first.
    paths = sorted((path for path in paths if NAMED.search(path) and not NOT_TEXT.search(path) and not NOT_BUILT.search(path)), key=lambda path: (path.count("/"), path))
    return [(path, readable(git(folder, "show", f"HEAD:{path}"))) for path in paths]


def modules_of(folder, url):
    try:
        listed = git(folder, "show", "HEAD:.gitmodules").decode()
    except subprocess.CalledProcessError:
        return []
    config = configparser.ConfigParser(strict=False, interpolation=None)
    config.read_string("\n".join(line.strip() for line in listed.splitlines()))
    found = []
    for section in config.sections():
        path, module = config[section]["path"], config[section]["url"]
        if module.startswith("../"):
            module = url.rsplit("/", 1)[0] + module[2:]
        # FreeType's is Qt's too, and it isn't on GitHub.
        if not NOT_BUILT.search(path) and "github.com" in module:
            found.append((path, module))
    return found


def core_texts(work, url):
    name = url.rstrip("/").rsplit("/", 1)[1]
    folder = clone(url, work / name)
    found = texts_in(folder)
    others = modules_of(folder, url) + [(part, f"https://github.com/{where}") for part, where in DOWNLOADED.get(name, {}).items()]
    for path, module in others:
        found += [(f"{path}/{each}", text) for each, text in texts_in(clone(module, work / f"{name}__{path.replace('/', '_')}"))]
    if not found:
        raise RuntimeError(f"No licence: {url}")
    return found


def download(path):
    with urllib.request.urlopen(RAW + path) as answer:
        return readable(answer.read())


def qt_parts(source):
    licences = source / "LICENSES"
    for listed in sorted((source / "src").rglob("qt_attribution.json")):
        entries = json.loads(listed.read_text(), strict=False)
        for entry in entries if isinstance(entries, list) else [entries]:
            where = str(listed.parent.relative_to(source / "src"))
            if NOT_IN_QT.search(where) or NOT_IN_QT.search(entry["Name"]):
                continue
            files = entry.get("LicenseFiles") or ([entry["LicenseFile"]] if entry.get("LicenseFile") else [])
            texts = [readable((listed.parent / file).read_bytes()) for file in files]
            if not texts:
                texts = [readable((licences / f"{part}.txt").read_bytes()) for part in re.split(r" (?:AND|OR|WITH) ", entry["LicenseId"])]
            holders = entry.get("Copyright") or readable((listed.parent / entry["CopyrightFile"]).read_bytes())
            yield entry["Name"], "\n".join(holders) if isinstance(holders, list) else holders, texts


class Writer:
    def __init__(self, shared):
        self.parts, self.known, self.used = [], {}, set()
        self.shared = {name: (plain(title), len(plain(text)), text) for name, (title, text) in shared.items()}

    def heading(self, text):
        self.parts.append("=" * 100 + f"\n{text}\n" + "=" * 100)

    def shared_name(self, text):
        words = plain(text)
        for name, (title, length, _) in self.shared.items():
            # Only the licence itself, whatever address it gives.
            if title in words[:300] and abs(len(words) - length) < length * 0.04:
                return name

    def add(self, name, texts, holders=""):
        body = [f"--- {name} ---"]
        if holders:
            body.append(holders)
        for where, text in texts:
            shared = self.shared_name(text)
            key = plain(text)
            label = f"[{where}]\n" if where else ""
            if shared:
                self.used.add(shared)
                body.append(f"{label}{shared}: its text is at the end.")
            elif key in self.known:
                body.append(f"{label}The same text as {self.known[key]}'s.")
            elif key:
                self.known[key] = name
                body.append(label + text)
        self.parts.append("\n\n".join(body))

    def end(self):
        self.heading("The licences that several of them share")
        for name in sorted(self.used):
            self.parts.append(f"--- {name} ---\n\n{self.shared[name][2]}")
        return "\n\n\n".join(self.parts) + "\n"


def android(writer, apache):
    """The libraries of the Android app's build files: android/buildSrc/src/main/java/deps.kt."""
    writer.heading("Only for Android")
    writer.add("Libraries under the Apache License", [("", apache)], """AndroidX, Jetpack Compose, Material Components, Accompanist: The Android Open Source Project, https://developer.android.com/jetpack
Kotlin, kotlinx.coroutines, kotlinx.serialization: JetBrains, https://kotlinlang.org
Oboe: Google, https://github.com/google/oboe
Dagger, Guava, Gson, Error Prone, J2ObjC and AutoValue annotations, Google API, HTTP and OAuth clients: Google, https://github.com/google
OkHttp, Okio, Retrofit: Square, https://square.github.io
Coil: Coil Contributors, https://coil-kt.github.io/coil
Timber: Jake Wharton, https://github.com/JakeWharton/timber
Flow Preferences: Fred Porciuncula, https://github.com/tfcporciuncula/flow-preferences
Harmony: Pablo Baxter, https://github.com/pablobaxter/Harmony
Apache HttpComponents, Commons Codec, Commons Logging: The Apache Software Foundation, https://www.apache.org
gRPC, OpenCensus: their authors, https://grpc.io, https://opencensus.io
JSpecify, Jakarta Inject: their authors, https://jspecify.dev, https://github.com/jakartaee/inject""")
    writer.add("Compose Settings (https://github.com/alorma/Compose-Settings)", [("", download("alorma/Compose-Settings/main/LICENSE"))])
    writer.add("Google Auth Library (https://github.com/googleapis/google-auth-library-java)", [("", download("googleapis/google-auth-library-java/main/LICENSE"))])
    writer.add("Google Play services, Play Feature Delivery and In-App Review", [],
               "Only in the Google Play version. By Google, under its own terms: https://developer.android.com/studio/terms and https://developer.android.com/guide/playcore/license")


def installer(writer):
    writer.add("Inno Setup, the installer (https://jrsoftware.org/isinfo.php)", [("", download("jrsoftware/issrc/main/license.txt"))])


def appimage(writer):
    """The program at the start of the AppImage, which package.sh downloads, and what's in it."""
    writer.heading("Only for the AppImage: the program that opens it")
    writer.add("AppImage type 2 runtime (https://github.com/AppImage/type2-runtime)", [("", download("AppImage/type2-runtime/main/LICENSE"))],
               "Its page has its source code, and how it's built with the ones below.")
    for name, page, path in (("squashfuse", "https://github.com/vasi/squashfuse", "vasi/squashfuse/master/LICENSE"), ("libfuse", "https://github.com/libfuse/libfuse", "libfuse/libfuse/master/LGPL2.txt"),
                             ("Zstandard", "https://github.com/facebook/zstd", "facebook/zstd/dev/LICENSE"), ("mimalloc", "https://github.com/microsoft/mimalloc", "microsoft/mimalloc/main/LICENSE"),
                             ("musl", "https://musl.libc.org", "ifduyue/musl/master/COPYRIGHT")):
        writer.add(f"{name} ({page})", [("", download(path))])


def main():
    work, qt, sdl = (Path(each).resolve() for each in sys.argv[1:4])
    work.mkdir(parents=True, exist_ok=True)
    credits = [line.split("\t") for line in (HERE / "resources/credits.tsv").read_text().split("# Emulators\n")[1].split("# ")[0].splitlines()]
    with ThreadPoolExecutor(8) as pool:
        cores = list(pool.map(lambda core: core_texts(work, core[4]), credits))
    writer = Writer({name: (title, readable((qt / "LICENSES" / f"{file}.txt").read_bytes())) for name, (title, file) in SHARED.items()})
    writer.parts.append("""NeoBandit is free software under the GNU General Public License version 3: LICENSE.txt has it.

These are the licences of the other projects in it, and of the emulators (cores) that come with it.
The source code:
- NeoBandit's: https://github.com/DCXZero/NeoBandit
- Qt, SDL and Dear ImGui are used unchanged; desktop/build-qt.sh and desktop/CMakeLists.txt say which version.
- The cores are built by libretro (https://buildbot.libretro.com) or by NeoBandit (scripts/build-cores.sh), from the pages written next to their names. scripts/cores.txt has their versions.
Some of the cores can't be sold or used commercially: FinalBurn Neo, Genesis Plus GX, MAME 2003-Plus, PicoDrive and Snes9x.""")

    writer.heading("In the app")
    droid = HERE.parent / "android/modules/libretrodroid/src/main/cpp"
    writer.add("Lemuroid, LibretroDroid (https://github.com/Swordfish90/Lemuroid)", [("", readable((HERE.parent / "COPYING").read_bytes()))],
               "Copyright (C) Filippo Scognamiglio (Swordfish90) and contributors")
    header = (droid / "libretro/libretro-common/include/libretro.h").read_text()
    writer.add("libretro (https://www.libretro.com)", [("", readable(re.search(r"/\*.*?\*/", header, re.S).group().encode()))])
    writer.add("SDL (https://www.libsdl.org)", [("", readable((sdl / "LICENSE.txt").read_bytes())),
                                                *((f"src/hidapi/{file}", readable((sdl / "src/hidapi" / file).read_bytes())) for file in ("LICENSE.txt", "LICENSE-bsd.txt"))])
    writer.add("SDL_GameControllerDB (https://github.com/mdqinc/SDL_GameControllerDB)", [("", download("mdqinc/SDL_GameControllerDB/master/LICENSE"))])
    writer.add("Dear ImGui (https://github.com/ocornut/imgui)", [("", download("ocornut/imgui/master/LICENSE.txt"))])
    writer.add("Inter (https://rsms.me/inter)", [("", download("rsms/inter/master/LICENSE.txt"))])
    apache = readable((qt / "LICENSES/Apache-2.0.txt").read_bytes())
    writer.add("Material Symbols (https://github.com/google/material-design-icons)", [("", apache)], "Copyright Google LLC")
    writer.add("Vulkan headers (https://github.com/KhronosGroup/Vulkan-Headers)", [("", apache)], "Copyright 2015-2026 The Khronos Group Inc.")
    writer.add("Retrosystem icons (https://github.com/libretro/retroarch-assets)",
               [("", readable((HERE.parent / "android/modules/lemuroid-app/src/main/assets/licenses/system-icons.txt").read_bytes()))])
    writer.add("Input Prompts (https://kenney.nl/assets/input-prompts)", [], "By Kenney. Creative Commons Zero, CC0: https://creativecommons.org/publicdomain/zero/1.0/")
    writer.add("libretro-database (https://github.com/libretro/libretro-database)", [],
               "By libretro and contributors, under Creative Commons Attribution-ShareAlike 4.0: https://creativecommons.org/licenses/by-sa/4.0/\n"
               "The games' names and data come from it, in another format.")
    writer.add("zlib (https://zlib.net)", [("", readable((qt / "src/3rdparty/zlib/LICENSE").read_bytes()))])

    writer.heading("Qt, and what's in it (https://www.qt.io)")
    writer.add("Qt", [("", readable((qt / "LICENSES/LGPL-3.0-only.txt").read_bytes())), ("", readable((qt / "LICENSES/GPL-3.0-only.txt").read_bytes()))],
               "Copyright (C) The Qt Company Ltd. and other contributors")
    for name, holders, texts in qt_parts(qt):
        writer.add(f"{name} (in Qt)", [("", text) for text in texts], holders)

    writer.heading("Only for Windows")
    writer.add("MinGW-w64", [(file, download(f"mingw-w64/mingw-w64/master/{path}")) for file, path in (
        ("runtime", "COPYING.MinGW-w64-runtime/COPYING.MinGW-w64-runtime.txt"), ("winpthreads", "mingw-w64-libraries/winpthreads/COPYING"))])
    installer(writer)
    writer.heading("Only for Linux: the files in the lib folder")
    for library in ("libxcb-cursor0", "libxcb-icccm4", "libxcb-image0", "libxcb-keysyms1", "libxcb-render-util0", "libxcb-shape0", "libxcb-util1", "libxcb-xkb1", "libxkbcommon-x11-0", "libxkbcommon0"):
        writer.add(library, [("", readable(Path(f"/usr/share/doc/{library}/copyright").read_bytes()))])
    appimage(writer)
    android(writer, apache)

    writer.heading("The emulators (cores), and what's in them")
    for (name, authors, _, _, url), texts in zip(credits, cores, strict=True):
        writer.add(f"{name} ({url})", texts, "By " + authors)
    text = writer.end()
    (HERE / "THIRD-PARTY-LICENSES.txt").write_text(text)
    print(f"{len(cores)} cores, {len(text) // 1024} KB")


main()
