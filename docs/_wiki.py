#!/usr/bin/env python3
"""The website's wiki (docs/wiki) as GitHub wiki pages: python3 docs/_wiki.py FOLDER. Run by .github/workflows/wiki.yml."""
import pathlib
import re
import sys

import yaml

DOCS = pathlib.Path(__file__).parent
SITE = "https://dcxzero.github.io/NeoBandit/"

out = pathlib.Path(sys.argv[1])
pages = {}
for file in DOCS.glob("wiki/*.md"):
    _, head, body = file.read_text(encoding="utf-8").split("---\n", 2)
    pages[file.stem] = (yaml.safe_load(head), body)
names = {key: "Home" if key == "index" else head["title"].replace(" ", "-") for key, (head, _) in pages.items()}

systems = yaml.safe_load((DOCS / "_data/systems.yml").read_text(encoding="utf-8"))
bios = "".join(
    f"| {system['name']} | {'**Needed**' if system['bios'] == 'needed' else 'Recommended'} | {system['bios_files']} |\n"
    for group in systems for system in group["systems"] if system.get("bios")
)


def link(match):
    path, mark, part = match[1].partition("#")
    path = path.rstrip("/")
    if not path or path.startswith("http"):
        return match[0]
    if path.startswith("../../"):
        return f"]({SITE}{path[6:]}/{mark}{part})"
    return f"]({names[path.removeprefix('../') or 'index']}{mark}{part})"


# A page that was removed or renamed goes away here too.
for old in out.glob("*.md"):
    old.unlink()
for key, (_, body) in pages.items():
    body = re.sub(r"\{% for group.*\{% endfor %\}\{% endfor %\}\n", lambda _: bios + "\n", body, flags=re.S)
    body = re.sub(r"\]\(([^)]*)\)", link, body)
    if "{%" in body or "{{" in body:
        sys.exit(f"{key}.md: Liquid that GitHub's wiki doesn't know")
    (out / f"{names[key]}.md").write_text(body.strip() + "\n", encoding="utf-8")

order = sorted(pages, key=lambda key: pages[key][0]["order"])
menu = "".join(f"- [{pages[key][0]['menu']}]({names[key]})\n" for key in order)
(out / "_Sidebar.md").write_text(f"**NeoBandit**\n\n{menu}\n[Website]({SITE}) · [Download]({SITE}download/)\n", encoding="utf-8")
