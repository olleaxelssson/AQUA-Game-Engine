"""Writes painted.glb for the tests of vertex colors (COLOR_0). Three squares: a gradient in floats without alpha; bytes with alpha and holes
(alphaMode MASK); and one without colors. Run from this folder: python make_painted.py. Uses only the standard library."""
import json, struct

data, views, access = b"", [], []


def put(values, form, kind, component, normalized=False):
    global data
    data += b"\0" * (-len(data) % 4)
    raw = b"".join(struct.pack("<" + form, *v) for v in values)
    views.append({"buffer": 0, "byteOffset": len(data), "byteLength": len(raw)})
    access.append({"bufferView": len(views) - 1, "componentType": component, "count": len(values), "type": kind} | ({"normalized": True} if normalized else {}))
    data += raw
    return len(access) - 1


primitives = []
for i, color in enumerate((([(1, 0, 0), (0, 1, 0), (0, 0, 1), (.5, .5, .5)], "3f", "VEC3", 5126), ([(255, 128, 0, 255), (255, 128, 0, 0), (255, 128, 0, 128), (255, 128, 0, 255)], "4B", "VEC4", 5121), None)):
    p = [(x + 1.5 * i, y, 0.) for x, y in ((0, 0), (1, 0), (1, 1), (0, 1))]
    a = {"POSITION": put(p, "3f", "VEC3", 5126), "NORMAL": put([(0., 0., 1.)] * 4, "3f", "VEC3", 5126), "TEXCOORD_0": put([(0., 1.), (1., 1.), (1., 0.), (0., 0.)], "2f", "VEC2", 5126)}
    access[a["POSITION"]] |= {"min": [min(v[k] for v in p) for k in range(3)], "max": [max(v[k] for v in p) for k in range(3)]}
    if color:
        a["COLOR_0"] = put(*color, color[3] == 5121)
    primitives.append({"attributes": a, "indices": put([(k,) for k in (0, 1, 2, 0, 2, 3)], "H", "SCALAR", 5123), "material": i})
materials = [{"name": "Gradient", "pbrMetallicRoughness": {"baseColorFactor": [.5, 1, 1, 1]}}, {"name": "Holes", "alphaMode": "MASK", "alphaCutoff": .5}, {"name": "Plain"}]
j = json.dumps({"asset": {"version": "2.0", "generator": "make_painted.py"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": "Painted"}], "materials": materials,
                "meshes": [{"name": "Painted", "primitives": primitives, "extras": {"aqua_vegetation": "leaves"}}], "buffers": [{"byteLength": len(data)}], "bufferViews": views, "accessors": access}).encode()
j += b" " * (-len(j) % 4)
data += b"\0" * (-len(data) % 4)
with open("painted.glb", "wb") as f:
    f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(data)) + struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(data), 0x004E4942) + data)
