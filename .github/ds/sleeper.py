#!/usr/bin/env python3
"""A 3DS program that only sleeps, to see the app's page for 3DS games start without a game: sleeper.py OUT"""
import struct
import sys

code = struct.pack("<5I", 0xE3A00401, 0xE3A01000, 0xEF00000A, 0xEAFFFFFB, 0)  # again: SleepThread(16 ms)
head = 0x1000
ehdr = b"\x7fELF" + bytes([1, 1, 1]) + bytes(9) + struct.pack("<HHIIIIIHHHHHH", 3, 40, 1, 0, 52, 0, 0, 52, 32, 3, 40, 0, 0)
parts = [(5, 0x0000, code), (4, 0x1000, b"Alize".ljust(64, b"\0")), (6, 0x2000, bytes(64))]
ph, body = b"", b""
for flags, at, data in parts:
    ph += struct.pack("<8I", 1, head + len(body), at, at, len(data), len(data), flags, 0x1000)
    body += data.ljust(0x1000, b"\0")
open(sys.argv[1], "wb").write((ehdr + ph).ljust(head, b"\0") + body)
