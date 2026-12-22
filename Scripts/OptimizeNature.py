"""Run Blender in background with -P Scripts/OptimizeNature.py -- OUTPUT_DIRECTORY.

Export the supplied forest sources without changing the editable Blender files.
"""
import sys
from pathlib import Path

import bpy
from mathutils import Vector

assets = Path(__file__).resolve().parents[1] / "Runtime" / "assets"
output = Path(sys.argv[sys.argv.index("--") + 1]).resolve()
output.mkdir(parents=True, exist_ok=True)


def simplify(obj):
    mesh = obj.data
    print("Processing", obj.name, flush=True)
    polys = list(mesh.polygons)
    coords = [v.co.copy() for v in mesh.vertices]
    corners = [loop.vertex_index for loop in mesh.loops]
    data = [0.0] * (2 * len(corners))
    mesh.uv_layers.active.data.foreach_get("uv", data)
    uv = [Vector(data[i:i + 2]) for i in range(0, len(data), 2)]
    normals = [v.vector.copy() for v in mesh.vertex_normals]
    faces, tex = [], []

    def emit(indices, mapping):
        faces.append(indices)
        tex.extend(mapping[i] for i in indices)

    def mapping(poly):
        return {corners[i]: uv[i] for i in poly.loop_indices}

    if obj.name == "Grass":
        # A rooted kite with a wider bend preserves coverage and the original tip.
        shading = [n.vector.copy() for n in mesh.corner_normals]
        for i in range(0, len(coords), 7):
            a, b, c, d, e, f, tip = range(i, i + 7)
            for j in (c, d):
                coords[j] = coords[j].lerp(coords[j + 2], .32)
            m = {}
            for face in polys[i // 7 * 3:i // 7 * 3 + 3]:
                m.update(mapping(face))
                for k in face.loop_indices:
                    normals[corners[k]] = shading[k]
            for j in (c, d):
                m[j] = m[j].lerp(m[j + 2], .32)
                normals[j] = normals[j].lerp(normals[j + 2], .32).normalized()
            coords[a] = (coords[a] + coords[b]) / 2
            m[a] = (m[a] + m[b]) / 2
            middle = (coords[c] + coords[d]) / 2
            for j in (c, d):
                coords[j] = middle.lerp(coords[j], 1.65)
            for tri in ((a, d, c), (c, d, tip)):
                emit(tri, m)
    else:
        i = 0
        while i < len(mesh.polygons):
            face = polys[i]
            m = mapping(face)
            start = face.vertices[0]
            if len(m) == 3:
                # Retain the stem and tip. Widen the shoulders to keep projected leaf area.
                for part in polys[i:i + 6]:
                    m.update(mapping(part))
                assert set(m) == set(range(start, start + 7))
                mid = (coords[start + 1] + coords[start + 5]) / 2
                for j, k in ((start + 1, start + 2), (start + 5, start + 4)):
                    coords[j] = mid.lerp(coords[j], 1.16) + (mid - coords[start]) * .25
                    normals[j] = normals[j].lerp(normals[k], .35).normalized()
                    m[j] = m[j].lerp(m[k], .35)
                for tri in ((0, 3, 1), (0, 5, 3)):
                    emit(tuple(start + k for k in tri), m)
                i += 6
            elif len(m) == 4 and len(set(tuple(t) for t in m.values())) == 1:
                # The smallest twigs taper to 1.8 mm. Replace both caps and
                # four sides with a single four-sided point inside the leaves.
                tip = start + 1
                coords[tip] = sum(coords[tip:tip + 4], Vector()) / 4
                for side in polys[i + 1:i + 5]:
                    a, b, c, d = side.vertices
                    t = mapping(side)
                    t[tip] = (t[c] + t[d]) / 2
                    emit((a, b, tip), t)
                i += 6
            else:
                emit(tuple(face.vertices), m)
                i += 1

    used = sorted({i for face in faces for i in face})
    remap = {old: new for new, old in enumerate(used)}
    new = bpy.data.meshes.new(obj.name + " runtime")
    new.from_pydata([coords[i] for i in used], [], [[remap[i] for i in f] for f in faces])
    new.update()
    assert not new.validate()
    layer = new.uv_layers.new()
    layer.data.foreach_set("uv", [x for t in tex for x in t])
    new.polygons.foreach_set("use_smooth", [True] * len(faces))
    new.normals_split_custom_set_from_vertices([normals[i] for i in used])
    new.materials.append(mesh.materials[0])
    obj.data = new


for source, names in (("nature", ("Stone", "Tree")), ("branch", ("Branch",)), ("grass", ("Grass",))):
    bpy.ops.wm.open_mainfile(filepath=str(assets / (source + ".blend")))
    for name in names:
        obj = bpy.data.objects[name]
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        obj.location = (0, 0, 0)
        if name == "Stone":
            # Edge collapses can move the base below the floor. Match the source bounds.
            bounds = [Vector(corner) for corner in obj.bound_box]
            modifier = obj.modifiers.new("Preserve ridges", "DECIMATE")
            modifier.ratio = .20
            bpy.ops.object.modifier_apply(modifier=modifier.name)
            for axis in range(3):
                low = min(v[axis] for v in bounds)
                high = max(v[axis] for v in bounds)
                start = min(v.co[axis] for v in obj.data.vertices)
                end = max(v.co[axis] for v in obj.data.vertices)
                for v in obj.data.vertices:
                    v.co[axis] = low + (v.co[axis] - start) * (high - low) / (end - start)
            obj.data.update()
        else:
            simplify(obj)
        obj.data.calc_loop_triangles()
        print(name, len(obj.data.loop_triangles))
        bpy.ops.export_scene.gltf(filepath=str(output / (name.lower() + ".glb")),
                                 use_selection=True, export_format="GLB")
