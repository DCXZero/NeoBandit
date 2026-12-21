# Lemuroid-S headless runner test program (generated, no third-party code or data).
# Tiny PlayStation EXE: loops at 0x80010000 (for cheat checks on system RAM).
import sys
code = (0x1000FFFF).to_bytes(4, "little") + (0).to_bytes(4, "little")
head = bytearray(0x800)
head[0:8] = b"PS-X EXE"
head[0x10:0x14] = (0x80010000).to_bytes(4, "little")    # pc
head[0x18:0x1C] = (0x80010000).to_bytes(4, "little")    # load address
body = code.ljust(0x800, b"\0")
head[0x1C:0x20] = len(body).to_bytes(4, "little")
head[0x30:0x34] = (0x801FFFF0).to_bytes(4, "little")    # stack
head[0x4C:0x4C + 20] = b"Sony Computer Entert"
open(sys.argv[1], "wb").write(head + body)
