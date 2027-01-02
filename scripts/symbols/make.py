#!/usr/bin/env python3
"""
Makes the font with PlayStation's four symbols, for texts: fonts have them in odd sizes, or not at all.
The shapes are a controller's, each as tall as a capital letter: they look the same size. Needs fonttools and skia-pathops.
"""
from math import sqrt
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.misc.transform import Transform
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
import pathops

FONT = Path(__file__).resolve().parents[2] / "android/modules/lemuroid-app/src/main/res/font/symbols.ttf"

# Each also where no other font has anything (the desktop app's translate.cpp), so that it's always this one.
SYMBOLS = {"cross": (0x2715, 0xE000), "circle": (0x25CB, 0xE001), "square": (0x25A1, 0xE002), "triangle": (0x25B3, 0xE003)}
UNITS = 2048
# Those of Inter, the font of the full screen UI; the middle is that of its capital letters.
ASCENT, DESCENT, MIDDLE = 0.96875, 0.2412, 0.3636
WIDTH = 0.86
# From one edge to the other. A circle or a triangle as big as the square looks smaller.
CROSS, CIRCLE, SQUARE, TRIANGLE = 0.686, 0.755, 0.676, 0.833
# As thick as the letters' lines.
LINE = 0.103


def outline(*lines, closed=True):
    """The [lines] (points each), LINE thick, with sharp corners."""
    path = pathops.Path()
    pen = path.getPen()
    for first, *others in lines:
        pen.moveTo(first)
        for point in others:
            pen.lineTo(point)
        pen.closePath() if closed else pen.endPath()
    path.stroke(LINE, pathops.LineCap.BUTT_CAP, pathops.LineJoin.MITER_JOIN, 4)
    return path


def disc(radius):
    path = pathops.Path()
    pen = path.getPen()
    # Four curves that make a circle.
    far = 0.5523 * radius
    pen.moveTo((radius, 0))
    pen.curveTo((radius, far), (far, radius), (0, radius))
    pen.curveTo((-far, radius), (-radius, far), (-radius, 0))
    pen.curveTo((-radius, -far), (-far, -radius), (0, -radius))
    pen.curveTo((far, -radius), (radius, -far), (radius, 0))
    pen.closePath()
    return path


def shape(name):
    if name == "circle":
        return pathops.op(disc(CIRCLE / 2), disc(CIRCLE / 2 - LINE), pathops.PathOp.DIFFERENCE)
    if name == "square":
        end = (SQUARE - LINE) / 2
        return outline([(-end, -end), (end, -end), (end, end), (-end, end)])
    if name == "cross":
        end = CROSS / 2 - LINE / sqrt(8)
        return outline([(-end, -end), (end, end)], [(end, -end), (-end, end)], closed=False)
    # From its middle to the middle of the line.
    inner = TRIANGLE / sqrt(12) - LINE / 2
    return outline([(0, 2 * inner), (inner * sqrt(3), -inner), (-inner * sqrt(3), -inner)])


def glyph(name):
    path = shape(name)
    # Without parts over others, and the holes the other way round.
    path.simplify(fix_winding=True)
    _, bottom, _, top = path.bounds
    pen = TTGlyphPen(None)
    place = Transform(UNITS, 0, 0, UNITS, WIDTH / 2 * UNITS, (MIDDLE - (bottom + top) / 2) * UNITS)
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
