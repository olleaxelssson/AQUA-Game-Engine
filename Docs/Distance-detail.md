# Detail at a distance

Far objects need fewer triangles. The engine has two methods. They work together.

## Levels of detail

Each mesh from a file gets versions with fewer triangles when it loads. The engine uses the version whose error is not visible. You do nothing.

- A mesh with fewer than 128 triangles has only the full version.
- A mesh made in code has only the full version, unless you call `Lighting::setMesh(key, triangles, true)`.
- Meshes from `updateMesh` and terrain do not have levels.

## Impostors

An octahedral impostor is a set of 169 pictures of an object, made from all directions. Far away, the engine draws these pictures in place of the mesh. Lights, shadows from other objects, fog and ambient occlusion act on them. All impostors with the same mesh and textures are one draw.

Use impostors for objects that repeat and that you see from a distance, such as trees and rocks.

1. Select the object.
2. In the Inspector, select **Impostor when far**.

For many objects, select them and run `impostor 1` in the command line. In code, set `Object::impostor`.

- An impostor replaces the mesh when the object is less than 72 pixels wide.
- Objects can have different positions, scales, colors and roughness and stay in one draw.
- Each combination of mesh and textures uses about 23 MB of graphics memory. Do not use impostors for objects that occur one time.
- The engine makes one set of pictures in each frame. It makes the set again when the mesh or a texture changes.

## Settings

| Command | Use |
|---|---|
| `detail 1` | Permit an error of 1 pixel (default) |
| `detail 2` | Use fewer triangles. Impostors start nearer |
| `detail 0` | Draw all meshes in full |
| `impostor 1` | Turn on impostors for the selected objects. `0` turns them off |

**Developer → Performance** shows the number of impostors and triangles. The wireframe view shows levels of detail but not impostors. In code, use `Lighting::detail` and `Stats`.

## Measurements

`DetailTests` draws 1,000 trees and rocks (6,400 and 5,120 triangles each) on terrain at 1280 x 720, and compares the pictures. Measured on 2026-12-22, middle of 40 frames, one test at a time:

| | Draws | Triangles | GPU, Direct3D 11 | Vulkan | OpenGL |
|---|---|---|---|---|---|
| Full meshes | 1,840 | 5.27 million | 11.9 ms | 8.7 ms | 9.0 ms |
| Levels of detail | 1,840 | 0.78 million | 3.0 ms | 1.8 ms | 1.9 ms |
| Levels and impostors | 214 | 0.14 million | 1.8 ms | 1.0 ms | 1.6 ms |

The mean difference from the full picture is less than 1 of 255. To repeat this, run `build/engine/Runtime/DetailTests.exe d3d11 Runtime <folder>`. The folder is optional and gets the pictures.

## Limits

- The change from mesh to impostor is immediate. It does not fade.
- `Lighting::draw` does not use impostors. `Lighting::render` does.
- Shadows of impostors come from the mesh, with levels of detail.
- A level holds at most 1,024 objects. Vegetation in larger numbers is not made yet.
- An older build of Studio cannot open a level with impostors.
