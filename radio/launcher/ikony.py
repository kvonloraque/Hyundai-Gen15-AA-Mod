"""Icons of our own screens (launcher and music player), drawn here from simple shapes: writes nav_ico.h. Own drawings, no Hyundai/LG/Google/Apple graphics.
64x64, four levels (0 = nothing ... 3 = full), runs of equal pixels row after row: one byte = level << 6 | length - 1. nav_ui.h draws them in the colours
of the look, 64 or 32 pixels high. Usage: python ikony.py [picture.png]"""
import math, sys
from pathlib import Path
from PIL import Image, ImageDraw
K = 8                                                                            # drawn eight times larger, then averaged


class Pen:
    def __init__(self): self.im = Image.new('L', (64 * K, 64 * K)); self.d = ImageDraw.Draw(self.im)
    def dot(self, x, y, r, c=255): self.d.ellipse([(x - r) * K, (y - r) * K, (x + r) * K, (y + r) * K], fill=c); return self
    def line(self, w, *p, c=255):
        for (x, y), (u, v) in zip(p, p[1:]):
            n = math.hypot(u - x, v - y) or 1; a, b = (v - y) / n * w / 2, (x - u) / n * w / 2
            self.d.polygon([(q * K, s * K) for q, s in ((x + a, y + b), (u + a, v + b), (u - a, v - b), (x - a, y - b))], fill=c)
        for x, y in p: self.dot(x, y, w / 2, c)
        return self
    def fill(self, *p, r=0):
        self.d.polygon([(x * K, y * K) for x, y in p], fill=255); return self.line(r * 2, *p, p[0]) if r else self
    def box(self, l, t, r, b, rad, w=0): self.d.rounded_rectangle([l * K, t * K, r * K, b * K], rad * K, fill=None if w else 255, outline=255 if w else None, width=int(w * K)); return self
    def arc(self, x, y, r, a, b, w):
        self.d.arc([(x - r - w / 2) * K, (y - r - w / 2) * K, (x + r + w / 2) * K, (y + r + w / 2) * K], a, b, fill=255, width=int(w * K))
        for q in (a, b): self.dot(x + r * math.cos(math.radians(q)), y + r * math.sin(math.radians(q)), w / 2)
        return self


def gear():
    p = Pen()
    for i in range(8): a = math.pi * i / 4 + math.pi / 8; p.line(10, (32 + 15 * math.cos(a), 32 + 15 * math.sin(a)), (32 + 23 * math.cos(a), 32 + 23 * math.sin(a)))
    return p.dot(32, 32, 20).dot(32, 32, 9, 0)


ICONS = {
    'phone': Pen().box(17, 3, 47, 61, 7, 5).line(4, (28, 52), (36, 52)),
    'note': Pen().dot(17, 49, 8.5).dot(46, 43, 8.5).line(5, (23, 49), (23, 14)).line(5, (52, 43), (52, 8)).fill((22, 13), (53, 6), (53, 16), (22, 23), r=1),
    'speaker': Pen().fill((6, 25), (17, 25), (31, 12), (31, 52), (17, 39), (6, 39), r=2).arc(31, 32, 13, -42, 42, 5).arc(31, 32, 24, -42, 42, 5),
    'radio': Pen().box(5, 21, 59, 57, 7, 5).line(4.5, (14, 20), (46, 6)).dot(43, 39, 8.5).line(4, (15, 33), (28, 33)).line(4, (15, 41), (28, 41)),
    'gear': gear(),
    'back': Pen().line(6.5, (54, 32), (11, 32)).line(6.5, (29, 13), (10, 32), (29, 51)),
    'bt': Pen().line(5, (17, 18), (46, 45), (32, 58), (32, 6), (46, 19), (17, 46)),
    'mixer': Pen().line(4.5, (13, 7), (13, 57)).line(4.5, (32, 7), (32, 57)).line(4.5, (51, 7), (51, 57)).dot(13, 41, 8).dot(32, 20, 8).dot(51, 36, 8),
    # the music player
    'home': Pen().box(7, 7, 29, 29, 5).box(35, 7, 57, 29, 5).box(7, 35, 29, 57, 5).box(35, 35, 57, 57, 5),
    'play': Pen().fill((19, 11), (52, 32), (19, 53), r=4),
    'pause': Pen().box(14, 8, 27, 56, 4).box(37, 8, 50, 56, 4),
    'next': Pen().fill((11, 13), (38, 32), (11, 51), r=3.5).box(45, 9, 54, 55, 3.5),
    'prev': Pen().fill((53, 13), (26, 32), (53, 51), r=3.5).box(10, 9, 19, 55, 3.5),
    'shuffle': Pen().line(5, (6, 18), (17, 18), (42, 46), (55, 46)).line(5, (6, 46), (17, 46), (25, 37)).line(5, (34, 27), (42, 18), (55, 18)).line(5, (48, 10), (56, 18), (48, 26)).line(5, (48, 38), (56, 46), (48, 54)),
    'repeat': Pen().line(5, (10, 31), (10, 19), (54, 19)).line(5, (45, 9), (55, 19), (45, 29)).line(5, (54, 33), (54, 45), (10, 45)).line(5, (19, 35), (9, 45), (19, 55)),
    'folder': Pen().line(5, (7, 14), (24, 14), (30, 21), (57, 21), (57, 52), (7, 52), (7, 14)),
    'stick': Pen().box(16, 22, 48, 61, 6, 5).line(4.5, (23, 22), (23, 5), (41, 5), (41, 22)),
    'copy': Pen().line(6, (32, 6), (32, 40)).line(6, (18, 27), (32, 41), (46, 27)).line(5.5, (9, 43), (9, 57), (55, 57), (55, 43)),
    'card': Pen().line(5, (14, 6), (40, 6), (52, 18), (52, 58), (12, 58), (12, 6)).line(4.5, (22, 14), (22, 24)).line(4.5, (32, 14), (32, 24)).line(4.5, (42, 20), (42, 26)),
    'up': Pen().line(8, (12, 43), (32, 22), (52, 43)),
    'down': Pen().line(8, (12, 21), (32, 42), (52, 21)),
    'list': Pen().dot(10, 15, 4.5).dot(10, 32, 4.5).dot(10, 49, 4.5).line(6, (24, 15), (56, 15)).line(6, (24, 32), (56, 32)).line(6, (24, 49), (56, 49)),
}


def levels(p): return bytes(min(3, (v * 3 + 127) // 255) for v in p.im.resize((64, 64), Image.BOX).tobytes())


def pack(b):
    out = []; i = 0
    while i < len(b):
        n = 1
        while i + n < len(b) and b[i + n] == b[i] and n < 64: n += 1
        out.append(b[i] << 6 | n - 1); i += n
    return bytes(out)


def unpack(q): return b''.join(bytes([v >> 6]) * ((v & 63) + 1) for v in q)


if __name__ == '__main__':
    rows = ['/* Made by ikony.py: own drawings, 64x64, level << 6 | run - 1. */']; total = 0
    for n, p in ICONS.items():
        b = levels(p); q = pack(b); assert unpack(q) == b and len(b) == 4096; total += len(q); rows.append(f'static const BYTE ico_{n}[]={{' + ','.join(map(str, q)) + '};')
        print(n, len(q))
    (Path(__file__).parent / 'nav_ico.h').write_text('\n'.join(rows) + '\n', encoding='ascii', newline='\n'); print('all', total)
    if sys.argv[1:]:
        s = Image.new('L', (8 * 80, 3 * 80), 30)
        for i, p in enumerate(ICONS.values()): s.paste(Image.frombytes('L', (64, 64), bytes(30 + v * 75 for v in levels(p))), (i % 8 * 80 + 8, i // 8 * 80 + 8))
        s.resize((1280, 480), Image.NEAREST).save(sys.argv[1])
