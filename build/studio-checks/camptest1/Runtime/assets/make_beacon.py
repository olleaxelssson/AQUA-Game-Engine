"""Writes beacon.gltf (data URIs) and beacon.glb (binary chunk) for importer tests and the Studio sample.

Run from this folder: python make_beacon.py. Uses only the standard library. Output is deterministic.
"""
import base64, json, math, struct, zlib

def png(w, h, pixel):
    rows = b"".join(b"\0" + bytes(c for x in range(w) for c in pixel(x, y)) for y in range(h))
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))

N = 32
images = [
    png(N, N, lambda x, y: (200, 196, 186, 255) if (x // 8 + y // 8) % 2 else (120, 116, 110, 255)),
    # Raised bumps: normals tilt away from each 8x8 cell centre.
    png(N, N, lambda x, y: (int(128 + 90 * math.sin((x % 8 - 3.5) / 3.5 * 1.2)),
                            int(128 + 90 * math.sin((y % 8 - 3.5) / 3.5 * 1.2)), 220, 255)),
    # Roughness in green, metallic in blue: polished metal stripes on rough stone.
    png(N, N, lambda x, y: (255, 60, 255, 255) if y % 16 < 4 else (255, 230, 0, 255)),
]

def cube(lo, hi, tangents):
    pos, nrm, uv, tan, idx = [], [], [], [], []
    for axis in range(3):
        for sign in (-1, 1):
            base = len(pos)
            u_axis, v_axis = (axis + 1) % 3, (axis + 2) % 3
            for a, b in ((0, 0), (1, 0), (1, 1), (0, 1)):
                p = [0.0] * 3
                p[axis] = hi[axis] if sign > 0 else lo[axis]
                p[u_axis] = lo[u_axis] + a * (hi[u_axis] - lo[u_axis])
                p[v_axis] = lo[v_axis] + b * (hi[v_axis] - lo[v_axis])
                n = [0.0] * 3
                n[axis] = float(sign)
                t = [0.0] * 3
                t[u_axis] = 1.0
                pos.append(p); nrm.append(n); uv.append([a, b]); tan.append(t + [float(sign)])
            quad = [0, 1, 2, 0, 2, 3] if sign > 0 else [0, 2, 1, 0, 3, 2]
            idx += [base + i for i in quad]
    return pos, nrm, uv, tan if tangents else None, idx

buffer = bytearray()
views, accessors = [], []

def add(data, target=None):
    while len(buffer) % 4:
        buffer.append(0)
    views.append({"buffer": 0, "byteOffset": len(buffer), "byteLength": len(data), **({"target": target} if target else {})})
    buffer.extend(data)
    return len(views) - 1

def accessor(values, kind, comp=5126):
    flat = [c for v in values for c in (v if isinstance(v, list) else [v])]
    data = struct.pack("<%d%s" % (len(flat), "f" if comp == 5126 else "H"), *flat)
    a = {"bufferView": add(data, 34962 if comp == 5126 else 34963), "componentType": comp, "count": len(values), "type": kind}
    if kind == "VEC3" and comp == 5126 and values and isinstance(values[0], list) and len(values[0]) == 3:
        a["min"] = [min(v[i] for v in values) for i in range(3)]
        a["max"] = [max(v[i] for v in values) for i in range(3)]
    accessors.append(a)
    return len(accessors) - 1

def primitive(lo, hi, material, tangents=False):
    pos, nrm, uv, tan, idx = cube(lo, hi, tangents)
    attrs = {"POSITION": accessor(pos, "VEC3"), "NORMAL": accessor(nrm, "VEC3"), "TEXCOORD_0": accessor(uv, "VEC2")}
    if tan:
        attrs["TANGENT"] = accessor(tan, "VEC4")
    return {"attributes": attrs, "indices": accessor(idx, "SCALAR", 5123), "material": material}

meshes = [
    {"name": "Base", "primitives": [primitive([-.6, 0, -.6], [.6, .9, .6], 0), primitive([-.25, .9, -.25], [.25, 1.1, .25], 1)]},
    {"name": "Lamp", "primitives": [primitive([-.5, -.5, -.5], [.5, .5, .5], 1, tangents=True)]},
]
materials = [
    {"name": "Stone", "pbrMetallicRoughness": {"baseColorFactor": [1, .95, .9, 1], "metallicFactor": 1, "roughnessFactor": 1,
                                               "baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 2}},
     "normalTexture": {"index": 1, "scale": 1}},
    {"name": "Glow", "pbrMetallicRoughness": {"baseColorFactor": [1, .8, .5, 1], "metallicFactor": 0, "roughnessFactor": .5},
     "emissiveFactor": [1, .45, .1]},
]
half = math.radians(30) / 2
nodes = [
    {"name": "Beacon", "rotation": [0, math.sin(half), 0, math.cos(half)], "mesh": 0, "children": [1, 2]},
    {"name": "Lamp", "matrix": [.4, 0, 0, 0, 0, .4, 0, 0, 0, 0, .4, 0, 0, 1.45, 0, 1], "mesh": 1},
    {"name": "Anchor", "translation": [.9, 0, 0], "scale": [.01, .01, .01]},
]
textures = [{"source": i} for i in range(3)]

def document(image_entries, buffer_entry):
    return {"asset": {"version": "2.0", "generator": "Engine make_beacon.py"}, "scene": 0,
            "scenes": [{"nodes": [0]}], "nodes": nodes, "meshes": meshes, "materials": materials,
            "textures": textures, "images": image_entries, "accessors": accessors,
            "bufferViews": views, "buffers": [buffer_entry]}

geometry_views = list(views)
# Text glTF: images and buffer as data URIs.
gltf = document([{"uri": "data:image/png;base64," + base64.b64encode(p).decode()} for p in images],
                {"byteLength": len(buffer), "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buffer)).decode()})
with open("beacon.gltf", "w", newline="\n") as f:
    json.dump(gltf, f, indent=1)
# GLB: images in buffer views of the binary chunk.
image_entries = [{"bufferView": add(p), "mimeType": "image/png"} for p in images]
while len(buffer) % 4:
    buffer.append(0)
doc = json.dumps(document(image_entries, {"byteLength": len(buffer)}), separators=(",", ":")).encode()
doc += b" " * (-len(doc) % 4)
glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(doc) + 8 + len(buffer))
glb += struct.pack("<II", len(doc), 0x4E4F534A) + doc + struct.pack("<II", len(buffer), 0x004E4942) + bytes(buffer)
with open("beacon.glb", "wb") as f:
    f.write(glb)
print("beacon.gltf", "beacon.glb", len(glb), "bytes")
