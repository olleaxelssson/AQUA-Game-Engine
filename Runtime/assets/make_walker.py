"""Writes walker.glb: a figure with bones, soft joints and the clips idle, walk, wave and stride. For tests and as a sample.

Run from this folder: python make_walker.py. Uses only the standard library. Output is deterministic.
Like files from other tools, its bones are below a node that is turned and a hundred times smaller.
"""
import json, math, struct

BONES = [  # Name, parent, place in meters. The figure looks along +Z.
    ("hips", None, (0, .95, 0)), ("spine", "hips", (0, 1.15, 0)), ("head", "spine", (0, 1.5, 0)),
    ("l_thigh", "hips", (.1, .92, 0)), ("l_shin", "l_thigh", (.1, .5, 0)), ("l_foot", "l_shin", (.1, .08, 0)),
    ("r_thigh", "hips", (-.1, .92, 0)), ("r_shin", "r_thigh", (-.1, .5, 0)), ("r_foot", "r_shin", (-.1, .08, 0)),
    ("l_arm", "spine", (.22, 1.4, 0)), ("l_fore", "l_arm", (.22, 1.14, 0)),
    ("r_arm", "spine", (-.22, 1.4, 0)), ("r_fore", "r_arm", (-.22, 1.14, 0)),
]
index = {b[0]: i for i, b in enumerate(BONES)}
place = {b[0]: b[2] for b in BONES}

SIDES = 12
def tube(mesh, rings):  # Rings from the bottom up: centre, radius across, radius along, bone weights.
    pos, nrm, joints, weights, idx = mesh
    base = len(pos)
    for (x, y, z), rx, rz, w in rings:
        w = list(w.items()) + [(None, 0)] * (4 - len(w))
        for k in range(SIDES):
            a = 2 * math.pi * k / SIDES
            pos.append((x + rx * math.cos(a), y, z + rz * math.sin(a)))
            n = (math.cos(a) / rx, 0, math.sin(a) / rz)
            size = math.hypot(*n)
            nrm.append(tuple(c / size for c in n))
            joints.append([index[b] if b else 0 for b, _ in w])
            weights.append([v for _, v in w])
    for r in range(len(rings) - 1):
        for k in range(SIDES):
            a, b = base + r * SIDES + k, base + r * SIDES + (k + 1) % SIDES
            idx += [a, a + SIDES, b, b, a + SIDES, b + SIDES]
    for r, up in ((0, -1), (len(rings) - 1, 1)):  # Caps with their own corners.
        first = len(pos)
        for k in range(SIDES):
            i = base + r * SIDES + k
            pos.append(pos[i]); nrm.append((0, up, 0)); joints.append(joints[i]); weights.append(weights[i])
        for k in range(1, SIDES - 1):
            idx += [first, first + k + 1, first + k] if up > 0 else [first, first + k, first + k + 1]

clothes, skin = ([], [], [], [], []), ([], [], [], [], [])
for s, x in (("l", .1), ("r", -.1)):
    thigh, shin, foot, arm, fore = (f"{s}_{b}" for b in ("thigh", "shin", "foot", "arm", "fore"))
    tube(clothes, [((x, .06, 0), .05, .06, {shin: 1}), ((x, .42, 0), .06, .065, {shin: 1}), ((x, .5, 0), .062, .068, {shin: .5, thigh: .5}),
                   ((x, .58, 0), .065, .072, {thigh: 1}), ((x, .84, 0), .085, .1, {thigh: 1}), ((x, .96, 0), .08, .1, {thigh: .4, "hips": .6})])
    tube(clothes, [((x, 0, .05), .05, .12, {foot: 1}), ((x, .08, .03), .045, .09, {foot: 1})])
    x *= 2.2
    tube(skin, [((x, .84, 0), .035, .045, {fore: 1}), ((x, 1.08, 0), .036, .04, {fore: 1}), ((x, 1.14, 0), .038, .042, {fore: .5, arm: .5}),
                ((x, 1.2, 0), .04, .045, {arm: 1})])
    tube(clothes, [((x, 1.18, 0), .048, .053, {arm: 1}), ((x, 1.42, 0), .055, .06, {arm: 1})])
tube(clothes, [((0, .9, 0), .17, .12, {"hips": 1}), ((0, 1.08, 0), .15, .11, {"hips": .6, "spine": .4}), ((0, 1.2, 0), .16, .11, {"spine": 1}),
               ((0, 1.4, 0), .2, .12, {"spine": 1}), ((0, 1.46, 0), .1, .08, {"spine": 1})])
tube(skin, [((0, 1.44, 0), .05, .05, {"spine": 1}), ((0, 1.52, 0), .055, .055, {"head": 1}), ((0, 1.56, .01), .08, .09, {"head": 1}),
            ((0, 1.68, .01), .095, .11, {"head": 1}), ((0, 1.76, 0), .06, .07, {"head": 1})])
tube(skin, [((0, 1.61, .12), .015, .02, {"head": 1}), ((0, 1.66, .115), .01, .012, {"head": 1})])  # A nose shows the front.

buffer, views, accessors = bytearray(), [], []
def accessor(values, kind, comp=5126, target=None):
    flat = [c for v in values for c in (v if isinstance(v, (list, tuple)) else [v])]
    data = struct.pack("<%d%s" % (len(flat), {5126: "f", 5123: "H", 5121: "B"}[comp]), *flat)
    while len(buffer) % 4:
        buffer.append(0)
    views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(data), **({"target": target} if target else {})})
    buffer.extend(data)
    a = {"bufferView": len(views) - 1, "componentType": comp, "count": len(values), "type": kind}
    if kind in ("VEC3", "SCALAR") and comp == 5126:
        rows = [struct.unpack("<%df" % len(r), struct.pack("<%df" % len(r), *r)) for r in (v if isinstance(v, (list, tuple)) else [v] for v in values)]
        a["min"], a["max"] = [min(c) for c in zip(*rows)], [max(c) for c in zip(*rows)]
    accessors.append(a)
    return len(accessors) - 1

def primitive(mesh, material):
    pos, nrm, joints, weights, idx = mesh
    return {"attributes": {"POSITION": accessor(pos, "VEC3", target=34962), "NORMAL": accessor(nrm, "VEC3", target=34962),
                           "JOINTS_0": accessor(joints, "VEC4", 5121, 34962), "WEIGHTS_0": accessor(weights, "VEC4", target=34962)},
            "indices": accessor(idx, "SCALAR", 5123, 34963), "material": material}

H = math.sqrt(.5)
def turn(axis, degrees):
    a = math.radians(degrees) / 2
    return [math.sin(a) if axis == "x" else 0, math.sin(a) if axis == "y" else 0, math.sin(a) if axis == "z" else 0, math.cos(a)]
def times(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz]

# Node 0 stands the bones up from Z to Y and counts in centimeters. Bone n is node n + 2, node 1 has the mesh.
upright = [H, 0, 0, H]
nodes = [{"name": "Armature", "rotation": [-H, 0, 0, H], "scale": [.01] * 3, "children": [1, 2]}, {"name": "Body", "mesh": 0, "skin": 0}]
def hips(x, y, z):  # Meters to centimeters with Z up.
    return [x * 100, -z * 100, y * 100]
for name, parent, at in BONES:
    from_ = place[parent] if parent else (0, 0, 0)
    n = {"name": name, "translation": [round((a - b) * 100, 4) for a, b in zip(at, from_)] if parent else hips(*at)}
    if not parent:
        n["rotation"] = upright
    children = [index[b[0]] + 2 for b in BONES if b[1] == name]
    if children:
        n["children"] = children
    nodes.append(n)
binds = [[100, 0, 0, 0, 0, 100, 0, 0, 0, 0, 100, 0, -x * 100, -y * 100, -z * 100, 1] for _, _, (x, y, z) in BONES]

def clip(name, length, count, turns, lift=None, go=0):  # go: meters forward in one round.
    at = accessor([length * k / count for k in range(count + 1)], "SCALAR")
    samplers, channels = [], []
    def track(bone, path, kind, values):
        samplers.append({"input": at, "output": accessor(values, kind), "interpolation": "LINEAR"})
        channels.append({"sampler": len(samplers) - 1, "target": {"node": index[bone] + 2, "path": path}})
    phases = [2 * math.pi * k / count for k in range(count + 1)]
    for bone, (axis, angle) in turns.items():
        track(bone, "rotation", "VEC4", [times(upright, turn(axis, angle(p))) if bone == "hips" else turn(axis, angle(p)) for p in phases])
    if lift:
        track("hips", "translation", "VEC3", [hips(0, .95 + lift(p), go * p / (2 * math.pi)) for p in phases])
    return {"name": name, "samplers": samplers, "channels": channels}
sin = math.sin
idle = clip("idle", 2, 16, {
    "spine": ("x", lambda p: 1.5 * sin(p)), "head": ("y", lambda p: 8 * sin(p)),
    "l_arm": ("x", lambda p: 2 * sin(p)), "r_arm": ("x", lambda p: -2 * sin(p)),
    "l_fore": ("x", lambda p: -10), "r_fore": ("x", lambda p: -10)}, lambda p: .004 * sin(p) - .004)
steps = {
    "hips": ("y", lambda p: 6 * sin(p)), "spine": ("y", lambda p: -10 * sin(p)),
    "l_thigh": ("x", lambda p: 28 * sin(p)), "r_thigh": ("x", lambda p: -28 * sin(p)),
    "l_shin": ("x", lambda p: 24 - 22 * math.cos(p + 2.6)), "r_shin": ("x", lambda p: 24 + 22 * math.cos(p + 2.6)),
    "l_foot": ("x", lambda p: -8 * sin(p)), "r_foot": ("x", lambda p: 8 * sin(p)),
    "l_arm": ("x", lambda p: -26 * sin(p)), "r_arm": ("x", lambda p: 26 * sin(p)),
    "l_fore": ("x", lambda p: -24 + 10 * sin(p)), "r_fore": ("x", lambda p: -24 - 10 * sin(p))}
walk = clip("walk", 1, 24, steps, lambda p: .02 * math.cos(2 * p) - .03)
wave = clip("wave", 1, 16, {"r_arm": ("z", lambda p: -150), "r_fore": ("z", lambda p: 25 * sin(p))})  # Only the arm has keys.
stride = clip("stride", 1, 24, steps, lambda p: .02 * math.cos(2 * p) - .03, 1.2)  # As walk, but it goes forward itself, for RootMotion.

document = {"asset": {"version": "2.0", "generator": "Engine make_walker.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": nodes,
            "meshes": [{"name": "Body", "primitives": [primitive(clothes, 0), primitive(skin, 1)]}],
            "materials": [{"name": "Clothes", "pbrMetallicRoughness": {"baseColorFactor": [.09, .3, .42, 1], "metallicFactor": 0, "roughnessFactor": .8}},
                          {"name": "Skin", "pbrMetallicRoughness": {"baseColorFactor": [.75, .45, .3, 1], "metallicFactor": 0, "roughnessFactor": .6}}],
            "skins": [{"joints": [i + 2 for i in range(len(BONES))], "skeleton": 2, "inverseBindMatrices": accessor(binds, "MAT4")}],
            "animations": [idle, walk, wave, stride], "accessors": accessors, "bufferViews": views}
while len(buffer) % 4:
    buffer.append(0)
document["buffers"] = [{"byteLength": len(buffer)}]
doc = json.dumps(document, separators=(",", ":")).encode()
doc += b" " * (-len(doc) % 4)
glb = struct.pack("<III", 0x46546C67, 2, 28 + len(doc) + len(buffer)) + struct.pack("<II", len(doc), 0x4E4F534A) + doc
glb += struct.pack("<II", len(buffer), 0x004E4942) + bytes(buffer)
with open("walker.glb", "wb") as f:
    f.write(glb)
print("walker.glb", len(glb), "bytes")
