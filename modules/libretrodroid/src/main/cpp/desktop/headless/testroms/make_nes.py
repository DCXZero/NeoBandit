# Lemuroid-S headless runner test ROM (generated, no third-party code or data).
# Tiny NES test ROM: blue screen with red stripes, 440 Hz-ish square tone,
# A darkens the picture (colour emphasis), a frame counter in battery SRAM at $6000.
import sys
code = bytearray(); labels = {}; fix = []
ORG = 0xC000
def b(*xs): code.extend(xs)
def lab(n): labels[n] = ORG + len(code)
def abs_(op, a): b(op, a & 0xFF, a >> 8)
def rel(op, n): b(op, 0); fix.append((len(code) - 1, n, 'rel'))
def jmp(n): b(0x4C, 0, 0); fix.append((len(code) - 2, n, 'abs'))
LDA = lambda v: b(0xA9, v); STA = lambda a: abs_(0x8D, a); BIT = lambda a: abs_(0x2C, a)
lab('reset'); b(0x78, 0xD8, 0xA2, 0xFF, 0x9A)
LDA(0); STA(0x2000); STA(0x2001)
lab('vb1'); BIT(0x2002); rel(0x10, 'vb1')
lab('vb2'); BIT(0x2002); rel(0x10, 'vb2')
LDA(0x3F); STA(0x2006); LDA(0); STA(0x2006)
for c in (0x21, 0x16, 0x30, 0x30): LDA(c); STA(0x2007)
LDA(0x20); STA(0x2006); LDA(0); STA(0x2006)
b(0xA2, 0)                       # LDX #0
lab('nt'); b(0x8A, 0x29, 0x01); STA(0x2007); b(0xE8); rel(0xD0, 'nt')
LDA(0); STA(0x2005); STA(0x2005)
LDA(0x01); STA(0x4015); LDA(0xBF); STA(0x4000); LDA(0xFD); STA(0x4002); LDA(0x00); STA(0x4003)
LDA(0x0A); STA(0x2001)
lab('main')
LDA(1); STA(0x4016); LDA(0); STA(0x4016)
abs_(0xAD, 0x4016); b(0x29, 0x01); rel(0xF0, 'up')
LDA(0xEA); STA(0x2001); jmp('cont')
lab('up'); LDA(0x0A); STA(0x2001)
lab('cont'); abs_(0xEE, 0x6000)
lab('wait'); BIT(0x2002); rel(0x10, 'wait')
jmp('main')
lab('rti'); b(0x40)
for pos, n, kind in fix:
    t = labels[n]
    if kind == 'rel':
        d = t - (ORG + pos + 1); assert -128 <= d < 128; code[pos] = d & 0xFF
    else:
        code[pos] = t & 0xFF; code[pos + 1] = t >> 8
prg = bytearray(0x4000); prg[:len(code)] = code
for off, n in ((0x3FFA, 'rti'), (0x3FFC, 'reset'), (0x3FFE, 'rti')):
    prg[off] = labels[n] & 0xFF; prg[off + 1] = labels[n] >> 8
chr_ = bytearray(0x2000); chr_[16:24] = b'\xff' * 8
hdr = b'NES\x1a' + bytes([1, 1, 0x02, 0]) + bytes(8)
open(sys.argv[1], 'wb').write(hdr + prg + chr_)
