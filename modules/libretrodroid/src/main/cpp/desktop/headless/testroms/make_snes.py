# Lemuroid-S headless runner test ROM (generated, no third-party code or data).
# Tiny SNES LoROM: switches to native mode and loops (for cheat checks on system RAM).
import sys
rom = bytearray(0x8000)
rom[0:5] = bytes([0x78, 0x18, 0xFB, 0x80, 0xFE])   # SEI; CLC; XCE; BRA *
rom[0x10] = 0x40                                    # RTI, for the interrupt vectors
rom[0x7FC0:0x7FD5] = b"LEMUROID-S TEST      "
rom[0x7FD5] = 0x20; rom[0x7FD7] = 0x05; rom[0x7FD9] = 0x01; rom[0x7FDA] = 0x33
for v in range(0x7FE4, 0x7FFF, 2): rom[v:v + 2] = (0x8010).to_bytes(2, "little")
rom[0x7FFC:0x7FFE] = (0x8000).to_bytes(2, "little")
rom[0x7FDC:0x7FE0] = bytes([0xFF, 0xFF, 0, 0])
s = sum(rom) & 0xFFFF
rom[0x7FDC:0x7FE0] = (s ^ 0xFFFF).to_bytes(2, "little") + s.to_bytes(2, "little")
open(sys.argv[1], "wb").write(rom)
