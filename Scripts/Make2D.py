"""Draws the pictures and writes the levels of the 2D templates (Runtime/assets/flat) and the 2D examples (Projects/Examples).
Needs Pillow. Run: python Scripts/Make2D.py"""
import math
import random
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parent.parent
flat, examples = root / 'Runtime/assets/flat', root / 'Projects/Examples'
digits = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+-'
P = {'.': None, 'k': 0x2b2438, 'w': 0xfff6e8, 'g': 0x6cc04a, 'G': 0x3f8f4f, 'l': 0xa8e05f, 'd': 0x8a5a3c, 'D': 0x6b4230, 'e': 0xa8744c, 's': 0x8d99a8, 'S': 0x667384, 'h': 0xb9c4cf,
     'y': 0xffc94d, 'Y': 0xe89a2c, 'r': 0xe8514a, 'R': 0xb0303c, 'b': 0x3f8be0, 'B': 0x2b62b0, 'c': 0x8fd8ff, 'f': 0xffcfa3, 'F': 0xe5a67a, 'p': 0x9b5fd0, 'P': 0x6f3ea3, 'o': 0xc98a4b, 'O': 0x9a6233}


def sheet(columns, rows, size=16):
    return Image.new('RGBA', (columns * size, rows * size))


def put(image, x, y, color, alpha=255):
    if color is not None and 0 <= x < image.width and 0 <= y < image.height:
        image.putpixel((x, y), (color >> 16, color >> 8 & 255, color & 255, alpha))


def draw(image, cell, rows, at=(0, 0)):
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            put(image, cell[0] * 16 + at[0] + x, cell[1] * 16 + at[1] + y, P[c])


def hero(image, i, legs, up=0, arms=0):
    head = ['...kkkkkk...', '..krrrrrrk..', '.krrrrrrrrk.', '.kkkkkkkkkkk', '.kffffffffk.', '.kffkffkffk.', '.kffkffkffk.', '.kfffffffFk.', '..kkkkkkkk..']
    body = [['..kbbbbbbk..', '.kfbbyybbfk.', '..kbbbbbbk..'], ['.kfbbbbbbfk.', '..kbbyybbk..', '..kbbbbbbk..']][arms]
    draw(image, (i, 0), head + body, (2, 1 - up))
    for x, y in legs:
        for a in range(3):
            put(image, i * 16 + x + a, 13 - up + y, P['B']), put(image, i * 16 + x + a, 14 - up + y, P['k'])


def art():
    flat.mkdir(parents=True, exist_ok=True)
    random.seed(4)
    h = sheet(8, 1)  # 0, 1 stand. 2 to 5 run. 6 rises. 7 falls.
    for i, (legs, up, arms) in enumerate([(((4, 1), (9, 1)), 0, 0), (((4, 1), (9, 1)), 0, 1), (((2, 0), (10, 1)), 1, 1), (((5, 1), (8, 1)), 0, 0), (((3, 1), (11, 0)), 1, 1), (((6, 1), (7, 1)), 0, 0),
                                          (((3, 1), (9, 0)), 1, 1), (((3, 0), (10, 0)), 1, 1)]):
        hero(h, i, legs, up, arms)
    h.save(flat / 'Hero.png')

    t = sheet(8, 4)
    def ground(cell, base, marks, seed):
        r = random.Random(seed)
        for y in range(16):
            for x in range(16):
                put(t, cell[0] * 16 + x, cell[1] * 16 + y, P[base])
        for _ in range(9):
            x, y, c = r.randrange(1, 14), r.randrange(1, 14), P[r.choice(marks)]
            for a in range(r.choice((2, 3))):
                put(t, cell[0] * 16 + x + a, cell[1] * 16 + y, c)
    for i in range(3):  # Grass on earth: left end, middle, right end.
        ground((i, 0), 'd', 'De', i)
        for x in range(16):
            deep = 4 + (x * 7 + i) % 3
            for y in range(deep):
                put(t, i * 16 + x, y, P['l' if y == 0 else 'g' if y < deep - 1 else 'G'])
        for y in range(16):
            if i != 1:
                put(t, i * 16 + (0 if i == 0 else 15), y, P['G' if y < 5 else 'D'])
    ground((3, 0), 'd', 'De', 11)
    ground((4, 0), 'd', 'sSD', 12)
    def bricks(cell, light, base, dark):
        for y in range(16):
            for x in range(16):
                line, shift = y // 4, (y // 4 % 2) * 4
                edge = y % 4 == 3 or (x + shift) % 8 == 7
                put(t, cell[0] * 16 + x, cell[1] * 16 + y, P[dark if edge else light if y % 4 == 0 else base])
    bricks((5, 0), 'h', 's', 'S')
    for y in range(6):  # A plank.
        for x in range(16):
            put(t, 96 + x, y, P['k' if y == 5 else 'e' if y == 0 else 'O' if x % 8 == 7 or y == 4 else 'o'])
    for x in range(16):  # Spikes.
        for y in range(16):
            high = 10 - abs(x % 8 - 3.5) * 2.6
            if 16 - y <= high + 1:
                put(t, 112 + x, y, P['h' if x % 8 < 4 else 'S'])
    draw(t, (0, 1), ['................'] * 7 + ['.....GGGG.......', '...GGggggGG.....', '..GgglgggggGGG..', '.GggggggglggggG.', '.GglggggggggggG.', 'GggggglggggglggG', 'GgggggggggggggGG', 'GGgglggggglggGGG', '.GGGGGGGGGGGGGG.'])
    draw(t, (1, 1), ['................'] * 8 + ['......rr........', '.....ryyr.......', '......rr...ww...', '.......G..wyyw..', '...l...G...ww...', '...G.l.G...G..l.', '..lG.G.G.l.G.lG.', '...GGG.GG.GG.G..'])
    draw(t, (2, 1), ['................'] * 11 + ['....l.....l.....', '.l..G..l..G...l.', '.G.lG..G..Gl..G.', '..GGG.GG.GGG.GG.', '..GGGGGGGGGGGGG.'])
    draw(t, (3, 1), ['................'] * 2 + ['.OOOOOOOOOOOOO..', '.OoooooooooooOO.', '.OoooooowoooooO.', '.OowwwwwwwooooO.', '.OowwwwwwwwoooO.', '.OowwwwwwwooooO.', '.OoooooowoooooO.', '.OOOOOOOOOOOOO..', '......OOO.......', '......OoO.......', '......OoO.......', '......OoO.......', '......OoO.......', '......OoO.......'])
    # From above: grass, flowers, path, water, wall, tree, floor, bush.
    for i, (base, marks) in enumerate((('g', 'lG'), ('g', 'lwyG'), ('F', 'ofO'), ('b', 'cB'))):
        ground((i, 2), base, marks, 20 + i)
    bricks((4, 2), 'h', 's', 'S')
    ground((5, 2), 'g', 'lG', 20)
    for y in range(16):
        for x in range(16):
            far = math.hypot(x - 7.5, y - 7.5)
            if far < 7.8:
                put(t, 80 + x, 32 + y, P['k' if far > 7 else 'l' if x + y < 11 and (x * 5 + y * 3) % 4 == 0 else 'G'])
    for y in range(16):
        for x in range(16):
            put(t, 96 + x, 32 + y, P['O' if y % 4 == 3 or (x + y // 4 * 5) % 16 == 0 else 'o'])
    t.save(flat / 'Tiles.png')

    t = sheet(7, 3)  # The first 3 x 3 go together for `edges`. Then steep slopes, `corners` in 2 x 2, gentle slopes, bricks and a plank.
    for cy in range(3):
        for cx in range(3):
            ground((cx, cy), 'd', 'De', 40 + cy * 3 + cx)
            for x in range(16):
                if cy == 0:
                    deep = 4 + (x * 7 + cx) % 3
                    for y in range(deep):
                        put(t, cx * 16 + x, y, P['l' if y == 0 else 'g' if y < deep - 1 else 'G'])
                if cy == 2:
                    put(t, cx * 16 + x, 47, P['D'])
            for y in range(16):
                if cx != 1:
                    put(t, cx * 16 + (0 if cx == 0 else 15), cy * 16 + y, P['G' if cy == 0 and y < 5 else 'D'])
    def slope(cell, seed, line):  # line: the empty pixels above the ground at x.
        ground(cell, 'd', 'De', seed)
        for x in range(16):
            top, deep = line(x), 5 + (x * 7) % 3
            for y in range(16):
                if y < top:
                    t.putpixel((cell[0] * 16 + x, cell[1] * 16 + y), (0, 0, 0, 0))
                elif y < top + deep:
                    put(t, cell[0] * 16 + x, cell[1] * 16 + y, P['l' if y == top else 'g' if y < top + deep - 1 else 'G'])
    slope((3, 0), 50, lambda x: 15 - x)
    slope((4, 0), 51, lambda x: x)
    for i in range(2):
        slope((3 + i, 1), 52 + i, lambda x: 15 - (x + i * 16) // 2)
        slope((3 + i, 2), 54 + i, lambda x: (x + i * 16) // 2)
    for i in range(4):  # Around a hole: the one at the upper left has its open corner at the lower right.
        cx, cy = 5 + i % 2, i // 2
        ground((cx, cy), 'd', 'De', 56 + i)
        for y in range(16):
            for x in range(16):
                a, b = (x if i % 2 else 15 - x), (y if i // 2 else 15 - y)  # From the open corner.
                if i // 2 and math.hypot(a, b) < 5.5:
                    put(t, cx * 16 + x, cy * 16 + y, P['l' if a + b == 0 else 'g' if math.hypot(a, b) < 4.3 else 'G'])
                elif a + b == 0:
                    put(t, cx * 16 + x, cy * 16 + y, P['D'])
    bricks((5, 2), 'h', 's', 'S')
    for y in range(6):
        for x in range(16):
            put(t, 96 + x, 32 + y, P['k' if y == 5 else 'e' if y == 0 else 'O' if x % 8 == 7 or y == 4 else 'o'])
    t.save(flat / 'Soil.png')

    c = sheet(4, 1)
    for i, wide in enumerate((5, 3.5, 1.2, 3.5)):
        for y in range(16):
            for x in range(16):
                far = math.hypot((x - 7.5) / wide * 5, y - 7.5)
                if far < 5.6:
                    put(c, i * 16 + x, y, P['Y' if far > 4.3 else 'w' if x - 7.5 < -wide * .3 and y < 7 else 'y'])
    c.save(flat / 'Coin.png')
    s = sheet(2, 1)
    draw(s, (0, 0), ['................'] * 5 + ['.....kkkkkk.....', '...kkppppppkk...', '..kpppppppppppk.', '.kpwkppppwkppPk.', '.kpwkppppwkppPk.', 'kppppppppppppPPk', 'kppppppppppppPPk', 'kpppppkkkppppPPk', 'kppppppppppPPPPk', 'kkPPPPPPPPPPPPkk', '.kkkkkkkkkkkkkk.'])
    draw(s, (1, 0), ['................'] * 8 + ['...kkkkkkkkkk...', '.kkppppppppppkk.', 'kppwkpppppwkppPk', 'kppwkpppppwkppPk', 'kpppppkkkppppPPk', 'kpppppppppppPPPk', 'kPPPPPPPPPPPPPPk', 'kkkkkkkkkkkkkkkk'])
    s.save(flat / 'Slime.png')
    b = sheet(1, 1)
    for y in range(16):
        for x in range(16):
            edge = x in (0, 15) or y in (0, 15)
            put(b, x, y, P['k' if edge else 'O' if x in (1, 2, 13, 14) or y in (1, 2, 13, 14) or abs(x - y) < 2 else 'o'])
    b.save(flat / 'Crate.png')
    f = sheet(2, 2)  # A flag, 1 x 2 m, two pictures.
    for i in range(2):
        for y in range(32):
            put(f, i * 16 + 3, y, P['S']), put(f, i * 16 + 4, y, P['h'])
        for x in range(10):
            wave = round(math.sin(x * .7 + i * math.pi))
            for y in range(8):
                put(f, i * 16 + 5 + x, 3 + y + wave, P['R' if y == 7 else 'r'])
    f.save(flat / 'Flag.png')
    g = sheet(1, 1)
    bars = [''.join('k' if x % 4 == 0 else 'h' if x % 4 == 1 else 's' if x % 4 == 2 else 'S' for x in range(16))] * 16
    bars[0] = bars[15] = 'k' * 16
    draw(g, (0, 0), bars)
    g.save(flat / 'Gate.png')

    for name, colors, base, waves, seed in (('Far hills', (0x9cc9ea, 0x8bbbe0), 52, ((14, 1, .3), (7, 3, 1.2)), 1), ('Near hills', (0x74b98e, 0x62a67d), 34, ((10, 2, 2), (5, 5, .4)), 2)):
        image = Image.new('RGBA', (256, 96))
        for x in range(256):
            high = base + sum(a * math.sin(2 * math.pi * n * x / 256 + p) for a, n, p in waves)
            for y in range(96):
                if 96 - y < high:
                    put(image, x, y, colors[0 if 96 - y > high - 3 or (x // 2 * 7 + y * 5) % 23 == 0 else 1])
        image.save(flat / f'{name}.png')
    image = Image.new('RGBA', (48, 20))
    for y in range(20):
        for x in range(48):
            if any(math.hypot(x - a, (y - b) * 1.1) < r for a, b, r in ((12, 13, 7), (22, 9, 9), (34, 12, 8))) and y < 17:
                put(image, x, y, 0xffffff if y < 13 else 0xdcecf8, 235)
    image.save(flat / 'Cloud.png')


class Map:
    def __init__(self):
        self.cells = {}

    def box(self, x, y, w, h, tile):
        for a in range(x, x + w):
            for b in range(y, y + h):
                self.cells[a, b] = tile + 1

    def ground(self, x, top, w, bottom):  # Grass on earth.
        self.box(x, bottom, w, top - bottom, 3)
        for a in range(x, x + w):
            self.cells[a, top - 1] = 1 + (0 if a == x else 2 if a == x + w - 1 else 1)
            for b in range(bottom, top - 1):
                if (a * 7 + b * 13) % 9 == 0:
                    self.cells[a, b] = 5

    def text(self):
        xs, ys = [k[0] for k in self.cells], [k[1] for k in self.cells]
        x0, y0, x1, y1 = min(xs), min(ys), max(xs), max(ys)
        code = lambda c: digits[c // 64] + digits[c % 64]
        return f'{x0} {y0} {x1 - x0 + 1} {y1 - y0 + 1} ' + ''.join(code(self.cells.get((x, y), 0)) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1))


class Level:
    def __init__(self, plane):
        self.plane, self.rows, self.parts, self.texts = plane, [], [], []

    def add(self, name, at=(0, 0), size=(1, 1), picture='', body=0, trigger=0, color=(1, 1, 1), model='@square', parent=-1, mass=1, parts=(), turn=0):
        i = len(self.rows)
        j = lambda *v: ' '.join(f'{x:g}' for x in v)
        self.rows.append((name, model, picture, f'{j(at[0], at[1], 0, 0, 0, turn, size[0], size[1], 1, *color)} 0 1 {body} {mass} 0.6 0 1 0 {parent} "" "" "" "" 0 0 0 1 1 "" "" 0 65535 {trigger}'))
        for k, part in enumerate(parts):
            kind, text, values = part[0], part[1] if len(part) > 2 else '', part[-1]
            self.parts.append(f'{i} {kind} {len(values)}' + ''.join(f' {a} {b:g}' for a, b in sorted(values.items())))
            if text:
                self.texts.append(f'{i} {k} "{text}"')
        return i

    def save(self, file, pictures):
        out = [f'LEVEL9 {len(self.rows)} 0.3 0.6 -1 3.4 60 0 0 0.4 0.24 0.43 0.71 0.73 0.8 0.9 0.29 0.27 0.25 ""']
        out += [f'"{n}" "{m}" "{pictures + p if p else ""}" {rest}' for n, m, p, rest in self.rows]
        out += ['ASSETS 0', f'COMPONENTS {len(self.parts)}', *self.parts, f'TEXTS {len(self.texts)}', *self.texts, f'PLANE {self.plane}']
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text('\n'.join(out) + '\n', encoding='utf-8', newline='\n')


def words(l, hint, done):
    hud = l.add('Hud', model='', parts=[('Canvas', {})])
    l.add('Coins', model='', parent=hud, parts=[('Text', 'Coins {taken 1}', dict(anchor_x=0, anchor_y=0, x=150, y=40, width=260, size=32))])
    l.add('Hint', model='', parent=hud, parts=[('Text', hint, dict(anchor_y=1, y=-36, width=1000, size=24, align=1))])
    end = l.add('End', model='', parts=[('Canvas', dict(channel=2, order=1))])
    l.add('End text', model='', parent=end, parts=[('Text', done, dict(anchor_y=.3, width=1000, height=80, size=56, align=1))])


def coin(l, n, x, y, need):
    l.add(f'Coin {n}', (x, y), picture='Coin.png', parts=[('Sprite', dict(columns=4)), ('SpriteAnimation', dict(first=0, last=3, speed=8)), ('CollectibleComponent', dict(channel=1, need=need, reach=.4))])


def platformer():
    l = Level(1)
    sky = dict(layer=-40, repeat_x=8)
    l.add('Far hills', (24, 4), (16, 6), 'Far hills.png', parts=[('Sprite', sky), ('Parallax', dict(x=.8, y=.8))])
    l.add('Near hills', (24, 2), (16, 6), 'Near hills.png', parts=[('Sprite', dict(sky, layer=-30)), ('Parallax', dict(x=.5, y=.6))])
    for n, (x, y, far) in enumerate(((6, 9, .7), (17, 11, .75), (31, 9.5, .7), (45, 11, .72))):
        l.add(f'Cloud {n + 1}', (x, y), (3, 1.25), 'Cloud.png', parts=[('Sprite', dict(layer=-35)), ('Parallax', dict(x=far, y=.7))])
    m = Map()
    m.box(-1, -4, 1, 18, 5)
    m.ground(0, 0, 15, -4), m.ground(18, 0, 13, -4), m.ground(21, 2, 6, 0), m.ground(37, 0, 23, -4)
    m.box(60, -4, 1, 18, 5)
    m.box(6, 2, 3, 1, 5), m.box(11, 4, 3, 1, 5), m.box(41, 2, 3, 1, 5), m.box(46, 4, 4, 1, 5), m.box(53, 4, 2, 10, 5)
    look = dict(columns=8, rows=4)
    l.add('Ground', picture='Tiles.png', body=1, parts=[('Tiles', m.text(), look)])
    d = Map()
    for x, y, tile in ((2, 0, 11), (4, 0, 8), (9, 0, 9), (12, 0, 10), (19, 0, 10), (23, 2, 9), (25, 2, 8), (29, 0, 10), (38, 0, 9), (44, 0, 8), (52, 0, 10), (57, 0, 9)):
        d.box(x, y, 1, 1, tile)
    l.add('Plants', picture='Tiles.png', parts=[('Tiles', d.text(), dict(look, layer=-1))])
    l.add('Spikes', (49, .25), (4, .5), 'Tiles.png', body=1, trigger=1, color=(1, 1, 1), parts=[('Hurt', {}), ('Sprite', dict(columns=8, rows=4, frame=7, opacity=0))])
    s = Map()
    s.box(47, 0, 4, 1, 7)
    l.add('Spike pictures', picture='Tiles.png', parts=[('Tiles', s.text(), look)])
    l.add('Lift', (32.5, -.2), (3, .4), body=1, color=(.86, .6, .35), parts=[('Sprite', {}), ('Move', dict(x=3, y=0, seconds=2.5, wait=.6))])
    l.add('Crate 1', (28.5, .5), picture='Crate.png', body=2, mass=8, parts=[('Sprite', {})])
    l.add('Crate 2', (28.5, 1.5), picture='Crate.png', body=2, mass=8, parts=[('Sprite', {})])
    l.add('Slime', (39.5, .5), picture='Slime.png', body=1, trigger=1, parts=[('Sprite', dict(columns=2)), ('SpriteAnimation', dict(first=0, last=1, speed=4)), ('Move', dict(x=5, y=0, seconds=3, wait=0)), ('Hurt', {})])
    coins = ((7.5, 3.6), (12.5, 5.6), (24, 3.6), (28.5, 3.4), (42.5, 3.6), (48, 5.6))
    for n, (x, y) in enumerate(coins):
        coin(l, n + 1, x, y, len(coins))
    l.add('Checkpoint', (37.5, 1), (1, 2), 'Flag.png', body=1, trigger=1, color=(.6, .8, 1), parts=[('Sprite', dict(columns=2)), ('SpriteAnimation', dict(first=0, last=1, speed=3)), ('Checkpoint', {})])
    l.add('Gate', (54, 2), (1, 4), 'Gate.png', body=1, parts=[('Sprite', {}), ('Move', dict(x=0, y=3.8, seconds=1.2, channel=1))])
    l.add('Goal', (58, 1), (1, 2), 'Flag.png', body=1, trigger=1, parts=[('Sprite', dict(columns=2)), ('SpriteAnimation', dict(first=0, last=1, speed=5)), ('Switch', dict(channel=2, stay=1))])
    l.add('Player', (3, .5), picture='Hero.png', parts=[
        ('Sprite', dict(columns=8, face=1)), ('SpriteAnimation', dict(first=0, last=1, speed=2, when=1)), ('SpriteAnimation', dict(first=2, last=5, speed=12, when=2)),
        ('SpriteAnimation', dict(first=6, last=6, when=3)), ('SpriteAnimation', dict(first=7, last=7, when=4)), ('Player2D', dict(height=.9, width=.6)),
        ('Camera2D', dict(size=11, left=-1, right=61, bottom=-3, top=14))])
    words(l, 'A and D: run     Space: jump     Find all 6 coins to open the gate', 'You did it!')
    return l


def above():
    l = Level(2)
    r = random.Random(3)
    m = Map()
    for x in range(-12, 13):
        for y in range(-9, 10):
            m.box(x, y, 1, 1, 17 if r.random() < .08 else 16)
    m.box(-9, -1, 19, 2, 18), m.box(-1, -6, 2, 13, 18), m.box(5, 3, 5, 4, 22)
    look = dict(columns=8, rows=4)
    l.add('Floor', picture='Tiles.png', parts=[('Tiles', m.text(), dict(look, layer=-10))])
    w = Map()
    for x in range(-13, 14):
        w.box(x, -10, 1, 1, 21), w.box(x, 10, 1, 1, 21)
    for y in range(-10, 11):
        w.box(-13, y, 1, 1, 21), w.box(13, y, 1, 1, 21)
    w.box(4, 2, 7, 1, 20), w.box(4, 7, 7, 1, 20), w.box(4, 2, 1, 6, 20), w.box(10, 2, 1, 6, 20)
    del w.cells[7, 2]
    w.box(-9, 3, 5, 4, 19)
    for x, y in ((-5, -5), (-7, -4), (3, -6), (8, -5), (-3, 7), (-10, -7)):
        w.box(x, y, 1, 1, 21)
    l.add('Walls', picture='Tiles.png', body=1, parts=[('Tiles', w.text(), look)])
    l.add('Gate', (7.5, 2.5), (1, 1), 'Gate.png', body=1, parts=[('Sprite', {}), ('Move', dict(x=1, y=0, seconds=.8, channel=1))])
    for n, (x, y) in enumerate(((-3, -3), (-2, 3.5), (3.5, -3.5))):
        l.add(f'Crate {n + 1}', (x, y), picture='Crate.png', body=2, mass=6, parts=[('Sprite', {})])
    l.add('Slime', (2.5, 4.5), picture='Slime.png', body=1, trigger=1, parts=[('Sprite', dict(columns=2)), ('SpriteAnimation', dict(first=0, last=1, speed=4)), ('Move', dict(x=0, y=-4, seconds=2.5, wait=0)), ('Hurt', {})])
    coins = ((-10.5, 8.5), (-8.5, -5.5), (10.5, -7.5), (1.5, 8.5))
    for n, (x, y) in enumerate(coins):
        coin(l, n + 1, x, y, len(coins))
    l.add('Goal', (7.5, 5.5), (1, 2), 'Flag.png', body=1, trigger=1, parts=[('Sprite', dict(columns=2)), ('SpriteAnimation', dict(first=0, last=1, speed=5)), ('Switch', dict(channel=2, stay=1))])
    l.add('Player', (0, 0), picture='Hero.png', parts=[
        ('Sprite', dict(columns=8, face=1)), ('SpriteAnimation', dict(first=0, last=1, speed=2, when=1)), ('SpriteAnimation', dict(first=2, last=5, speed=10, when=2)),
        ('Player2D', dict(speed=5, height=.7, width=.7)), ('Camera2D', dict(size=11, offset_y=0, left=-13, right=14, bottom=-10, top=11, red=.25, green=.45, blue=.3))])
    words(l, 'W A S D: walk     Push the crates     Find all 4 coins to open the house', 'You did it!')
    return l


art()
for name, level in (('Platformer', platformer()), ('Above', above())):
    level.save(flat / f'{name}.level', '')
    level.save(examples / f'Levels/{name}.level', '../../../Runtime/assets/flat/')
