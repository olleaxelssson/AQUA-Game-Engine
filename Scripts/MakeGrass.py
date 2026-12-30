"""Generate grass detail meshes for a copy of Projects/Vegetation. No download."""
import math
from pathlib import Path
import sys
import numpy as np
from MakePlants import Mesh, UP, blade_maps, glb, grass_kinds, reed, save, unit


def atlas(folder):
    # The opaque blade sits between copies of itself. The gutters prevent a seam at u=0 and u=1.
    color, normal = blade_maps()
    rgba = np.ones((256, 512, 4))
    normals = np.tile([.5, .5, 1.], (256, 512, 1))
    rgba[:, :192, :3] = np.tile(color, (1, 3, 1))
    normals[:, :192] = np.tile(normal, (1, 3, 1))
    rgba[:, 192:, 3] = 0
    y, x = np.mgrid[0:256, 0:160]
    r = np.random.default_rng(42)
    for slot, count in [(192, 22), (352, 12)]:
        tile = rgba[:, slot:slot+160]
        tile[:, :, :3] = .89
        for i in range(count):
            t = (253-y) / r.uniform(132, 248)
            reedlike = slot == 352
            offset = r.uniform(26, 134) + r.uniform(-1, 1) * (13 if reedlike else 42) * np.maximum(t, 0)**1.7
            width = r.uniform(1.7, 3.8) * (1 - t**3)
            d = (x - offset) / np.maximum(.01, width)
            inside = (t >= 0) & (t < 1) & (abs(d) < 1) & (x > 4) & (x < 155)
            tile[inside, 3] = 1
            tile[inside, :3] = (r.uniform(.78, .97) + .05*t[inside, None]) * (1 - .09*abs(d[inside, None]))
            normals[:, slot:slot+160, 0][inside] = .5 + .21*d[inside]
    save(str(folder / "tuft-color.png"), rgba)
    save(str(folder / "tuft-normal.png"), normals)


def map_blades(m):
    m.uv = [((1+u)/8, v) for u, v in m.uv]


def bases(m, h, tone, reedlike=False):
    # A shallow cone of crossed cards. Normal bias keeps the side facing away from the sun readable.
    for i in range(3):
        a = i * math.pi / 3
        side = np.array([math.cos(a), 0., math.sin(a)])
        out = np.cross(side, UP) * (1 if i % 2 else -1)
        p = out * .064 - UP * (.09 if reedlike else .03)
        width = .24 if reedlike else .185
        u = (352/512, 1.) if reedlike else (192/512, 352/512)
        m.ribbon([p, p + h*UP + out*.07], [width*.76, width], side,
                 lambda t: np.array(tone) * (.44 + .6*t), u if i != 1 else u[::-1],
                 bend=.2, normal=lambda c, n: unit(out*.4 + UP*.7))


def light_reed(cards):
    m = Mesh()
    for i in range(6):
        a = 2.4*i
        side = np.array([math.cos(a), 0., math.sin(a)])
        way = np.cross(side, UP)
        p = side*(.12 + .04*i) - .1*UP
        h = 1.65 + .5*math.sin(1.83*i)**2
        top = p + h*UP + way*.13
        m.ribbon([p, top], [.025, .014], side, lambda t: (.17, .20, .06))
        for k in range(4):
            q = p + (.25 + .16*k)*(top-p)
            m.ribbon([q, q + UP*.48 + way*(.27 if k%2 else -.27)], [.055, 0], side, lambda t: (.135, .19, .05))
        m.ribbon([top-.07*UP, top+.16*UP], [.042, 0], side, lambda t: (.36, .27, .15))
    if cards:
        map_blades(m)
        bases(m, 1.45, (.16, .19, .06), True)
    return m


def age(m, state):
    # Keep roots planted and deform all three detail meshes in the same local space.
    p, c = np.array(m.p), np.array(m.c)
    y = np.maximum(0., p[:, 1])
    if state == 'young':
        p[:, 1] -= .34*y
        p[:, [0, 2]] *= .82
        c[:, :3] *= [.88, 1.22, 1.08]
    if state == 'old':
        p[:, 0] += .23*y*y
        p[:, 1] += .11*y - .18*y*y
        c[:, :3] *= [1.32, .91, .77]
    if state == 'dry':
        p[:, 2] += .18*y
        p[:, 1] -= .12*y
        c[:, :3] = c[:, 1:2] * [1.59, 1.10, .45]
    if state == 'trampled':
        p[:, 0] += y*.91
        p[:, 1] -= .73*y
        c[:, :3] *= [1.13, .92, .8]
    m.p, m.c = list(p), list(c)
    return m


def generate(folder):
    atlas(folder / "Textures")
    models = folder / "Models"

    def write(name, m, low=1, high=2000):
        if not low <= m.count() <= high or not np.isfinite(m.p).all():
            raise ValueError(name)
        glb(models / (name + ".glb"), {"blades": m})

    for name, make in grass_kinds().items():
        near = make(60, 4, 1)["blades"]
        height = np.percentile(np.array(near.p)[:, 1], 92)
        tone = np.percentile(np.array(near.c)[:, :3], 70, axis=0)
        states = ["", "young", "old"]
        if name in ("meadow grass", "wet grass", "arching grass"):
            states.append("dry")
        if name == "clover grass":
            states.append("trampled")
        for state in states:
            key = (state + " " + name).strip()
            if state:
                for part, b, s, w in [("", 60, 4, 1), (" middle", 25, 2, 1.9), (" far", 11, 2, 3.4)]:
                    write(key + part, age(make(b, s, w)["blades"], state))
            close = make(60, 4, 1)["blades"]
            map_blades(close)
            write(key + " - Hybrid", age(close, state))
            # Distribute tips across fans instead of taking the first four from one foot.
            order = [0, 9, 15, 23, 31, 39, 43, 51, 2, 10, 16, 24, 32, 40, 44, 52]
            for part, count, width in [(" middle", 16, 2.85), (" far", 4, 7.3)]:
                opaque = make(0, 2, width, order[:count])["blades"]
                write(key + " - Geometry" + part, age(opaque, state), count*3, count*3)
                hybrid = make(0, 2, 1.8 if count == 16 else 3.1, order[:count-2])["blades"]
                map_blades(hybrid)
                bases(hybrid, height*.84, tone)
                write(key + " - Hybrid" + part, age(hybrid, state), count*3, count*3)
    close = reed(3, 13, .42, 2.)["blades"]
    map_blades(close)
    write("reed - Hybrid", close)
    write("reed - Geometry far", light_reed(False), 42, 42)
    write("reed - Hybrid far", light_reed(True), 48, 48)


if __name__ == "__main__":
    generate(Path(sys.argv[1]))
