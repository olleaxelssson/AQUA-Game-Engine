"""Makes the plants and textures of Projects/Vegetation. The leaves and the bark come from photos of Poly Haven (CC0), the shapes are made here.

    python Scripts/MakePlants.py <folder with the sources> [folder of the result] [only these, with commas]

The sources are downloaded once and checked against the MD5 of Poly Haven. The same seed gives the same plants. See
Docs/Vegetation/README.md. Needs numpy and Pillow.
"""
import hashlib, json, math, os, struct, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, ImageDraw

MODELS = {"shrub_01": "Alpha", "shrub_03": "Alpha", "fern_02": "Alpha", "fir_tree_01": "twig_alpha"}
BARKS = {"tree_bark_03": "beech", "pine_bark": "pine"}
UP = np.array([0., 1, 0])
unit = lambda v: v / max(np.linalg.norm(v), 1e-9)
ease = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(min(max((x - a) / (b - a), 0), 1))


# ---------------------------------------------------------------- sources
def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "texture-import/1.0"}), timeout=120).read()


def download(folder):
    about, jobs = {}, []
    for name in [*MODELS, *BARKS]:
        home = os.path.join(folder, name)
        os.makedirs(home, exist_ok=True)
        info = os.path.join(home, "about.json")
        if not os.path.exists(info):
            json.dump({"info": json.loads(get(f"https://api.polyhaven.com/info/{name}")), "files": json.loads(get(f"https://api.polyhaven.com/files/{name}"))}, open(info, "w"))
        data = json.load(open(info))
        files = data["files"]
        pick = {"color": ("Diffuse", "twig_diff"), "normal": ("nor_gl", "twig_nor_gl"), "alpha": ("Alpha", "twig_alpha"), "surface": ("arm", "twig_arm")}
        about[name] = {"page": f"https://polyhaven.com/a/{name}", "license": "CC0", "authors": sorted(data["info"]["authors"]), "files": {}}
        for part, keys in pick.items():
            key = next((k for k in keys if k in files), None)
            if key and not (part == "alpha" and name in BARKS):
                f = files[key]["2k"].get("png") or files[key]["2k"]["jpg"]
                about[name]["files"][part] = {"url": f["url"], "md5": f["md5"]}
                jobs.append((os.path.join(home, part + os.path.splitext(f["url"])[1]), f))

    def one(job):
        path, f = job
        if os.path.exists(path) and hashlib.md5(open(path, "rb").read()).hexdigest() == f["md5"]:
            return
        data = get(f["url"])
        if hashlib.md5(data).hexdigest() != f["md5"]:
            raise SystemExit("Wrong MD5: " + f["url"])
        open(path, "wb").write(data)
    with ThreadPoolExecutor(8) as pool:
        list(pool.map(one, jobs))
    return about


def source(folder, name, part):  # 0 to 1, height x width x 3, or x 1 for alpha.
    base = os.path.join(folder, name, part)
    a = np.asarray(Image.open(next(base + e for e in (".png", ".jpg") if os.path.exists(base + e)))).astype(np.float32)
    a /= 65535 if a.max() > 255 else 255
    a = a[..., None] if a.ndim == 2 else a
    return a[..., :1] if part == "alpha" else np.repeat(a, 3, 2) if a.shape[2] == 1 else a[..., :3]


def save(path, a):
    im = Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8))
    im.save(path, **({"quality": 92, "subsampling": 0} if path.endswith("jpg") else {"optimize": True}))
    print(os.path.basename(path), a.shape)


def spread(color, alpha, rounds=48):  # Dilation: what is see-through gets the color beside it, so that smaller sizes have no dark edge.
    have = alpha[..., 0] > .35
    c = np.where(have[..., None], color, 0)
    for _ in range(rounds):
        n, s = np.zeros(have.shape, np.float32), np.zeros_like(c)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            m = np.roll(have, (dy, dx), (0, 1))
            n += m; s += np.roll(c, (dy, dx), (0, 1)) * m[..., None]
        new = ~have & (n > 0)
        c[new] = s[new] / n[new, None]
        have |= new
    mean = color[alpha[..., 0] > .5].mean(0)
    return np.where(have[..., None], c, mean)


# Rectangles in the pictures: left, top, right, bottom, with the stalk at the bottom.
# The outline of each leaf, in 700ths of the picture, with its stalk last: beside it are stretched pixels that belong to no leaf.
SERRATED = [[(400, 8), (440, 45), (462, 100), (482, 190), (470, 215), (420, 246), (404, 246), (345, 222), (306, 190), (318, 140), (335, 90), (365, 45), (410, 246)],
            [(550, 88), (590, 118), (606, 150), (619, 186), (600, 208), (580, 230), (570, 230), (530, 203), (519, 185), (523, 150), (535, 110), (575, 230)],
            [(235, 284), (275, 325), (302, 375), (332, 440), (320, 462), (295, 480), (258, 530), (250, 530), (215, 508), (165, 468), (143, 440), (160, 390), (175, 345), (205, 312), (254, 530)],
            [(600, 274), (630, 325), (640, 370), (650, 415), (630, 450), (578, 488), (568, 488), (520, 455), (496, 425), (510, 385), (540, 325), (575, 295), (573, 488)]]
HEART = [[(115, 216), (165, 260), (205, 320), (218, 370), (205, 405), (175, 412), (130, 424), (122, 424), (75, 420), (30, 395), (20, 365), (40, 310), (80, 255), (127, 424)],
         [(265, 84), (310, 110), (340, 145), (358, 190), (345, 220), (315, 230), (298, 230), (270, 243), (250, 238), (230, 215), (221, 185), (225, 140), (250, 110), (294, 230)],
         [(365, 264), (395, 300), (412, 345), (408, 370), (395, 382), (375, 386), (355, 384), (330, 375), (322, 345), (335, 305), (372, 386)],
         [(412, 423), (470, 455), (505, 500), (525, 560), (510, 600), (480, 618), (440, 626), (430, 626), (370, 618), (338, 590), (333, 555), (350, 505), (395, 445), (435, 626)]]
FIR = [(.185, .04, .425, .33), (.65, .035, .91, .38), (.305, .40, .645, .85), (.635, .45, .91, .885)]
FERN = [(.085, .10, .235, .93), (.315, .015, .465, .78), (.71, .11, .85, .90)]


def twigs(folder, out):
    """leaves: four twigs in one picture of 2048. Above left and right: serrated leaves, below: heart-shaped ones."""
    size, cell = 2048, 1024
    color, normal, rough, alpha = np.zeros((size, size, 3), np.float32), np.tile(np.float32([.5, .5, 1]), (size, size, 1)), np.full((size, size, 1), .7, np.float32), np.zeros((size, size, 1), np.float32)
    r = np.random.default_rng(4)
    for k, (name, rects) in enumerate([("shrub_01", SERRATED), ("shrub_01", SERRATED), ("shrub_03", HEART), ("shrub_03", HEART)]):
        c, n, a, s = (source(folder, name, p) for p in ("color", "normal", "alpha", "surface"))
        ox, oy = k % 2 * cell, k // 2 * cell
        bend = r.uniform(-.12, .12)
        stem = lambda t: np.array([cell * (.5 + bend * math.sin(t * 2.6)), cell * (.985 - .80 * t)])

        cut = []
        for shape in rects:
            q = np.array(shape, float) * c.shape[0] / 700
            foot, q = q[-1], q[:-1]
            im = Image.new("L", c.shape[1::-1])
            ImageDraw.Draw(im).polygon([tuple(p) for p in q], fill=255)
            half = max(foot[0] - q[:, 0].min(), q[:, 0].max() - foot[0])
            x0, x1, y0, y1 = int(max(foot[0] - half, 0)), int(foot[0] + half), int(q[:, 1].min()), int(foot[1]) + 1
            cut.append(np.concatenate([c, n, a * (np.asarray(im)[..., None] > 0), s[..., 1:2]], 2)[y0:y1, x0:x1])

        def put(at, angle, long_, layers):
            h, w = layers.shape[:2]
            scale, ca, sa = long_ / h, math.cos(angle), math.sin(angle)
            box = int(long_ * 1.3)
            px, py = np.meshgrid(np.arange(int(at[0]) - box, int(at[0]) + box), np.arange(int(at[1]) - box, int(at[1]) + box))
            dx, dy = px - at[0], py - at[1]
            u, v = (dx * ca + dy * sa) / scale + w / 2, (-dx * sa + dy * ca) / scale + h  # Its stalk is at the bottom of the rectangle.
            ok = (u >= 0) & (v >= 0) & (u < w - 1) & (v < h - 1) & (px >= 2) & (py >= 2) & (px < cell - 2) & (py < cell - 2)
            got = layers[v[ok].astype(int), u[ok].astype(int)]
            keep = got[:, 6] > .5
            X, Y, got = px[ok][keep] + ox, py[ok][keep] + oy, got[keep]
            shade = r.uniform(.62, 1.2) * np.array([r.uniform(.93, 1.1), 1, r.uniform(.85, 1.05)])
            color[Y, X], alpha[Y, X, 0], rough[Y, X, 0] = got[:, :3] * shade, 1, got[:, 7]
            nx, ny = got[:, 3] * 2 - 1 + r.uniform(-.18, .18), got[:, 4] * 2 - 1 + r.uniform(-.18, .18)
            normal[Y, X] = np.stack([(nx * ca + ny * sa) * .5 + .5, (ny * ca - nx * sa) * .5 + .5, got[:, 5]], 1)

        def line(points, wide):
            for a_, b_ in zip(points, points[1:]):
                for t in np.linspace(0, 1, int(np.linalg.norm(b_ - a_)) + 2):
                    p, w = a_ + (b_ - a_) * t, max(wide, 1.5)
                    x0, y0 = int(p[0] - w / 2), int(p[1] - w / 2)
                    ys, xs = slice(oy + max(y0, 2), oy + max(int(p[1] + w / 2), 3)), slice(ox + max(x0, 2), ox + max(int(p[0] + w / 2), 3))
                    color[ys, xs], alpha[ys, xs, 0] = (.27, .22, .13), 1
        order = []
        for j, t in enumerate(np.linspace(.12, .80, 7)):  # Smaller twigs on the sides, with leaves on both of theirs, and air between them.
            a0 = (1 if j % 2 else -1) * r.uniform(.75, 1.1)
            way, long_ = np.array([math.sin(a0), -math.cos(a0)]), cell * (.40 - .22 * t) * r.uniform(.85, 1.08)
            tip = stem(t) + way * long_
            line([stem(t), tip], 5)
            n = int(long_ / cell / .052)
            order += [(stem(t) + (tip - stem(t)) * (i + 1.4) / (n + 1), a0 + (1 if i % 2 else -1) * r.uniform(.6, 1.1), r.uniform(.082, .118)) for i in range(n)] + [(tip, a0, .115)]
        line([stem(t) for t in np.linspace(0, 1, 14)], 8)
        order += [(stem(t), (1 if i % 2 else -1) * r.uniform(.6, 1.1), r.uniform(.085, .12)) for i, t in enumerate(np.linspace(.62, .98, 7))] + [(stem(1), r.uniform(-.2, .2), .125)]
        r.shuffle(order)
        for at, angle, long_ in order:
            put(np.asarray(at, float), float(angle), float(long_) * cell, cut[r.integers(len(cut))])
    mask = alpha[..., 0] > .5
    color[:, :] *= np.where(np.arange(size)[:, None, None] < cell, np.float32([.80, .92, .80]), np.float32([.66, .92, .85]))
    save(f"{out}/leaves-color.png", np.concatenate([spread(color, alpha), alpha], 2))
    save(f"{out}/leaves-normal.png", spread(normal, alpha))
    save(f"{out}/leaves-surface.jpg", np.concatenate([np.ones_like(rough), np.where(mask[..., None], rough, .7), np.zeros_like(rough)], 2))


def cards(folder, out):
    half = lambda a: a.reshape(1024, 2, 1024, 2, -1).mean((1, 3))
    for name, to in (("fir_tree_01", "needles"), ("fern_02", "fern")):
        c, n, a, s = (half(source(folder, name, p)) for p in ("color", "normal", "alpha", "surface"))
        if to == "needles":
            a[:, :180] = 0
        save(f"{out}/{to}-color.png", np.concatenate([spread(c, a), a], 2))
        save(f"{out}/{to}-normal.png", n)
        save(f"{out}/{to}-surface.jpg", np.concatenate([np.ones_like(s[..., :1]), s[..., 1:2], np.zeros_like(s[..., :1])], 2))
    for name, to in BARKS.items():
        c, n, s = (half(source(folder, name, p)) for p in ("color", "normal", "surface"))
        save(f"{out}/{to}-bark-color.jpg", c), save(f"{out}/{to}-bark-normal.png", n)
        save(f"{out}/{to}-bark-surface.jpg", np.concatenate([s[..., :2], np.zeros_like(s[..., :1])], 2))
    color, normal = blade_maps()
    save(f"{out}/blade-color.png", color)
    save(f"{out}/blade-normal.png", normal)


def blade_maps():
    # A blade: veins along it and a middle rib. Its colors come from the corners.
    x = (np.arange(64) + .5) / 64
    r = np.random.default_rng(2)
    veins = .5 + .5 * np.sin(x * 2 * math.pi * 9)
    along = np.repeat(np.repeat(r.uniform(.9, 1, 32), 8)[:, None], 64, 1)
    tone = (.84 + .10 * veins + .12 * np.exp(-((x - .5) / .05) ** 2))[None] * along
    slope = np.cos(x * 2 * math.pi * 9) * .22 + (x - .5) * -.9 + np.sign(x - .5) * np.exp(-((x - .5) / .06) ** 2) * .5
    n = np.stack([-slope, np.zeros(64), np.ones(64)], 1); n /= np.linalg.norm(n, axis=1, keepdims=True)
    return np.repeat(tone[..., None], 3, 2), np.repeat((n * .5 + .5)[None], 256, 0)


# ---------------------------------------------------------------- shapes
class Mesh:
    def __init__(self):
        self.p, self.n, self.uv, self.c, self.i = [], [], [], [], []

    def add(self, points, normals, uvs, colors, triangles):
        at = len(self.p)
        self.p += list(points); self.n += list(normals); self.uv += list(uvs); self.c += [(*c, 1.0)[:4] for c in colors]
        self.i += [at + k for k in triangles]

    def tube(self, line, radius, around, turns, color, meters=1.2, bumps=None):
        line, up, along, ring = np.asarray(line, float), np.array([.31, .2, .9]), 0., []
        pts, nrm, uv, col = [], [], [], []
        for k, c in enumerate(line):
            ahead = unit(line[min(k + 1, len(line) - 1)] - line[max(k - 1, 0)])
            x = unit(np.cross(ahead, up) if abs(ahead @ up) < .95 else np.cross(ahead, [1., 0, 0]))
            up = np.cross(x, ahead); y = up
            along += np.linalg.norm(c - line[k - 1]) / meters if k else 0
            for b in range(around + 1):
                s = 2 * math.pi * (b % around) / around
                way = x * math.cos(s) + y * math.sin(s)
                pts.append(c + way * radius[k] * (1 + (bumps(k, s) if bumps else 0)))
                nrm.append(way); uv.append((turns * b / around, -along)); col.append(color(k, s) if callable(color) else color)
        tri = []
        w = around + 1
        for k in range(len(line) - 1):
            for b in range(around):
                i = k * w + b
                tri += [i, i + 1, i + w, i + 1, i + w + 1, i + w]
        self.add(pts, nrm, uv, col, tri)

    def ribbon(self, line, wide, side, color, u=(0., 1.), v=(1., 0.), bend=.35, normal=None):  # bend: its two edges point apart, as a round leaf.
        line = np.asarray(line, float)
        pts, nrm, uv, col = [], [], [], []
        last = len(line) - 1
        for k, c in enumerate(line):
            ahead = unit(line[min(k + 1, last)] - line[max(k - 1, 0)])
            s = side[k] if isinstance(side, list) else side
            s = unit(s - ahead * (s @ ahead))
            n = unit(np.cross(s, ahead)) if normal is None else normal(c, unit(np.cross(s, ahead)))
            t = k / last
            vv = v[0] + (v[1] - v[0]) * t
            ends = [(0, .5)] if k == last and wide[k] <= 0 else [(-1, u[0]), (1, u[1])]
            for e, uu in ends:
                pts.append(c + s * e * wide[k]); nrm.append(unit(n + s * e * bend)); uv.append((uu if len(ends) == 2 else (u[0] + u[1]) / 2, vv)); col.append(color(t))
        tri = []
        for k in range(last):
            i = 2 * k
            tri += [i, i + 1, i + 2] if len(pts) - i == 3 else [i, i + 1, i + 2, i + 1, i + 3, i + 2]
        self.add(pts, nrm, uv, col, tri)

    def count(self):
        return len(self.i) // 3


def glb(path, meshes):  # name to Mesh. The colors are linear, in 16 bits. The engine keeps whole leaves in its simpler levels, see gltfSays.
    data, views, access, out = b"", [], [], []

    def put(a, kind, target, form, normalized=False, ends=False):
        nonlocal data
        data += b"\0" * (-len(data) % 4)
        views.append({"buffer": 0, "byteOffset": len(data), "byteLength": a.nbytes, "target": target})
        access.append({"bufferView": len(views) - 1, "componentType": form, "count": len(a), "type": kind} | ({"normalized": True} if normalized else {}) | ({"min": a.min(0).tolist(), "max": a.max(0).tolist()} if ends else {}))
        data += a.tobytes()
        return len(access) - 1
    for name, m in meshes.items():
        a = {"POSITION": put(np.array(m.p, np.float32), "VEC3", 34962, 5126, ends=True), "NORMAL": put(np.array(m.n, np.float32), "VEC3", 34962, 5126),
             "TEXCOORD_0": put(np.array(m.uv, np.float32), "VEC2", 34962, 5126),
             "COLOR_0": put((np.clip(np.array(m.c), 0, 1) * 65535 + .5).astype(np.uint16), "VEC4", 34962, 5123, True)}
        out.append({"name": name, "primitives": [{"attributes": a, "indices": put(np.array(m.i, np.uint32), "SCALAR", 34963, 5125)}]} | ({"extras": {"aqua_vegetation": "leaves"}} if name == "leaves" else {}))
    j = json.dumps({"asset": {"version": "2.0", "generator": "MakePlants.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(out)))}], "nodes": [{"mesh": k, "name": m["name"]} for k, m in enumerate(out)],
                    "meshes": out, "buffers": [{"byteLength": len(data)}], "bufferViews": views, "accessors": access}).encode()
    j += b" " * (-len(j) % 4); data += b"\0" * (-len(data) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(data)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(data), 0x004E4942) + data)
    high = max(np.array(m.p)[:, 1].max() for m in meshes.values())
    print(f"{os.path.basename(path):24}{high:6.2f} m", {n: m.count() for n, m in meshes.items()}, len(data) // 1024, "KB")


def turned(v, axis, a):
    return v * math.cos(a) + np.cross(axis, v) * math.sin(a) + axis * (axis @ v) * (1 - math.cos(a))


def curve(r, start, way, long_, steps, rise=0., wild=.12):  # A branch: it looks for the light, or hangs with rise below 0.
    p, d, out = np.array(start, float), unit(np.array(way, float)), [np.array(start, float)]
    for _ in range(steps):
        d = unit(d + r.normal(size=3) * wild + UP * rise)
        p = p + d * long_ / steps
        out.append(p)
    return out


CELL = [(0, 0, .5, .5), (.5, 0, 1, .5), (0, .5, .5, 1), (.5, .5, 1, 1)]


def card(m, r, at, way, long_, center, rect, tint, wide=1.0, soft=.6, droop=.12):  # A twig with leaves: two parts with a fold, its stalk at `at`.
    side = unit(np.cross(way, unit(UP + r.normal(size=3) * .55)))
    line = [at, at + way * long_ * .5 + UP * droop * .1 * long_, at + unit(way - UP * droop * 2) * long_ * .98]
    u0, v0, u1, v1 = rect
    out_ = lambda c, n: unit((n if n @ (c - center) > 0 else -n) * (1 - soft) + unit(c - center) * soft)
    m.ribbon(line, [long_ * wide / 2] * 3, side, lambda t: tint, (u0, u1), (v1, v0), 0, out_)


def broadleaf(seed, tall, trunk, crown, low, lean=.05, fork=None, cells=(0, 1), leaf=.62, many=24, tone=(1, 1, 1), bark=(.8, .78, .74), gaps=.12, hang=0.):
    """crown: half as wide in x and z. low: where the branches begin, as a part of the height."""
    r, wood, green = np.random.default_rng(seed), Mesh(), Mesh()
    height, ends = tall * .93, []
    base = np.array([0, -.25, 0.])
    way = unit(UP + np.array([r.normal() * lean, 0, r.normal() * lean]))
    stem = curve(r, base, way, height + .25, 16, .03, .035)
    center = stem[int(16 * (low + 1) / 2)] + UP * 0
    phase = r.uniform(0, 6)
    flare = lambda y: 1 + 1.25 * math.exp(-max(y, 0) * 3.2)
    grow = lambda k, s: .22 * math.exp(-max(line_[k][1], 0) * 2.2) * math.cos(5 * s + phase) + .04 * math.cos(3 * s + k * .7)
    moss = lambda k, s: np.array(bark) * (.55 + .45 * ease(-.1, .9, line_[k][1])) * np.array([1 - .25 * ease(1.2, .1, line_[k][1]), 1, 1 - .35 * ease(1.2, .1, line_[k][1])])

    def limb(line, thick, around, end=.12, bumps=None, color=None):
        n = len(line)
        wood.tube(line, [max(thick * (1 - (1 - end) * (k / (n - 1)) ** .9) * (flare(line[k][1]) if bumps else 1), .006) for k in range(n)], around, 2 if around > 9 else 1, color or tuple(np.array(bark) * .9), 1.2, bumps)
    line_ = [stem[0], stem[0] * .6 + stem[1] * .4] + stem[1:]
    limb(line_, trunk, 16, .1, grow, moss)
    mains = []
    if fork:  # Two or three trunks from one.
        for k in range(fork):
            a = phase + k * 2 * math.pi / fork
            start = stem[int(16 * low * .8)]
            mains.append((curve(r, start, unit(UP * 1.1 + np.array([math.cos(a), 0, math.sin(a)]) * .75), tall * .62, 9, .10, .09), trunk * .62))
        for l, t in mains:
            limb(l, t, 10)
    else:
        mains = [(stem, trunk)]
    first = []
    n = many
    lost = r.uniform(0, 6.28)  # On this side the crown is thinner.
    for k in range(n):
        l, t = mains[k % len(mains)]
        q = (low if not fork else .22) + (1 - (low if not fork else .22)) * ((k + r.uniform(.1, .9)) / n) ** .9
        q = min(q, .97)
        i = q * (len(l) - 1); at = l[int(i)] + (l[min(int(i) + 1, len(l) - 1)] - l[int(i)]) * (i % 1)
        a = k * 2.39996 + r.uniform(-.35, .35)
        round_ = math.sin(math.pi * min(max((q - low * .75) / (1.08 - low * .75), .06), 1) ** .72) ** .75
        long_ = max(crown * round_ * r.uniform(.72, 1.12) * (1 - .32 * max(math.cos(a - lost), 0)), .5)
        up = .25 + .8 * q
        way = unit(np.array([math.cos(a), 0, math.sin(a)]) + UP * up)
        b = curve(r, at, way, long_, 7, .03 - hang * .5, .12)
        limb(b, max(t * (1 - q * .85) * .42, .022), 7)
        first.append((b, max(t * (1 - q * .85) * .42, .022), long_))
        if r.uniform() < gaps:  # A bare one.
            continue
        for j in range(int(4 + long_ * 1.9)):
            i2 = r.uniform(.28, 1) * (len(b) - 1)
            p = b[int(i2)] + (b[min(int(i2) + 1, len(b) - 1)] - b[int(i2)]) * (i2 % 1)
            d = unit(b[min(int(i2) + 1, len(b) - 1)] - b[max(int(i2) - 1, 0)])
            w = unit(turned(unit(np.cross(d, UP)), d, r.uniform(-.7, .7)) * (1 if j % 2 else -1) + d * .8 + UP * .25)
            twig = curve(r, p, w, r.uniform(.45, .95) * min(long_ * .5, 1.4), 4, .02 - hang, .16)
            limb(twig, .016, 4, .3)
            ends.append(twig)
        ends.append(b[-4:])
    box = np.array([p for t in ends for p in t])
    middle, half = (box.max(0) + box.min(0)) / 2, (box.max(0) - box.min(0)) / 2
    middle[1] -= half[1] * .25
    for t in ends:
        family = r.uniform(.86, 1.14) * np.array([r.uniform(.9, 1.16), 1, r.uniform(.85, 1.08)])
        for k in range(1, len(t)):
            d = unit(t[k] - t[k - 1])
            for s in (range(3) if k == len(t) - 1 else range(2)):
                w = unit(d * (1.1 if s == 2 else .45) + r.normal(size=3) * .55 + UP * (.12 - hang * 2))
                p = t[k - 1] + (t[k] - t[k - 1]) * r.uniform(.2, 1)
                deep = np.linalg.norm((p - middle) / np.maximum(half, .3))  # Leaves inside get less light, and are darker and older.
                young = ease(.55, 1.05, deep)
                tint = np.array(tone) * family * (.52 + .48 * young) * np.array([.9 + .16 * young, 1, .95 - .1 * young]) * r.uniform(.93, 1.07)
                card(green, r, p, w, leaf * 1.12 * r.uniform(.72, 1.2), middle, CELL[cells[r.integers(len(cells))]], np.clip(tint, 0, 1), .95, .62, .12 + hang)
    return {"wood": wood, "leaves": green}


def conifer(seed, tall, wide, low=.12, tone=(.95, 1, .92)):
    r, wood, green = np.random.default_rng(seed), Mesh(), Mesh()
    line = curve(r, (0, -.25, 0), UP, tall + .25, 18, .05, .012)
    thick = tall * .0145
    flare = lambda y: 1 + .9 * math.exp(-max(y, 0) * 3.5)
    wood.tube(line, [max(thick * (1 - k / 18.5) * flare(p[1]), .012) for k, p in enumerate(line)], 12, 2, lambda k, s: np.array([.62, .52, .45]) * (.6 + .4 * ease(0, 1, line[k][1])), 1.2, lambda k, s: .07 * math.cos(5 * s) * math.exp(-max(line[k][1], 0)))
    y, turn = tall * low, 0.
    while y < tall * .985:
        q = y / tall
        reach = wide * (1 - q) ** .82 * (.75 + .25 * ease(low, low + .12, q)) + .12
        for k in range(int(5 + r.integers(0, 3))):
            a = turn + k * 6.283 / 6 + r.uniform(-.25, .25)
            long_ = reach * r.uniform(.72, 1.12)
            at = line[min(int(q * 18), 17)] * np.array([1, 0, 1]) + UP * (y + r.uniform(-.1, .1))
            way = unit(np.array([math.cos(a), .42 - .75 * (1 - q), math.sin(a)]))
            b = curve(r, at, way, long_, 6, .035, .05)
            if long_ > .5:
                wood.tube(b, [max(.028 * (1 - i / 6.5) * (long_ / 2 + .3), .004) for i in range(7)], 4, 1, (.5, .42, .36))
            dead = q < low + .06 and r.uniform() < .55
            step, i = .21, 0
            for s in np.arange(.12 if long_ < 1 else .3, 1.0, step / long_):
                f = s * 6; p = b[int(f)] + (b[int(f) + 1] - b[int(f)]) * (f % 1)
                d = unit(b[int(f) + 1] - b[int(f)])
                if dead:
                    continue
                i += 1
                out_ = unit(np.cross(d, UP)) * (1 if i % 2 else -1)
                for w in ((out_ * .95 + d * .8,) if s < .9 else (out_ + d, -out_ + d, d)):
                    tint = np.array(tone) * r.uniform(.85, 1.12) * (.5 + .5 * s) * np.array([1 + .15 * s, 1, .95])
                    card(green, r, p, unit(w - UP * r.uniform(.0, .22)), min(.42 + .26 * long_, .95) * r.uniform(.8, 1.12) * (1.15 - .35 * s), line[min(int(q * 18), 18)] - UP * .6, FIR[r.integers(4)], np.clip(tint, 0, 1), .8, .45, .18)
        turn += .55; y += (.40 - .16 * q) * (tall / 12) ** .5
    card(green, r, line[-1] - UP * .35, UP, .7, line[-1] - UP, FIR[2], np.array(tone), .7, .3, 0)
    return {"wood": wood, "leaves": green}


def palm(seed, tall, fronds=24, lean=.16):
    r, wood, green = np.random.default_rng(seed), Mesh(), Mesh()
    a = r.uniform(0, 6)
    n = int(tall / .09)
    line = [np.array([math.cos(a), 0, math.sin(a)]) * lean * tall * (k / n) ** 1.7 + UP * (tall * k / n - .2) for k in range(n + 1)]
    ring = lambda k: 1 + (.075 if k % 3 == 0 else 0)
    wood.tube(line, [(.115 + .10 * math.exp(-max(p[1], 0) * 2.6) + .03 * ease(.86, 1, k / n)) * ring(k) for k, p in enumerate(line)], 14, 2, lambda k, s: np.array([.62, .55, .46]) * (.62 if k % 3 == 1 else 1) * (.9 + .1 * math.sin(3 * s + k)), .6)
    top = line[-1]

    def frond(way, long_, droop, tone, dry=False):
        steps = 12
        rib, d, p = [top + way * .08], unit(way), top + way * .08
        for k in range(steps):
            d = unit(d - UP * droop * (.35 + 1.1 * k / steps) + r.normal(size=3) * .025)
            p = p + d * long_ / steps; rib.append(p)
        side = unit(np.cross(rib[3] - rib[0], UP) if abs(unit(rib[3] - rib[0]) @ UP) < .97 else np.array([1., 0, 0]))
        wood.tube(rib, [.021 * (1 - .85 * k / steps) for k in range(steps + 1)], 4, 1, tuple(np.array([.45, .5, .2]) if not dry else np.array([.5, .38, .22])))
        pairs = 34 if not dry else 20
        for j in range(pairs):
            t = .15 + .85 * j / (pairs - 1); i = min(t * steps, steps - .001)
            p = rib[int(i)] + (rib[int(i) + 1] - rib[int(i)]) * (i % 1); d = unit(rib[int(i) + 1] - rib[int(i)])
            up = unit(np.cross(side, d)); up = up if up[1] > 0 or dry else -up
            size = long_ * .29 * math.sin(math.pi * (.13 + .8 * t)) ** .7 * r.uniform(.88, 1.08)
            for s in (-1, 1):
                if dry and r.uniform() < .3:
                    continue
                w = unit(side * s + d * (.45 + .7 * t) + up * (.32 - (.9 if dry else 0)) + r.normal(size=3) * .05)
                tip = p + w * size - UP * size * (.24 if not dry else .4) * r.uniform(.6, 1.3)
                shade = r.uniform(.88, 1.1) * (.75 + .25 * t)
                green.ribbon([p, p + w * size * .55, tip], [.008, .024 * (1 - .35 * t), 0], unit(np.cross(w, up)), lambda q: np.clip(np.array(tone) * shade * (.85 + .3 * q) * (np.array([1.25, 1.05, .8]) if q > .9 else 1), 0, 1), bend=.3,
                             normal=lambda c, n_: unit((n_ if n_ @ up > 0 else -n_) + up * .3))
    for k in range(fronds):
        q = (k + .5) / fronds
        a = k * 2.39996
        rise = 1.25 - 1.65 * q ** .8
        frond(unit(np.array([math.cos(a), rise, math.sin(a)])), r.uniform(2.1, 2.7) * (.72 + .28 * math.sin(math.pi * min(q + .22, 1))), .10 + .07 * q, np.array([.105, .20, .045]) * (1.15 - .3 * q))
    for k in range(9):  # The dry skirt.
        a = k * 2.39996 + .5
        frond(unit(np.array([math.cos(a) * .55, -.85, math.sin(a) * .55])), r.uniform(1.0, 1.6), .16, np.array([.26, .17, .08]), True)
    return {"wood": wood, "leaves": green}


def shrub(seed, tall, stems, tone, cells=(2, 3), leaf=.42):
    r, wood, green = np.random.default_rng(seed), Mesh(), Mesh()
    for k in range(stems):
        a = k * 2.39996
        way = unit(np.array([math.cos(a), r.uniform(1.0, 2.4), math.sin(a)]))
        s = curve(r, np.array([math.cos(a), 0, math.sin(a)]) * r.uniform(.02, .16) - UP * .05, way, tall * r.uniform(.7, 1.1), 6, .02, .12)
        wood.tube(s, [.016 * (1 - k_ / 7.5) for k_ in range(7)], 5, 1, (.42, .36, .28))
        family = r.uniform(.85, 1.15)
        for j in range(2, 7):
            for _ in range(3 if j < 6 else 4):
                w = unit(r.normal(size=3) + (s[j] - s[j - 1]) / np.linalg.norm(s[j] - s[j - 1]) * .8 + UP * .2)
                deep = ease(.2, .95, s[j][1] / tall)
                card(green, r, s[j - 1] + (s[j] - s[j - 1]) * r.uniform(), w, leaf * r.uniform(.7, 1.15), np.array([0, tall * .35, 0]), CELL[cells[r.integers(len(cells))]], np.clip(np.array(tone) * family * (.5 + .5 * deep) * r.uniform(.9, 1.1), 0, 1), .95, .5)
    return {"wood": wood, "leaves": green}


def fern(seed, fronds, long_, tone):
    r, m = np.random.default_rng(seed), Mesh()
    for k in range(fronds):
        a = k * 2.39996 + r.uniform(-.3, .3)
        inner = k < fronds * .3
        out_ = np.array([math.cos(a), 0, math.sin(a)])
        way, size = unit(out_ * (.5 if inner else 1.05) + UP * (1.5 if inner else 1.05)), long_ * r.uniform(.75, 1.1) * (.8 if inner else 1)
        line, d, p = [out_ * .03 - UP * .02], way, out_ * .03 - UP * .02
        for s in range(7):
            d = unit(d - UP * (.10 + .05 * s) * (1 if not inner else .6)); p = p + d * size / 7; line.append(p)
        rect = FERN[r.integers(3)]
        side = unit(np.cross(out_, UP) + r.normal(size=3) * .22)
        half = size * (rect[2] - rect[0]) / (rect[3] - rect[1]) / 2 * 1.35
        shade = r.uniform(.8, 1.12)
        m.ribbon(line, [half] * 8, side, lambda t: np.clip(np.array(tone) * shade * (.5 + .55 * t), 0, 1), (rect[0], rect[2]), (rect[3], rect[1]), .25, lambda c, n: unit((n if n[1] > 0 else -n) + UP * .35))
    return {"leaves": m}


def grass(seed, blades, spread_, tall, wide, tone, segments, arch=.9, dry=.12, heads=0, stiff=.6, broad=1.0, ends=None, indices=None):
    """Tapered ribbons on a quadratic curve, in fans. The first blades are the same in each step, so a farther one is a part of the nearer."""
    m = Mesh()
    for k in range(blades) if indices is None else indices:
        r = np.random.default_rng(seed * 1009 + k)
        fan = np.random.default_rng(seed * 917 + k // 7)  # Seven blades share a foot.
        foot = np.array([fan.normal(), 0, fan.normal()]) * spread_ * .5 + np.array([r.normal(), 0, r.normal()]) * .03
        a = r.uniform(0, 6.283)
        out_ = np.array([math.cos(a), 0, math.sin(a)])
        head = k < heads
        high = tall * (1.28 if head else 1) * (.42 + .58 * r.uniform() ** .8)
        reach = high * arch * (.25 if head else 1) * r.uniform(.15, .85)
        top = foot + out_ * reach + UP * high * (1 - .25 * reach / high)
        mid = foot + out_ * reach * (1 - stiff) * .5 + UP * high * .78
        n = segments + (1 if head else 0)
        line = [(1 - t) ** 2 * foot + 2 * t * (1 - t) * mid + t * t * top for t in np.linspace(0, 1, n + 1)]
        line[0] = line[0] - UP * .03
        side0 = np.cross(out_, UP)
        twist = r.uniform(-.8, .8)
        side = [turned(side0, UP, twist * t) for t in np.linspace(0, 1, n + 1)]
        w = wide * r.uniform(.7, 1.2) * broad * (.45 if head else 1)
        taper = [w * (1 - t ** 2.2) * (.75 + .5 * min(t * 3, 1)) / 2 for t in np.linspace(0, 1, n + 1)]
        taper[-1] = 0
        old = r.uniform() < dry
        body = np.array([.30, .24, .105]) if old or head else np.array(tone) * np.array([r.uniform(.85, 1.25), 1, r.uniform(.8, 1.1)])
        shade = r.uniform(.8, 1.18)

        def color(t, body=body, shade=shade, old=old):
            c = body * shade * (.38 + .62 * ease(0, .55, t))
            tip = ease(.72, 1, t) * (.5 if not old else .2)
            return np.clip(c * (1 - tip) + np.array([.27, .235, .09]) * shade * tip, 0, 1)
        m.ribbon(line, taper, side, color, bend=.45, normal=lambda c, n_: unit((n_ if n_[1] > 0 else -n_) + UP * .55))
        if head:  # Spikelets of the seed head.
            d = unit(line[-1] - line[-2])
            for j in range(ends or 7):
                p = line[-1] - d * tall * .34 * (j / (ends or 7)); s = tall * .055 * (.6 + j * .08)
                q = turned(unit(np.cross(d, UP + .01)), d, j * 2.4)
                m.ribbon([p, p + unit(d + q * .55) * s, p + unit(d + q * .8) * s * 2.1], [.002, wide * .42, 0], unit(np.cross(d, q)), lambda t: (.33, .255, .13), bend=.2)
    return {"blades": m}


def reed(seed, stems, spread_, tall, step=0):
    m = Mesh()
    for k in range(stems):
        r = np.random.default_rng(seed * 77 + k)
        foot, a = np.array([r.normal(), 0, r.normal()]) * spread_ * .5, r.uniform(0, 6.283)
        high = tall * r.uniform(.72, 1.08)
        lean = np.array([math.cos(a), 0, math.sin(a)]) * high * r.uniform(.02, .10)
        at = lambda t: foot + UP * (high * t - .1) + lean * t * t
        shade = r.uniform(.8, 1.15)
        m.ribbon([at(t) for t in np.linspace(0, 1, 5 - step)], [.0065 * (1.6 if step else 1)] * (5 - step), np.cross(unit(lean), UP), lambda t: np.array([.19, .20, .075]) * shade * (.5 + .5 * t), bend=.9)
        for j in range(7 - 2 * step):
            t = .22 + .11 * j * (1 + .35 * step); b = a + j * math.pi + r.uniform(-.5, .5)
            o = np.array([math.cos(b), 0, math.sin(b)]); long_ = tall * r.uniform(.22, .34)
            p = at(t); d = unit(o * .55 + UP)
            line = [p]
            for s in range(4 - step):
                line.append(line[-1] + d * long_ / (4 - step)); d = unit(d + o * .34 - UP * .22)
            n = len(line) - 1
            m.ribbon(line, [.013 * (1.3 if step else 1) * (1 - (i / n) ** 2) + (.004 if i < n else 0) for i in range(n + 1)], np.cross(o, UP), lambda q: np.array([.115, .185, .05]) * shade * (.7 + .45 * q) * (np.array([1.9, 1.25, 1]) if q > .9 else 1), bend=.35)
        if r.uniform() < .6:  # The plume.
            for j in range(9 if not step else 3):
                d = unit(np.array([math.cos(j * 2.4), 2.4, math.sin(j * 2.4)])); p = at(.94 + .008 * j)
                m.ribbon([p, p + d * .11, p + d * .21 + lean * .06], [.004, .017 * (1 + step), 0], unit(np.cross(d, UP + .1)), lambda t: (.30, .225, .15), bend=.3)
    return {"blades": m}


def litter(seed, leaves, spread_):  # Leaves that lie, a little above the ground.
    r, m = np.random.default_rng(seed), Mesh()
    for k in range(leaves):
        a, at = r.uniform(0, 6.283), np.array([r.normal() * spread_ * .5, r.uniform(.006, .022), r.normal() * spread_ * .5])
        way = unit(np.array([math.cos(a), r.uniform(-.05, .32), math.sin(a)])); size = r.uniform(.035, .075)
        side = unit(np.cross(way, UP + r.normal(size=3) * .28))
        tone = np.array([(.50, .28, .11), (.40, .20, .08), (.62, .43, .15), (.33, .20, .11)][r.integers(4)]) * r.uniform(.75, 1.15)
        m.ribbon([at, at + way * size * .5 + UP * .006, at + way * size], [size * .16, size * .34, 0], side, lambda t, tone=tone: np.clip(tone * (.85 + .3 * t), 0, 1), bend=.25, normal=lambda c, n: unit((n if n[1] > 0 else -n) + UP * .3))
    return {"leaves": m}


def sticks(seed, many, spread_):
    r, m = np.random.default_rng(seed), Mesh()
    for k in range(many):
        a = r.uniform(0, 6.283); long_ = r.uniform(.12, .5)
        at = np.array([r.normal() * spread_ * .5, .012, r.normal() * spread_ * .5])
        line = curve(r, at, (math.cos(a), .02, math.sin(a)), long_, 4, -.02, .13)
        for p in line:
            p[1] = max(p[1], .008)
        m.tube(line, [.009 * r.uniform(.6, 1.3) * (1 - .14 * i) for i in range(5)], 4, 1, tuple(np.array([.40, .33, .25]) * r.uniform(.7, 1.15)), .5)
    return {"wood": m}


def log(seed, long_, thick):
    r, m = np.random.default_rng(seed), Mesh()
    line = [np.array([(k / 14 - .5) * long_, thick * .72 + .05 * math.sin(k * .5), .10 * math.sin(k * .33)]) for k in range(15)]
    m.tube(line, [thick * (1 - .28 * k / 14) for k in range(15)], 16, 2, lambda k, s: np.array([.60, .56, .47]) * (.65 + .35 * abs(math.sin(s * 2 + k * .3))), 1.2, lambda k, s: .06 * math.sin(3 * s + k * .8) + .035 * math.sin(7 * s - k))
    for end, k in ((-1, 0), (1, 14)):  # The broken ends.
        c, w = line[k], thick * (1 - .28 * k / 14)
        ring = [c + np.array([end * r.uniform(-.02, .10), math.cos(s) * w * .97, math.sin(s) * w * .97]) for s in np.linspace(0, 2 * math.pi, 17)]
        m.add([c - np.array([end * .05, 0, 0]), *ring], [np.array([end, 0, 0.])] * 18, [(.5, .5)] + [(.5 + .4 * math.cos(s), .5 + .4 * math.sin(s)) for s in np.linspace(0, 6.283, 17)], [(.42, .27, .14)] + [(.30, .21, .13)] * 17, [i for b in range(1, 17) for i in (0, b, b + 1)])
    for _ in range(4):
        k = r.integers(2, 12); a = r.uniform(-.9, 1.4)
        stub = curve(r, line[k], (r.uniform(-.4, .4), math.cos(a), math.sin(a)), thick * r.uniform(1.6, 2.8), 3, 0, .1)
        m.tube(stub, [thick * .2, thick * .16, thick * .13, thick * .05], 6, 1, (.5, .46, .38))
    return {"wood": m}


def grass_kinds():
    meadow, verge, wet = (.20, .29, .075), (.15, .26, .06), (.135, .235, .06)
    return {
        "meadow grass": lambda b, s, w, indices=None: grass(1, b, .30, .74, .0085, meadow, s, heads=7 * b // 60, indices=indices, broad=w, ends=7 if w == 1 else 3),
        "arching grass": lambda b, s, w, indices=None: grass(2, b, .30, .52, .0095, (.165, .275, .065), s, 1.45, .10, stiff=.25, indices=indices, broad=w),
        "clover grass": lambda b, s, w, indices=None: grass(3, b, .36, .34, .0105, (.215, .30, .085), s, .8, .22, heads=4 * b // 60, indices=indices, broad=w, ends=4),
        "verge grass": lambda b, s, w, indices=None: grass(4, b, .34, .155, .0065, verge, s, .9, .16, indices=indices, broad=w),
        "wet grass": lambda b, s, w, indices=None: grass(5, b, .26, .92, .0105, wet, s, .75, .18, stiff=.75, indices=indices, broad=w)}


def main():
    folder, out = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Projects", "Vegetation", "Assets")
    only = sys.argv[3].split(",") if len(sys.argv) > 3 else None
    pictures, models = os.path.join(out, "Textures"), os.path.join(out, "Models")
    os.makedirs(pictures, exist_ok=True); os.makedirs(models, exist_ok=True)
    if not only or "textures" in only:
        about = download(folder)
        twigs(folder, pictures); cards(folder, pictures)
        json.dump(about, open(os.path.join(pictures, "SOURCES.json"), "w", newline="\n"), indent=1)
    plants = {
        "beech": lambda: broadleaf(11, 11.5, .25, 3.7, .27, tone=(.62, .82, .52)),
        "birch": lambda: broadleaf(23, 12.5, .145, 2.2, .34, lean=.09, leaf=.5, many=27, tone=(.80, .92, .50), bark=(1, .98, .93), hang=.05, gaps=.08),
        "oak": lambda: broadleaf(37, 9.6, .31, 4.4, .24, lean=.13, fork=3, leaf=.66, many=25, tone=(.52, .70, .42), bark=(.66, .62, .56), gaps=.2),
        "sapling": lambda: broadleaf(5, 2.5, .021, .75, .3, leaf=.34, many=10, tone=(.85, 1, .6), gaps=0),
        "spruce": lambda: conifer(3, 13.5, 2.5), "young spruce": lambda: conifer(8, 3.4, 1.05, .05, (1, 1, .95)),
        "palm": lambda: palm(4, 6.6), "leaning palm": lambda: palm(9, 5.0, 20, .42), "young palm": lambda: palm(14, .9, 13, .05),
        "shrub": lambda: shrub(6, 1.35, 11, (.50, .74, .44)), "low shrub": lambda: shrub(12, .62, 9, (.62, .8, .42), (0, 1), .3),
        "fern": lambda: fern(3, 17, .95, (.80, 1, .66)), "small fern": lambda: fern(7, 11, .52, (.88, 1, .62)),
        "litter": lambda: litter(1, 60, .95), "sticks": lambda: sticks(2, 7, .8), "log": lambda: log(5, 3.4, .19)}
    for name, make in grass_kinds().items():
        for step, (b, s, w) in enumerate(((60, 4, 1), (25, 2, 1.9), (11, 2, 3.4))):
            plants[name + ("", " middle", " far")[step]] = lambda make=make, b=b, s=s, w=w: make(b, s, w)
    for step in range(2):
        plants["reed" + ("", " far")[step]] = lambda step=step: reed(3, 13, .42, 2.0, step)
    for name, make in plants.items():
        if not only or name in only or name.replace(" middle", "").replace(" far", "") in only:
            glb(os.path.join(models, name + ".glb"), make())


if __name__ == "__main__":
    main()
