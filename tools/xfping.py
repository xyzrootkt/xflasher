#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Smoke test for the firmware. Needs pyserial. Usage: xfping.py /dev/ttyACM0"""
import struct
import sys
import zlib

import serial


def request(port, cmd, seq, payload=b""):
    body = struct.pack("<4sBBHII", b"XFLS", 1, cmd, 0, seq, len(payload)) + payload
    port.write(body + struct.pack("<I", zlib.crc32(body)))
    head = port.read(16)
    if len(head) != 16:
        sys.exit("timeout")
    magic, _, rcmd, flags, rseq, length = struct.unpack("<4sBBHII", head)
    if magic != b"XFLS" or length > 4096:
        sys.exit("bad header")
    rest = port.read(length + 4)
    if len(rest) != length + 4 or zlib.crc32(head + rest[:-4]) != struct.unpack("<I", rest[-4:])[0]:
        sys.exit("bad or truncated frame")
    if (rcmd, rseq, flags) != (cmd, seq, 1):
        sys.exit(f"unexpected reply: cmd={rcmd} seq={rseq} flags={flags}")
    return rest[:-4]


with serial.Serial(sys.argv[1], timeout=1) as s:
    s.reset_input_buffer()
    for seq, size in enumerate((0, 5, 63, 64, 512, 4096), 1):
        data = bytes(i & 0xFF for i in range(size))
        assert request(s, 0x01, seq, data) == data
        print(f"ping {size}: ok")
    print("info:", request(s, 0x02, 100).decode())
    print("caps:", request(s, 0x04, 101).hex())
