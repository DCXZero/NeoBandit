#!/usr/bin/env python3
"""
Makes the font with PlayStation's four symbols, for texts: fonts have them in odd sizes, or not at all.
The shapes are those of the touch controls (psx_*.xml). Needs fonttools and skia-pathops.
"""
import re
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.misc.transform import Transform
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.svgLib.path import parse_path
import pathops

ROOT = Path(__file__).resolve().parents[2] / "android/modules"
SHAPES = ROOT / "lemuroid-touchinput/src/main/res/drawable"
FONT = ROOT / "lemuroid-app/src/main/res/font/symbols.ttf"

# Each also where no other font has anything (the desktop app's translate.cpp), so that it's always this one.
SYMBOLS = {"cross": (0x2715, 0xE000), "circle": (0x25CB, 0xE001), "square": (0x25A1, 0xE002), "triangle": (0x25B3, 0xE003)}
UNITS = 2048
# Those of Inter, the font of the full screen UI; the middle is that of its capital letters.
ASCENT, DESCENT, MIDDLE = 0.96875, 0.2412, 0.3636
# The drawings are 100 wide, and the circle 81 of it.
SCALE, WIDTH = 0.0098, 0.86


def glyph(name):
    text = (SHAPES / f"psx_{name}.xml").read_text()
    path = pathops.Path()
    parse_path(re.search(r'pathData="([^"]+)"', text)[1], path.getPen())
    # Without parts over others, and the holes the other way round.
    path.simplify(fix_winding=True)
    left, top, right, bottom = path.bounds
    middle = (left + right) / 2, (top + bottom) / 2
    pen = TTGlyphPen(None)
    place = Transform(SCALE * UNITS, 0, 0, -SCALE * UNITS, (WIDTH / 2 - middle[0] * SCALE) * UNITS, (MIDDLE + middle[1] * SCALE) * UNITS)
    path.draw(TransformPen(Cu2QuPen(pen, 1, reverse_direction=True), place))
    return pen.glyph()


builder = FontBuilder(UNITS, isTTF=True)
builder.setupGlyphOrder([".notdef", *SYMBOLS])
builder.setupCharacterMap({code: name for name, codes in SYMBOLS.items() for code in codes})
builder.setupGlyf({".notdef": TTGlyphPen(None).glyph(), **{name: glyph(name) for name in SYMBOLS}})
table = builder.font["glyf"]
builder.setupHorizontalMetrics({name: (round(WIDTH * UNITS), getattr(table[name], "xMin", 0)) for name in builder.font.getGlyphOrder()})
up, down = round(ASCENT * UNITS), round(DESCENT * UNITS)
builder.setupHorizontalHeader(ascent=up, descent=-down)
builder.setupOS2(sTypoAscender=up, sTypoDescender=-down, sTypoLineGap=0, usWinAscent=up, usWinDescent=down)
builder.setupNameTable({"familyName": "NeoBandit Symbols", "styleName": "Regular"})
builder.setupPost()
# The same file every time.
builder.font["head"].created = builder.font["head"].modified = 0
builder.font.recalcTimestamp = False
builder.save(FONT)
