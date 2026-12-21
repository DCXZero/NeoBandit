# Lemuroid-S headless runner test ROM (generated, no third-party code or data).
# Tiny PC Engine HuCard: masks interrupts and loops (for cheat checks on system RAM).
import sys
rom = bytearray(0x2000)
rom[0:4] = bytes([0x78, 0xD4, 0x80, 0xFE])   # SEI; CSH; BRA *
rom[0x10] = 0x40                              # RTI
for v in range(0x1FF6, 0x1FFE, 2): rom[v:v + 2] = (0xE010).to_bytes(2, "little")
rom[0x1FFE:0x2000] = (0xE000).to_bytes(2, "little")
open(sys.argv[1], "wb").write(rom)
