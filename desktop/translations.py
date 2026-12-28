#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""
Checks resources/translations: that every language has every text of the desktop app which the Android app doesn't
have, with the same %1, %2... Prints what's wrong; "--list" prints the texts, one per line, as those files have them.
"""
import re
import sys
import xml.etree.ElementTree as xml
from pathlib import Path

HERE = Path(__file__).resolve().parent
ANDROID = [HERE.parent / "android/modules" / module / "src/main/res/values" / name for module, name in
           (("retrograde-app-shared", "strings-game-system.xml"), ("retrograde-app-shared", "strings.xml"), ("lemuroid-app", "strings.xml"))]
LITERAL = r'"(?:[^"\\\n]|\\.)*"'
# Those of Qt's own that people see: its buttons and the menu of a text.
QT = ["OK", "Cancel", "Close", "Yes", "No", "Undo", "Redo", "Cut", "Copy", "Paste", "Delete", "Select All"]
MARKS = re.compile(r"%\d|<br>|\n")


def plain(text):
    if "&" in text and "&&" not in text and "&nbsp;" not in text and "&gt;" not in text:
        text = text.replace("&", "")
    return text


def used():
    """In the order of the files. Texts in tl(...), tls(...) and later(...), whatever chooses between them."""
    texts = dict.fromkeys(QT)
    for path in sorted([*(HERE / "src").rglob("*.cpp"), *(HERE / "src").rglob("*.h")]):
        code = path.read_text()
        for call in re.finditer(r"\b(?:tls?|later)\(", code):
            at, depth = call.end(), 1
            parts, together = [], False
            while depth > 0:
                literal = re.compile(LITERAL).match(code, at)
                if literal:
                    if together:
                        parts[-1] += literal.group()[1:-1]
                    elif depth == 1:
                        parts.append(literal.group()[1:-1])
                    together, at = depth == 1, literal.end()
                    continue
                if not code[at].isspace():
                    together = False
                depth += {"(": 1, ")": -1}.get(code[at], 0)
                at += 1
            for part in parts:
                part = re.sub(r"\\u([0-9a-fA-F]{4})", lambda each: chr(int(each.group(1), 16)), part)
                texts[plain(part.replace("\\n", "\n").replace('\\"', '"'))] = None
    # translate.cpp finds "Cheats..." by "Cheats".
    return list(dict.fromkeys(text.removesuffix("...") for text in texts))


def android():
    """What it translates. As texts.cpp reads them."""
    texts = {}
    for path in ANDROID:
        for each in xml.parse(path).getroot().iter("string"):
            if each.get("translatable") != "false":
                text = "".join(each.itertext()).strip('"').replace("\\'", "'").replace('\\"', '"').replace("\\n", "\n")
                texts[text] = each.get("name")
    names = set()
    for path in ANDROID:
        other = path.parent.parent / "values-es-rES" / path.name
        if other.exists():
            names |= {each.get("name") for each in xml.parse(other).getroot().iter("string")}
    return {text for text, name in texts.items() if name in names}


def main():
    here = android()
    wanted = [text for text in used() if text not in here]
    if "--list" in sys.argv:
        print(*(text.replace("\n", "\\n") for text in wanted), sep="\n")
        return 0
    problems = 0
    for path in sorted((HERE / "resources/translations").glob("*.tsv")):
        lines = [line.split("\t") for line in path.read_text().splitlines()]
        wrong = [line for line in lines if len(line) != 2 or not line[1]]
        have = {line[0].replace("\\n", "\n"): line[1].replace("\\n", "\n") for line in lines if len(line) == 2}
        found = [f"wrong line: {line}" for line in wrong]
        found += [f"missing: {text}" for text in wanted if text not in have]
        found += [f"not used: {text}" for text in have if text not in wanted]
        found += [f"other marks: {text} -> {own}" for text, own in have.items() if sorted(MARKS.findall(text)) != sorted(MARKS.findall(own))]
        problems += len(found)
        for each in found:
            print(f"{path.stem}: {each!r}")
    print(f"{len(wanted)} texts, {problems} problems")
    return 1 if problems else 0


sys.exit(main())
