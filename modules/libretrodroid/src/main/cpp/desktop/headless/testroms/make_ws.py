# Lemuroid-S headless runner test ROM (generated, no third-party code or data).
# Tiny WonderSwan ROM: masks interrupts and loops (for cheat checks on system RAM).
import sys
rom = bytearray(0x20000)
end = len(rom) - 16
rom[end:end + 3] = bytes([0xFA, 0xEB, 0xFE])   # CLI; JMP short *
rom[end + 0xA] = 0x00; rom[end + 0xB] = 0x00   # ROM size, no save memory
s = sum(rom[:-2]) & 0xFFFF
rom[-2:] = s.to_bytes(2, "little")
open(sys.argv[1], "wb").write(rom)
