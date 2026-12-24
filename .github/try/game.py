"""A made-up game for the trial: a RomFS with one little drawing of our own per number, and code with a table of
whose is whose, laid out as Ultra Sun's are. Nothing in it comes from a game.  game.py <title, hex> <out.cxi>"""
import colorsys, random, struct, sys
from PIL import Image, ImageDraw

N, u16, u32, u64 = 1154, lambda v: struct.pack('<H', v), lambda v: struct.pack('<I', v), lambda v: struct.pack('<Q', v)


def drawing(n):
    im = Image.new('RGBA', (64, 32))
    d = ImageDraw.Draw(im)
    c = tuple(int(255 * v) for v in colorsys.hsv_to_rgb(n * 0.137 % 1, 0.6, 1)) + (255,)
    r = 9 + n % 4
    d.ellipse((32 - r, 28 - 2 * r, 32 + r, 28), c, (40, 30, 60, 255))
    d.rectangle((27, 13, 29, 15), (30, 20, 40, 255)), d.rectangle((35, 13, 37, 15), (30, 20, 40, 255))
    d.text((32 - 3 * len(str(n)), 17), str(n), (0, 0, 0, 255))
    return im.load()


def flim(n):  # 64x32 of 5551, kept on its side
    px, out = drawing(n), bytearray()
    for ty in range(0, 64, 8):
        for tx in range(0, 32, 8):
            for k in range(64):
                x = tx + ((k & 1) | (k >> 1 & 2) | (k >> 2 & 4))
                y = ty + ((k >> 1 & 1) | (k >> 2 & 2) | (k >> 3 & 4))
                r, g, b, a = px[y, 31 - x]
                out += u16((r >> 3) << 11 | (g >> 3) << 6 | (b >> 3) << 1 | (a > 127)) if a > 127 else b'\0\0'
    size = len(out)
    return bytes(out) + b'FLIM' + b'\xff\xfe' + u16(0x14) + u32(0x07020000) + u32(size + 0x28) + u32(1) + b'imag' + u32(0x10) + \
        u16(64) + u16(32) + u16(0x80) + bytes((7, 4)) + u32(size)


def lz11(b):  # runs of the same two bytes, the rest as it is
    out, p = bytearray(b'\x11' + u32(len(b))[:3]), 0
    while p < len(b):
        at = len(out)
        out.append(0)
        for bit in range(7, -1, -1):
            if p >= len(b):
                break
            n = 0
            while p >= 2 and p + n < len(b) and n < 16 and b[p + n] == b[p + n - 2]:
                n += 1
            if n >= 3:
                out[at] |= 1 << bit
                out += bytes(((n - 1) << 4, 1))
                p += n
            else:
                out.append(b[p])
                p += 1
    return bytes(out)


def garc():
    data, table = bytearray(), b''
    for n in range(N):
        z = lz11(flim(n))
        table += u32(1) + u32(len(data)) + u32(len(data) + len(z)) + u32(len(z))
        data += z + b'\xff' * (-len(z) % 4)
    otaf = b'OTAF' + u32(12 + 4 * N) + u32(N) + b''.join(u32(16 * i) for i in range(N))
    btaf = b'BTAF' + u32(12 + len(table)) + u32(N) + table
    bmif = b'BMIF' + u32(12) + u32(len(data))
    at = 0x24 + len(otaf) + len(btaf) + len(bmif)
    head = b'CRAG' + u32(0x24) + u32(0x0600FEFF) + u32(4) + u32(at) + u32(at + len(data))
    return head.ljust(0x24, b'\0') + otaf + btaf + bmif + data


def romfs(file):  # a/0/6/2, from its third level
    none, name = 0xFFFFFFFF, lambda s: u32(2 * len(s)) + s.encode('utf-16le') + b'\0' * (-2 * len(s) % 4)
    dirs = b''
    for i, s in enumerate(('', 'a', '0', '6')):
        child = len(dirs) + 0x18 + len(name(s)) - 4
        dirs += u32(0) + u32(none) + u32(child if i < 3 else none) + u32(0 if i == 3 else none) + u32(none) + name(s)
    files = u32(0) + u32(none) + u64(0) + u64(len(file)) + u32(none) + name('2')
    data = (0x28 + len(dirs) + len(files) + 15) // 16 * 16
    head = b''.join(map(u32, (0x28, 0x28, 0, 0x28, len(dirs), 0, 0, 0x28 + len(dirs), len(files), data)))
    return (head + dirs + files).ljust(data, b'\0') + file


def code():
    c = bytearray(random.Random(3).randbytes(0x200000))
    table, forms, extra = 0x180010, 0x190000, 808
    for s in range(808):
        c[table + 16 * s:table + 16 * s + 16] = u16(s) * 2 + bytes(12)
        many = {3: 2, 201: 28, 741: 4, 745: 3}.get(s, 0)
        if many:
            c[table + 16 * s + 4:table + 16 * s + 8] = u32(0x100000 + forms)
            c[table + 16 * s + 12:table + 16 * s + 14] = u16(many)
            for i in range(many):
                c[forms:forms + 2] = u16(s if i == 0 else extra)
                forms, extra = forms + 2, extra + (i > 0)
    return bytes(c)


def game(title):
    icon = b'SMDH' + bytes(4) + (('Essai %x' % (title & 0xFFFFFFFF)).encode('utf-16le').ljust(0x200, b'\0')) * 16
    sections, body, table = (('.code', code()), ('icon', icon.ljust(0x36C0, b'\0'))), b'', b''
    for name, data in sections:
        table += name.encode().ljust(8, b'\0') + u32(len(body)) + u32(len(data))
        body += data.ljust((len(data) + 511) // 512 * 512, b'\0')
    exefs = table.ljust(0x200, b'\0') + body
    files = bytes(0x1000) + romfs(garc())
    files = files.ljust((len(files) + 511) // 512 * 512, b'\0')
    ex = 0x200 + 0x800
    header = bytearray(0x200)
    header[0x100:0x104] = b'NCCH'
    header[0x104:0x108] = u32((ex + len(exefs) + len(files)) // 512)
    header[0x108:0x110] = header[0x118:0x120] = u64(title)
    header[0x112:0x114] = u16(2)
    header[0x180:0x184] = u32(0x400)
    header[0x18D], header[0x18F] = 3, 4  # a program, not encrypted
    header[0x1A0:0x1A8] = u32(ex // 512) + u32(len(exefs) // 512)
    header[0x1B0:0x1B8] = u32((ex + len(exefs)) // 512) + u32(len(files) // 512)
    more = bytearray(0x800)
    more[0:5] = b'essai'
    return bytes(header) + bytes(more) + exefs + files


open(sys.argv[2], 'wb').write(game(int(sys.argv[1], 16)))
