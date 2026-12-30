"""Makes the textures and models of Projects/Surfaces from six materials of Poly Haven (CC0).

    python Scripts/MakeSurfaces.py <folder for the sources> [size of the result, 1024] [folder of the result]

The sources (about 360 MB) are downloaded once and stay in their folder, outside of the project. Each file is checked against the
MD5 of Poly Haven. See Docs/Surfaces/README.md for what is packed where. Needs numpy and Pillow.
"""
import hashlib, json, math, os, struct, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image

# Meters that the picture covers, and the depth of its relief in meters. Poly Haven gives the first. The second is what the slopes of the
# normal map say about the displacement map, as that has no unit.
SETS = {
    "forest_floor": (2.14, 0.020), "rock_face": (2.38, 0.069), "tree_bark_03": (1.00, 0.050),
    "weathered_planks": (2.00, 0.024), "asphalt_02": (3.00, 0.015), "damaged_plaster": (1.85, 0.033)}
MAPS = ("Diffuse", "nor_dx", "Rough", "AO", "Displacement")
GRAY = {"rock_face": (0.8, 1.5)}  # The part of the way from rust to gray, and times as bright. Only this set is changed.
LAYERS = ("forest_floor", "rock_face", "asphalt_02")  # Used on terrain, where the height is in the alpha of the color.


def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "texture-import/1.0"}), timeout=120).read()


def download(folder):
    jobs, about = [], {}
    for name in SETS:
        home = os.path.join(folder, name)
        os.makedirs(home, exist_ok=True)
        info = os.path.join(home, "info.json")
        if not os.path.exists(info) or "files" not in json.load(open(info, encoding="utf-8")):
            data = {"info": json.loads(get(f"https://api.polyhaven.com/info/{name}")), "files": json.loads(get(f"https://api.polyhaven.com/files/{name}"))}
            json.dump(data, open(info, "w", encoding="utf-8"), indent=1)
        data = json.load(open(info, encoding="utf-8"))
        about[name] = {"authors": sorted(data["info"]["authors"]), "files": {}}
        for m in MAPS:
            f = data["files"][m]["2k"]["png"]
            about[name]["files"][m] = {"url": f["url"], "md5": f["md5"]}
            jobs.append((os.path.join(home, f"{m}_2k.png"), f))

    def one(job):
        path, f = job
        if os.path.exists(path) and hashlib.md5(open(path, "rb").read()).hexdigest() == f["md5"]:
            return
        data = get(f["url"])
        if hashlib.md5(data).hexdigest() != f["md5"]:
            raise SystemExit("Wrong MD5: " + f["url"])
        with open(path, "wb") as out:
            out.write(data)
    with ThreadPoolExecutor(6) as pool:
        list(pool.map(one, jobs))
    return about


def read(path, channels):
    a = np.asarray(Image.open(path)).astype(np.float32)
    a /= 65535 if a.max() > 255 else 255
    a = a[..., None] if a.ndim == 2 else a
    return a[..., :1] if channels == 1 else a[..., :3]


def smaller(a, size):  # The mean of whole squares.
    k = a.shape[0] // size
    return a.reshape(size, k, size, k, -1).mean((1, 3))


def write(path, *parts):
    a = np.concatenate(parts, 2)
    image = Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8))
    image.save(path, **({"quality": 93, "subsampling": 0} if path.endswith("jpg") else {"optimize": True}))


def textures(source, out, size, about):
    os.makedirs(out, exist_ok=True)
    for name, (meters, relief) in SETS.items():
        def src(m, channels):
            return read(os.path.join(source, name, f"{m}_2k.png"), channels)
        light = smaller(src("Diffuse", 3) ** 2.2, size)  # The mean of light, not of its bytes.
        if name in GRAY:
            part, bright = GRAY[name]
            light = bright * (light + part * ((light @ [.2126, .7152, .0722])[..., None] * [1.0, .97, .91] - light))
        light = np.clip(light, 0, 1) ** (1 / 2.2)
        n = src("nor_dx", 3) * 2 - 1
        n[..., 1] *= -1  # DirectX to OpenGL: green points up in the picture, as in glTF.
        n = smaller(n, size)
        n /= np.linalg.norm(n, axis=2, keepdims=True)
        height = smaller(src("Displacement", 1), size)
        low, high = np.percentile(height, [1, 99])
        height = np.clip((height - low) / (high - low), 0, 1)
        if name in LAYERS:
            write(f"{out}/{name}-color.png", light, height)
        else:
            write(f"{out}/{name}-color.jpg", light)
        write(f"{out}/{name}-normal.png", n * .5 + .5, height)
        shade, rough = smaller(src("AO", 1), size), smaller(src("Rough", 1), size)
        write(f"{out}/{name}-surface.jpg", shade, rough, np.zeros_like(rough))
        about[name] |= {"page": f"https://polyhaven.com/a/{name}", "license": "CC0 1.0", "meters": meters, "relief": round(relief * float(high - low), 4),
                        "source": "2048 x 2048 PNG", "result": f"{size} x {size}", "maps": {
                            "color": "Diffuse, sRGB" + (", %d%% of the way to gray and %g times as bright" % (GRAY[name][0] * 100, GRAY[name][1]) if name in GRAY else "") + (", alpha: height" if name in LAYERS else ""),
                            "normal": "nor_dx with green turned over (OpenGL, +Y up), alpha: Displacement, 1% to 99% of it stretched to 0 to 1",
                            "surface": "red: AO, green: Rough, blue: 0 (no metal), linear"}}
        print(name, about[name]["relief"], "m deep")
    json.dump(about, open(f"{out}/SOURCES.json", "w", encoding="utf-8", newline="\n"), indent=1)


class Mesh:
    def __init__(self):
        self.p, self.uv, self.i = [], [], []

    def grid(self, points, uv, inside=None):  # points[a][b], both ends as they are. inside: a place behind the triangles, else their order counts.
        turned = inside is not None and np.dot(np.cross(np.subtract(points[0][1], points[0][0]), np.subtract(points[1][0], points[0][0])), np.subtract(points[0][0], inside)) < 0
        rows, columns, at = len(points), len(points[0]), len(self.p)
        for a in range(rows):
            for b in range(columns):
                self.p.append(points[a][b]), self.uv.append(uv[a][b])
        for a in range(rows - 1):
            for b in range(columns - 1):
                k = at + a * columns + b
                self.i += [k, k + columns, k + 1, k + 1, k + columns, k + columns + 1] if turned else [k, k + 1, k + columns, k + 1, k + columns + 1, k + columns]

    def save(self, path, weld=True):
        p, uv, i = np.array(self.p, np.float32), np.array(self.uv, np.float32), np.array(self.i, np.uint32).reshape(-1, 3)
        face = np.cross(p[i[:, 1]] - p[i[:, 0]], p[i[:, 2]] - p[i[:, 0]])
        _, same = np.unique(np.round(p, 4), axis=0, return_inverse=True) if weld else (None, np.arange(len(p)))
        same = same.reshape(-1)
        total = np.zeros((same.max() + 1, 3), np.float64)
        for k in range(3):
            np.add.at(total, same[i[:, k]], face)
        n = total[same]
        n = (n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)).astype(np.float32)
        data, views, access = b"", [], []
        for a, kind, target, form in ((p, "VEC3", 34962, 5126), (n, "VEC3", 34962, 5126), (uv, "VEC2", 34962, 5126), (i.reshape(-1), "SCALAR", 34963, 5125)):
            views.append({"buffer": 0, "byteOffset": len(data), "byteLength": a.nbytes, "target": target})
            access.append({"bufferView": len(views) - 1, "componentType": form, "count": len(a), "type": kind})
            data += a.tobytes()
        access[0] |= {"min": p.min(0).tolist(), "max": p.max(0).tolist()}
        name = os.path.splitext(os.path.basename(path))[0]
        j = json.dumps({"asset": {"version": "2.0", "generator": "MakeSurfaces.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": name}],
                        "meshes": [{"name": name, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3}]}],
                        "buffers": [{"byteLength": len(data)}], "bufferViews": views, "accessors": access}).encode()
        j += b" " * (-len(j) % 4)
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(data)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(data), 0x004E4942) + data)
        print(path, len(i), "triangles", p.min(0).round(2), p.max(0).round(2))


def waves(seed):  # A smooth value for each place, about -1 to 1.
    r = np.random.default_rng(seed)
    way, phase = r.normal(size=(24, 3)), r.uniform(0, 6.28, 24)
    way *= (1.3 * 1.17 ** np.arange(24) / np.linalg.norm(way, axis=1))[:, None]
    size = 1 / np.linalg.norm(way, axis=1)
    return lambda p: float((np.sin(way @ np.asarray(p) + phase) * size).sum() / 1.6)


def rock(path, seed, stretch):
    noise, m, rows, columns = waves(seed), Mesh(), 48, 96
    cuts = np.random.default_rng(seed + 50).normal(size=(9, 3))  # Flat sides, as where stone broke.
    cuts /= np.linalg.norm(cuts, axis=1, keepdims=True)
    points = []
    for a in range(rows + 1):
        row = []
        for b in range(columns + 1):
            t, s = math.pi * a / rows, 2 * math.pi * (b % columns) / columns
            d = np.array([math.sin(t) * math.cos(s), math.cos(t), math.sin(t) * math.sin(s)])
            r = min(1.0, *(0.72 / max(1e-3, float(c @ d)) for c in cuts)) * (1 + .13 * noise(d * 1.6)) + .025 * noise(d * 7)
            row.append(d * r * stretch)
        points.append(row)
    m.grid(points, [[(b / columns, a / rows) for b in range(columns + 1)] for a in range(rows + 1)])
    m.save(path)


def tube(m, line, radius, around=20, turns=1, bumps=None, meters=1.0):  # Bark: v goes along it.
    line, along, up = np.asarray(line, float), 0.0, np.array([0.31, .9, .2])
    points, uv = [], []
    for k, c in enumerate(line):
        ahead = line[min(k + 1, len(line) - 1)] - line[max(k - 1, 0)]
        ahead /= np.linalg.norm(ahead)
        if abs(ahead @ up) > .95:
            up = np.array([1.0, 0, 0])
        x = np.cross(ahead, up); x /= np.linalg.norm(x)
        y = np.cross(x, ahead)
        along += np.linalg.norm(c - line[k - 1]) / meters if k else 0
        row = []
        for b in range(around + 1):
            s = 2 * math.pi * (b % around) / around
            r = radius[k] * (1 + (bumps(k, s) if bumps else 0))
            row.append(c + (x * math.cos(s) + y * math.sin(s)) * r)
        points.append(row), uv.append([(turns * b / around, -along) for b in range(around + 1)])
    m.grid(points, uv, line[0])


def trunk(path):
    m, n = Mesh(), waves(3)
    line = [np.array([.05 * math.sin(h * .7), h - .3, .06 * math.sin(h * .5 + 1)]) for h in np.linspace(0, 7.3, 60)]
    radius = [.21 + .012 * (7 - c[1]) / 1 * .5 + .26 * math.exp(-max(c[1] + .3, 0) * 2.6) for c in line]
    tube(m, line, radius, 48, 2, lambda k, s: math.exp(-max(line[k][1], 0) * 1.6) * .22 * math.cos(5 * s + .6) + .035 * n((math.cos(s) * 1.5, line[k][1] * 1.2, math.sin(s) * 1.5)))
    m.save(path)


def roots(path):
    m, r = Mesh(), np.random.default_rng(11)
    for k in range(7):
        way, line = k / 7 * 6.28 + r.uniform(-.25, .25), []
        length, bend = r.uniform(1.5, 2.9), r.uniform(-.5, .5)
        for t in np.linspace(0, 1, 34):
            a, d = way + bend * t + .16 * math.sin(t * 9 + k), .2 + length * t
            line.append((d * math.cos(a), .16 * (1 - t) ** 2.2 + .035 * math.sin(t * 11 + 2 * k) * (1 - t) - .075 * t - .01, d * math.sin(a)))
        tube(m, line, [.115 * (1 - t) ** .8 + .016 for t in np.linspace(0, 1, 34)], 14, .5)
    m.save(path)


def boards(path):  # A way along Z. Each board has the picture of one of the boards in weathered_planks, with its grain along it.
    m, r = Mesh(), np.random.default_rng(5)
    edges = np.array([30, 86, 143, 202, 257, 314, 371, 428, 485]) / 510
    wide, count, thick = .205, 38, .045
    for k in range(count):
        z, e = (k - count / 2) * (wide + .012), int(r.integers(0, 8))
        u0, u1, v0 = edges[e] + .004, edges[e + 1] - .004, r.uniform(0, 1)
        half, tilt, lift = .72 + r.uniform(-.025, .025), r.uniform(-.006, .006), r.uniform(-.004, .004)
        def at(x, y, w):
            return (x, y + lift + tilt * x, z + w + tilt * x)
        a, b, c = (-half, half), (-thick, 0), (0, wide)
        for quad, uv in (
            ([at(a[0], 0, 0), at(a[1], 0, 0), at(a[0], 0, wide), at(a[1], 0, wide)], [(u0, v0), (u0, v0 + half), (u1, v0), (u1, v0 + half)]),
            ([at(a[1], b[0], 0), at(a[1], 0, 0), at(a[0], b[0], 0), at(a[0], 0, 0)], [(u0, v0 + half), (u0 + .022, v0 + half), (u0, v0), (u0 + .022, v0)]),
            ([at(a[0], b[0], wide), at(a[0], 0, wide), at(a[1], b[0], wide), at(a[1], 0, wide)], [(u1, v0), (u1 - .022, v0), (u1, v0 + half), (u1 - .022, v0 + half)]),
            ([at(a[0], b[0], 0), at(a[0], 0, 0), at(a[0], b[0], wide), at(a[0], 0, wide)], [(u0, v0), (u0, v0 + .022), (u1, v0), (u1, v0 + .022)]),
            ([at(a[1], b[0], wide), at(a[1], 0, wide), at(a[1], b[0], 0), at(a[1], 0, 0)], [(u1, v0), (u1, v0 + .022), (u0, v0), (u0, v0 + .022)])):
            m.grid([[quad[0], quad[1]], [quad[2], quad[3]]], [[uv[0], uv[1]], [uv[2], uv[3]]], at(0, -thick / 2, wide / 2))
    m.save(path, weld=False)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit(__doc__)
    home = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Projects", "Surfaces", "Assets")
    out, size = sys.argv[3] if len(sys.argv) > 3 else home, int(sys.argv[2]) if len(sys.argv) > 2 else 1024
    textures(sys.argv[1], os.path.join(out, "Textures"), size, download(sys.argv[1]))
    os.makedirs(os.path.join(out, "Models"), exist_ok=True)
    for name, make in {"trunk": trunk, "roots": roots, "boards": boards, "rock-1": lambda p: rock(p, 1, (1.25, .85, .95)), "rock-2": lambda p: rock(p, 2, (.9, .7, 1.15)), "rock-3": lambda p: rock(p, 7, (.7, .5, .6))}.items():
        make(os.path.join(out, "Models", name + ".glb"))
