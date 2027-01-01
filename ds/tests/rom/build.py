#!/usr/bin/env python3
"""build.py OUT.nds [CODE] [ARM9.c] [NAME]: the test program (arm9.c, arm7.c) as a DS cartridge. Needs clang and lld."""
import os, struct, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
def make(src, cpu, at):
    with tempfile.TemporaryDirectory() as d:
        open(d + '/l.ld', 'w').write('SECTIONS { . = 0x%x ; .text : { *(.start) *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM*) *(.comment) } }' % at)
        subprocess.check_call(['clang', '--target=arm-none-eabi', '-mcpu=' + cpu, '-marm', '-mfloat-abi=soft', '-Os', '-ffreestanding',
                               '-fno-builtin', '-nostdlib', '-c', f'{here}/{src}', '-o', d + '/o.o'])
        subprocess.check_call(['ld.lld', '-e', 'start', '-T', d + '/l.ld', d + '/o.o', '-o', d + '/o.elf'])
        subprocess.check_call(['llvm-objcopy', '-O', 'binary', d + '/o.elf', d + '/o.bin'])
        b = open(d + '/o.bin', 'rb').read()
        return b + b'\0' * (-len(b) % 512 + 512)
def crc(b):
    c = 0xFFFF
    for x in b:
        c ^= x
        for _ in range(8): c = c >> 1 ^ (0xA001 if c & 1 else 0)
    return c
a9, a7 = make(sys.argv[3] if len(sys.argv) > 3 else 'arm9.c', 'arm946e-s', 0x02000000), make('arm7.c', 'arm7tdmi', 0x03800000)
code = (sys.argv[2] if len(sys.argv) > 2 else 'ZALF').encode()
o9 = 0x8000; o7 = o9 + len(a9); ob = o7 + len(a7)
icon = bytearray(512) # a drop
for y in range(32):
    for x in range(32):
        r = 11 if y > 18 else max(0, (y - 2) * 11 / 16)
        d = ((x - 15.5) ** 2 + max(0, y - 18) ** 2) ** .5
        v = 0 if d > r else 2 if d > r - 2 else 3 if x < 13 and 16 < y < 24 else 1
        i = (y // 8 * 4 + x // 8) * 32 + (y % 8) * 4 + x % 8 // 2
        icon[i] |= v << (4 * (x & 1))
pal = struct.pack('<16H', 0x7C1F, 0x7E68, 0x5100, 0x7FFF, *[0] * 12)
names = ['Essai', 'Alizé\nTest\nAlizé', 'Alizé\n' + (sys.argv[4] if len(sys.argv) > 4 else 'Programme d’essai') + '\nAlizé'] + ['Alizé\nTest\nAlizé'] * 3
ban = bytes(icon) + pal + b''.join(n.encode('utf-16le').ljust(256, b'\0') for n in names)
ban = (struct.pack('<HH', 1, crc(ban)) + b'\0' * 28 + ban).ljust(0xA00, b'\0')
size = ob + len(ban)
h = bytearray(0x200)
h[0:12] = b'ALIZE TEST\0\0'; h[12:16] = code; h[16:18] = b'00'; h[0x14] = 0
struct.pack_into('<8I', h, 0x20, o9, 0x02000000, 0x02000000, len(a9), o7, 0x03800000, 0x03800000, len(a7))
struct.pack_into('<2I', h, 0x60, 0x00586000, 0x001808F8)
struct.pack_into('<I', h, 0x68, ob)
struct.pack_into('<2I', h, 0x80, size, 0x4000)
struct.pack_into('<H', h, 0x15E, crc(h[:0x15E]))
open(sys.argv[1], 'wb').write((bytes(h).ljust(o9, b'\0') + a9 + a7 + ban).ljust(1 << 17, b'\xff'))
