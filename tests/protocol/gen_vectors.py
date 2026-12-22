#!/usr/bin/env python3
"""Independent reference encoder: regenerates vectors.txt."""
import pathlib
import struct
import zlib

CASES = [
    ("ping_empty", 0x01, 0, 1, b""),
    ("ping_hello", 0x01, 0, 2, b"hello"),
    ("pong_hello", 0x01, 1, 2, b"hello"),
    ("error_unknown", 0x55, 3, 0xDEADBEEF, struct.pack("<H", 1)),
]

lines = []
for name, cmd, flags, seq, payload in CASES:
    body = struct.pack("<4sBBHII", b"XFLS", 1, cmd, flags, seq, len(payload)) + payload
    frame = body + struct.pack("<I", zlib.crc32(body))
    lines.append(f"{name} {cmd} {flags} {seq} {payload.hex() or '-'} {frame.hex()}")
pathlib.Path(__file__).with_name("vectors.txt").write_text("\n".join(lines) + "\n")
