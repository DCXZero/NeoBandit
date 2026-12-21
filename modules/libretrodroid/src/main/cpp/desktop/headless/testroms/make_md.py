# Lemuroid-S headless runner test ROM (generated, no third-party code or data).
# Tiny Mega Drive ROM: masks interrupts and loops (for cheat checks on system RAM).
import sys
rom = bytearray(0x10000)
rom[0:4] = (0x00FFFE00).to_bytes(4, "big")
for v in range(4, 0x100, 4): rom[v:v + 4] = (0x200).to_bytes(4, "big")
rom[0x100:0x110] = b"SEGA MEGA DRIVE "
rom[0x120:0x150] = b"LEMUROID-S TEST".ljust(48)
rom[0x1A0:0x1A8] = (0).to_bytes(4, "big") + (len(rom) - 1).to_bytes(4, "big")
rom[0x1F0:0x1F3] = b"JUE"
rom[0x200:0x206] = bytes([0x46, 0xFC, 0x27, 0x00, 0x60, 0xFE])   # MOVE #$2700,SR; BRA *
open(sys.argv[1], "wb").write(rom)
