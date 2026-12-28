#!/usr/bin/env python3
"""NeoBandit: whether two PPM or BMP pictures are the same, but for the roundings of each graphics API."""
import sys

MOST = 4


def read(path):
    with open(path, "rb") as file:
        data = file.read()
    if data.startswith(b"BM"):
        return data[18:30], data[int.from_bytes(data[10:14], "little"):]
    _, size, _, pixels = data.split(b"\n", 3)
    return size, pixels


(size, one), (other_size, other) = map(read, sys.argv[1:3])
furthest = max(abs(a - b) for a, b in zip(one, other)) if size == other_size else None
if furthest is None or furthest > MOST:
    sys.exit(f"{sys.argv[2]}: " + ("another size" if furthest is None else f"{furthest} of 255 apart"))
