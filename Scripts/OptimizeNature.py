"""Run Blender in background with -P Scripts/OptimizeNature.py -- OUTPUT_DIRECTORY.

Export the supplied forest sources without changing the editable Blender files.
"""
import sys
from random import Random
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
            # Six bent blades in each original clump of twelve. Alternate the retained fan.
            blade = i // 7
            if (blade + blade // 12) % 2:
                continue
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
                coords[j] = middle.lerp(coords[j], 2.85)
            for tri in ((a, d, c), (c, d, tip)):
                emit(tri, m)
    else:
        rng = Random(231)
        i = leaf = 0
        while i < len(mesh.polygons):
            face = polys[i]
            m = mapping(face)
            start = face.vertices[0]
            if len(m) == 3:
                # Reuse 12 triangles per twig: two broad leaves (4 each) and two narrow tips (2 each).
                idx = leaf % 17
                leaf += 1
                if idx not in (0, 6, 10, 16):
                    i += 6
                    continue
                # Both halves share the midrib. Derive a local frame from the source
                # leaf so the attachment and the spiral around each twig stay intact.
                for part in polys[i:i + 6]:
                    m.update(mapping(part))
                assert set(m) == set(range(start, start + 7))
                base = coords[start]
                stem = coords[start + 3] - base
                axis = stem.normalized()
                normal = axis.cross(coords[start + 1] - coords[start + 5]).normalized()
                side = normal.cross(axis)
                broad = idx in (0, 10)
                length = stem.length * rng.uniform(1.62, 1.88)
                half = length * (rng.uniform(.26, .32) if broad else rng.uniform(.17, .245))
                bend = rng.uniform(.12, .32)
                shoulder = rng.uniform(.35, .48)
                coords[start + 3] = base + axis * length
                normals[start] = (normal - axis * .13).normalized()
                normals[start + 3] = (normal + axis * .29).normalized()

                # The atlas has two vertical vein columns. Keep the ridge on
                # the central vein and sample more lateral veins per blade.
                u, v = m[start]
                v = .018 + (v - .01) * .75
                m[start] = Vector((u, v))
                m[start + 3] = Vector((u, v + .39))
                for j, sign in ((start + 1, 1), (start + 5, -1)):
                    stations = [(j, shoulder, 1.)]
                    if broad:
                        stations = [(j, .32, 1.), (j + sign, .69, .79)]
                    for k, at, weight in stations:
                        t = at + rng.uniform(-.04, .04)
                        width = weight * half * rng.uniform(.92, 1.08)
                        coords[k] = base + axis * (length * t) + (side * sign - normal * bend) * width
                        normals[k] = (normal + side * (sign * bend * 1.7) + axis * (t - .5) * .55).normalized()
                        m[k] = Vector((u + sign * .104 * weight, v + .39 * t))
                triangles = ((0, 3, 1), (1, 3, 2), (0, 5, 3), (5, 4, 3)) if broad else ((0, 3, 1), (0, 5, 3))
                for tri in triangles:
                    emit(tuple(start + k for k in tri), m)
                i += 6
            elif len(m) in (6, 9, 18):
                # The wood is a sweep of equal rings between two caps. Keep the
                # bend stations and UV seam, spending fewer sides on thinner stems.
                sides = len(m)
                keep = [0, 2, 4] if sides == 6 else [k for k in range(sides) if k % 3 != 1]
                end = i + 1
                while len(polys[end].vertices) == 4:
                    end += sides
                assert len(polys[end].vertices) == sides
                for cap in (face, polys[end]):
                    base = min(cap.vertices)
                    emit(tuple(k for k in cap.vertices if k - base in keep), mapping(cap))
                for row in range(i + 1, end, sides):
                    for left, right in zip(keep, keep[1:] + [sides]):
                        first_side, last_side = polys[row + left], polys[row + right - 1]
                        a, _, _, d = first_side.vertices
                        _, b, c, _ = last_side.vertices
                        emit((a, b, c, d), mapping(first_side) | mapping(last_side))
                i = end + 1
            elif len(m) == 4 and len(set(tuple(t) for t in m.values())) == 1:
                # The smallest twigs taper to 1.8 mm. Replace both caps and
                # four sides with a single four-sided point inside the leaves.
                # Give the taper enough width to remain visible between the larger leaves.
                center = face.center.copy()
                for vertex in face.vertices:
                    coords[vertex] = center.lerp(coords[vertex], 1.7)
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
            modifier.ratio = .06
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
