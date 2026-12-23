"""Writes face.glb: a head without bones, with the shapes smile, open and blink and the clip talk. For tests and as a sample.

Run from this folder: python make_face.py. Uses only the standard library. Output is deterministic.
Shapes are in the file in the three ways that tools write them: in full, only the vertices that move, and nothing.
"""
import json, math, struct

SHAPES = ["smile", "open", "blink"]
unit = lambda v: tuple(c / (math.hypot(*v) or 1) for c in v)

def ball(centre, size, rings, sides, wrap=None):  # wrap(x, y, z): moves a point after the ball is made.
    pos, nrm, idx = [], [], []
    for r in range(rings + 1):
        for k in range(sides + 1):
            a, b = math.pi * r / rings, 2 * math.pi * k / sides
            n = (math.sin(a) * math.sin(b), math.cos(a), math.sin(a) * math.cos(b))
            p = tuple(c + s * v for c, s, v in zip(centre, size, n))
            pos.append(wrap(*p) if wrap else p)
            nrm.append(unit(tuple(v / s for v, s in zip(n, size))))
    for r in range(rings):
        for k in range(sides):
            i = r * (sides + 1) + k
            idx += [i, i + sides + 1, i + 1, i + 1, i + sides + 1, i + sides + 2]
    return pos, nrm, idx
def join(*meshes):
    pos, nrm, idx = [], [], []
    for p, n, i in meshes:
        idx += [k + len(pos) for k in i]
        pos += p
        nrm += n
    return pos, nrm, idx

HEAD, MOUTH = (0, .3, 0), .2  # The middle of the head, and the height of the mouth.
front = lambda x, y: .24 * math.sqrt(max(0, 1 - (x / .22) ** 2 - ((y - .3) / .3) ** 2))
head = join(ball(HEAD, (.22, .3, .24), 24, 32), ball((0, .29, .24), (.025, .045, .035), 8, 12), ball((.22, .3, 0), (.02, .05, .035), 8, 12), ball((-.22, .3, 0), (.02, .05, .035), 8, 12))
eyes = join(*(ball((x, .37, front(x, .37)), (.026, .034, .012), 10, 14) for x in (.08, -.08)))
mouth = ball((0, MOUTH, 0), (.075, .012, .012), 8, 24, lambda x, y, z: (x, y, z + front(x, MOUTH)))

def moves(mesh, f):
    return [tuple(a - b for a, b in zip(f(*p), p)) for p in mesh[0]]
def smile(x, y, z):  # The corners go up.
    y += 9 * x * x - .012
    return x * 1.15, y, z + front(x * 1.15, y) - front(x, MOUTH)
def opened(x, y, z):
    y = MOUTH + (y - MOUTH) * (4.5 if y < MOUTH else 2)
    return x * .8, y, z
def cheeks(x, y, z):
    near = math.exp(-((abs(x) - .12) ** 2 + (y - .27) ** 2) / .003) if z > 0 else 0
    return x, y + .012 * near, z + .014 * near
def jaw(x, y, z):
    return x, y - .03 * max(0, min(1, (.2 - y) / .15)), z
def blink(x, y, z):
    return x, .365 + (y - .37) * .12, z
flat = [tuple(a - b for a, b in zip(unit((n[0], n[1] / .12, n[2])), n)) for n in eyes[1]]

buffer, views, accessors = bytearray(), [], []
def view(values, letter):
    data = struct.pack("<%d%s" % (len(values), letter), *values)
    while len(buffer) % 4:
        buffer.append(0)
    views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(data)})
    buffer.extend(data)
    return len(views) - 1
def limits(rows):
    rows = [struct.unpack("<%df" % len(r), struct.pack("<%df" % len(r), *r)) for r in rows]
    return {"min": [min(c) for c in zip(*rows)], "max": [max(c) for c in zip(*rows)]}
def add(a):
    accessors.append(a)
    return len(accessors) - 1
def vectors(rows):
    return add({"bufferView": view([c for r in rows for c in r], "f"), "componentType": 5126, "count": len(rows), "type": "VEC3", **limits(rows)})
def numbers(values, letter="f", kind=5126):
    return add({"bufferView": view(values, letter), "componentType": kind, "count": len(values), "type": "SCALAR", **(limits([[v] for v in values]) if letter == "f" else {})})
def sparse(rows):
    at = [i for i, r in enumerate(rows) if math.hypot(*r) > 1e-5]
    return add({"componentType": 5126, "count": len(rows), "type": "VEC3", **limits([rows[i] for i in at] + [(0, 0, 0)]),
                "sparse": {"count": len(at), "indices": {"bufferView": view(at, "H"), "componentType": 5123}, "values": {"bufferView": view([c for i in at for c in rows[i]], "f")}}})
def nothing(mesh):
    return add({"componentType": 5126, "count": len(mesh[0]), "type": "VEC3", "min": [0, 0, 0], "max": [0, 0, 0]})
def primitive(mesh, material, targets):
    return {"attributes": {"POSITION": vectors(mesh[0]), "NORMAL": vectors(mesh[1])}, "indices": numbers(mesh[2], "H", 5123), "material": material, "targets": targets}

primitives = [primitive(head, 0, [{"POSITION": sparse(moves(head, cheeks))}, {"POSITION": sparse(moves(head, jaw))}, {"POSITION": nothing(head)}]),
              primitive(eyes, 1, [{"POSITION": nothing(eyes)}, {"POSITION": nothing(eyes)}, {"POSITION": vectors(moves(eyes, blink)), "NORMAL": vectors(flat)}]),
              primitive(mouth, 2, [{"POSITION": vectors(moves(mouth, smile))}, {"POSITION": vectors(moves(mouth, opened))}, {"POSITION": nothing(mouth)}])]
times = [k / 10 for k in range(31)]
talk = []
for t in times:
    speak = max(0, math.sin(t * 9) * .6 + math.sin(t * 15) * .4) if t < 2 else 0
    talk += [0, round(speak, 4), 1 if abs(t - 2.5) < .01 else 0]
def paint(name, r, g, b, rough):
    return {"name": name, "pbrMetallicRoughness": {"baseColorFactor": [r, g, b, 1], "metallicFactor": 0, "roughnessFactor": rough}}
document = {"asset": {"version": "2.0", "generator": "Engine make_face.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "Face", "mesh": 0}],
            "meshes": [{"name": "Face", "primitives": primitives, "weights": [0, 0, 0], "extras": {"targetNames": SHAPES}}],
            "materials": [paint("Skin", .75, .45, .3, .6), paint("Eyes", .02, .02, .03, .2), paint("Mouth", .3, .04, .05, .5)],
            "animations": [{"name": "talk", "samplers": [{"input": numbers(times), "output": numbers(talk), "interpolation": "LINEAR"}],
                            "channels": [{"sampler": 0, "target": {"node": 0, "path": "weights"}}]}],
            "accessors": accessors, "bufferViews": views}
while len(buffer) % 4:
    buffer.append(0)
document["buffers"] = [{"byteLength": len(buffer)}]
doc = json.dumps(document, separators=(",", ":")).encode()
doc += b" " * (-len(doc) % 4)
glb = struct.pack("<III", 0x46546C67, 2, 28 + len(doc) + len(buffer)) + struct.pack("<II", len(doc), 0x4E4F534A) + doc
glb += struct.pack("<II", len(buffer), 0x004E4942) + bytes(buffer)
with open("face.glb", "wb") as f:
    f.write(glb)
print("face.glb", len(glb), "bytes")
