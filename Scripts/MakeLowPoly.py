"""Blender 5.1 background script. Build an editable AQUA asset library and render its contact sheet."""
from math import radians
from pathlib import Path
import bpy
import bmesh
from mathutils import Vector

root = Path(__file__).resolve().parents[1]
assets = root / "Runtime" / "assets"
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.name = "AQUA | Low poly"
bpy.context.preferences.filepaths.save_version = 0


def group(name):
    col = bpy.data.collections.new(name)
    scene.collection.children.link(col)
    return col


basic = group("01   Basic shapes")
nature = group("02   Forest")
stage = group("03   Display only")


def place(obj, col):
    for old in list(obj.users_collection):
        old.objects.unlink(obj)
    col.objects.link(obj)
    return obj


def paint(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    bs = mat.node_tree.nodes.get("Principled BSDF")
    bs.inputs["Base Color"].default_value = mat.diffuse_color
    bs.inputs["Roughness"].default_value = .49
    return mat


mint = paint("Sea glass", (.085, .54, .45))
ivory = paint("Porcelain", (.8, .83, .78))
clay = paint("Clay", (.88, .33, .115))
ink = paint("Basalt", (.032, .059, .081))
deck = paint("Slate", (.072, .119, .148))
counts = {}


def register(o, name, col, x, y, z):
    place(o, col)
    o.name = o.data.name = name
    assert not o.data.validate()
    o.data.calc_loop_triangles()
    assert min(t.area for t in o.data.loop_triangles) > 0, name
    assert o.data.uv_layers.active
    if col == basic:
        check = bmesh.new()
        check.from_mesh(o.data)
        assert all(e.is_manifold for e in check.edges) and check.calc_volume(signed=True) > 0, name
        check.free()
    counts[name] = len(o.data.loop_triangles)
    o["Triangles"] = counts[name]
    o.asset_mark()
    o.asset_data.description = f"AQUA • {name} • {counts[name]:,} triangles"
    o.asset_data.tags.new("AQUA")
    o.asset_data.tags.new("Primitive" if col == basic else "Nature")
    o.location = (x, y, z - min(v.co.z for v in o.data.vertices))
    print("ASSET", name, counts[name], flush=True)


def primitive(name, mat, x, y):
    mesh = bpy.ops.mesh
    if name in ("Box", "Square", "Ramp"):
        mesh.primitive_cube_add(size=1)
        o = bpy.context.object
        if name == "Ramp":
            bm = bmesh.new()
            bm.from_mesh(o.data)
            for v in bm.verts:
                if v.co.y < 0:
                    v.co.z = -.5
            bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=.0001)
            bm.to_mesh(o.data)
            bm.free()
        if name == "Square":
            for v in o.data.vertices:
                v.co.y *= .04
    elif name in ("Sphere", "Bean"):
        bean = name == "Bean"
        mesh.primitive_uv_sphere_add(segments=16 if bean else 20, ring_count=8 if bean else 10, radius=.5)
        o = bpy.context.object
        if bean:
            # Split the equator and bridge the two hemispheres with a single straight belt.
            bm = bmesh.new()
            bm.from_mesh(o.data)
            top = [f for f in bm.faces if f.calc_center_median().z > 0]
            for v in bm.verts:
                v.co.z -= .5
            edges = {e for f in top for e in f.edges}
            verts = {v for f in top for v in f.verts}
            more = bmesh.ops.extrude_face_region(bm, geom=top + list(edges) + list(verts))
            for v in more["geom"]:
                if isinstance(v, bmesh.types.BMVert):
                    v.co.z += 1
            bm.to_mesh(o.data)
            bm.free()
            # Give the new belt its own half of the vertical UV range.
            uv = o.data.uv_layers.active.data
            for loop in o.data.loops:
                uv[loop.index].uv.y = o.data.vertices[loop.vertex_index].co.z * .5 + .5
        for p in o.data.polygons:
            p.use_smooth = True
    elif name == "Ring":
        mesh.primitive_torus_add(major_segments=24, minor_segments=8, major_radius=.35, minor_radius=.15)
        o = bpy.context.object
        for p in o.data.polygons:
            p.use_smooth = True
    elif name == "Pyramid":
        mesh.primitive_cone_add(vertices=4, radius1=2 ** -.5, depth=1, rotation=(0, 0, radians(45)))
        o = bpy.context.object
        bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
    else:
        mesh.primitive_cone_add(vertices=20, radius1=.5, radius2=0 if name == "Cone" else .5,
                                depth=.04 if name == "Circle" else 1, end_fill_type="TRIFAN")
        o = bpy.context.object
        for p in o.data.polygons:
            p.use_smooth = abs(p.normal.z) < .99
        if name == "Circle":
            o.rotation_euler.x = radians(90)
            bpy.ops.object.transform_apply(location=False, rotation=True, scale=False)
    o.data.update()
    o.data.materials.append(mat)
    if name in ("Box", "Ramp", "Pyramid", "Circle", "Square"):
        o.rotation_euler.z = radians(-23 if name != "Ramp" else 42)
    register(o, name, basic, x, y, .53 if y > -2 else .01)


for row, names in enumerate((("Bean", "Cylinder", "Cone", "Pyramid", "Square"),
                             ("Box", "Sphere", "Ramp", "Ring", "Circle"))):
    for i, name in enumerate(names):
        primitive(name, (mint, ivory, clay, mint, ivory)[(i + 2 * row) % 5], (i - 2) * 1.65, -1.35 - row * 2.56)
for name, x, y in (("Tree", -2.35, 1.7), ("Branch", .25, 2.45), ("Stone", 3.03, 2.4), ("Grass", 1.85, 1.54)):
    bpy.ops.import_scene.gltf(filepath=str(assets / (name.lower() + ".glb")), merge_vertices=True)
    obj, = [o for o in bpy.context.selected_objects if o.type == "MESH"]
    register(obj, name, nature, x, y, .02 if name != "Grass" else -.008)

assert [counts[k] for k in ("Box", "Sphere", "Bean", "Cylinder", "Cone", "Pyramid", "Ramp", "Ring", "Circle", "Square")] == [12, 360, 256, 80, 40, 6, 8, 384, 80, 12], counts


def slab(name, x, y, z, w, d, h, mat):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, z))
    obj = place(bpy.context.object, stage)
    obj.name = name
    obj.dimensions = (w, d, h)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(mat)
    mod = obj.modifiers.new("Edge", "BEVEL")
    mod.width, mod.segments = .055, 3


slab("Floor", 0, 0, -.36, 200, 200, .2, ink)
slab("Forest shelf", 0, 1.81, -.12, 8.6, 4.65, .24, deck)
for o in basic.objects:
    x, y, _ = o.location
    rise = .52 if y > -2 else 0
    slab("Stand " + o.name, x, y - .12, -.12 + rise / 2, 1.55, 1.80, .24 + rise, deck)
    bpy.ops.object.text_add(location=(x, y - .82, .012 + rise))
    label = place(bpy.context.object, stage)
    label.name = "Label " + o.name
    label.data.align_x = "CENTER"
    label.data.body = f"{o.name.upper()}   /   {counts[o.name]}"
    label.data.size = .143
    label.data.materials.append(ivory)


def face(obj, at):
    obj.rotation_euler = (Vector(at) - obj.location).to_track_quat("-Z", "Y").to_euler()


bpy.ops.object.camera_add(location=(0, -16, 11.6))
cam = place(bpy.context.object, stage)
cam.data.type, cam.data.ortho_scale = "ORTHO", 10.1
face(cam, (0, 0, 1.48))
scene.camera = cam

# A camera-facing key for the forest assets. Keep presentation objects out of the library.
def caption(text, x, height, size, material):
    bpy.ops.object.text_add(location=(x, 1, height))
    obj = place(bpy.context.object, stage)
    obj.rotation_euler = cam.rotation_euler
    obj.data.body, obj.data.size = text, size
    obj.data.materials.append(material)
    obj.visible_shadow = False


caption("A Q U A     /     M E S H   L I B R A R Y", .05, 5.26, .15, mint)
caption("Forest & primitives", .03, 4.77, .44, ivory)
caption("TRIANGLES PER MESH", .05, 4.36, .144, mint)
for i, key in enumerate(("Tree", "Branch", "Grass", "Stone")):
    left = .05 + i * 1.1
    caption(key, left, 4.07, .165, ivory)
    caption(f"{counts[key]:,}", left, 3.78, .224, ivory)

for loc, power, size, tint in [((-5, -4, 10), 1450, 6, (1, .89, .74)), ((6, -2, 6), 850, 5, (.67, .85, 1)), ((0, 6, 9), 1700, 5, (1, .96, .8))]:
    bpy.ops.object.light_add(type="AREA", location=loc)
    light = place(bpy.context.object, stage)
    light.data.energy, light.data.shape, light.data.size, light.data.color = power, "DISK", size, tint
    face(light, (0, 0, 1))
scene.world = bpy.data.worlds.new("Sky")
scene.world.color = (.32, .4, .49)
scene.render.engine = "CYCLES"
scene.cycles.samples = 16
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 1400, 1320
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "JPEG"
scene.render.image_settings.quality = 94
scene.render.filepath = "//../../Docs/LowPoly.jpg"
bpy.ops.object.select_all(action="DESELECT")
bpy.context.view_layer.objects.active = None
for area in bpy.context.screen.areas:
    if area.type == "VIEW_3D":
        area.spaces.active.region_3d.view_perspective = "CAMERA"
        area.spaces.active.overlay.show_overlays = False
        area.spaces.active.shading.color_type = "TEXTURE"
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(assets / "AQUA-LowPoly.blend"), compress=True, relative_remap=False)
bpy.ops.render.render(write_still=True)
