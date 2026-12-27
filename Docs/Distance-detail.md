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

- At the default LOD error, an impostor can replace a mesh when its projected bounding sphere is at most 144 pixels wide. From 15 % larger down to that size, the object changes softly: the mesh and the impostor share its pixels.
- Objects can have different positions, scales, colors and roughness and stay in one draw.
- Each combination of mesh and textures uses about 12 MB of graphics memory. A surface or occlusion texture adds 6 MB, and an emission texture adds 6 MB. Do not use impostors for objects that occur one time.
- The engine makes one set of pictures in each frame. It makes the set again when the mesh or a texture changes.

## Hidden objects

The engine leaves out detailed objects that are fully behind large solid ones, such as houses, walls and hills. It also leaves out a shadow of the sun when all of that shadow is behind such things. The picture does not change.

It works by itself when these conditions are true:

- An object that hides others has no detail steps, and is large in the picture. The engine uses the 32 largest. Moving characters do not hide things.
- With more than 256 triangles, the mesh must be closed: no holes and no missing sides. When the mesh loads, the engine finds up to 6 boxes that are fully inside it, and these hide things. A thin or hollow mesh has no such boxes. It hides nothing while the camera is in the box around it.
- Terrain hides others when its heights differ by more than 3 m, and the camera is above it. A camera beside the terrain must look over its edge. The engine uses a simpler version that is always a little lower than the terrain, so an object just behind the top of a hill can still be drawn.
- An object that can be left out has 500 triangles or more in the picture. Simpler objects are drawn faster than tested. Plants are tested by the square, and terrain by the part of 32 x 32 cells.
- The objects to test have 300,000 triangles or more together. Below that, the test costs more than it saves, so the engine does not do it.

To get the most from it, build walls and houses from simple boxes, and put the details in other objects. To compare, type `occlusion 0` in the console of AQUA. In code: `Lighting::occlusion(false)`. `Stats::hidden` has the number of objects that were left out, and `Stats::shadows` that of the shadows.

## Impostor occlusion

With screen-space ambient occlusion (SSAO) on, the engine already draws a depth map. The engine copies it and skips the lighting of each impostor pixel that is behind the copied depth. The GPU also rejects parts of an impostor before it reads the pictures, if the whole object is behind other things. Gaps in foliage keep the background visible.

This reduces shading work. The triangle and object counts stay the same. In Canopy, check the **Nearest depth** and **Metallic roughness** rows in `passes.csv`. Use `Lighting::impostorOcclusion(false)` for a reference image. The setting is on by default.

## Settings

Press **F4** to open **Performance**. Drag **LOD error** left for more detail or right for fewer triangles. Ctrl-click the slider to type a value. **Full detail** sets 0 and **Default** restores 1 pixel. The slider and the `detail` command share the same session setting.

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

These draw counts are from before equal meshes shared a draw. Now the three rows are 45, 63 and 67 draws, with almost the same GPU time.

A forest of 12,083 trees with a stone at each foot and 82,526 bushes, all plants on a terrain, takes 72 draws. 18,292 impostors are in the picture. GPU time is 12.4 ms on Direct3D 11, 10.9 ms on Vulkan and 12.0 ms on OpenGL. The processor needs 3.5 ms to choose and submit them when it does that work itself.

On 2026-12-27, with the plants chosen on the graphics card, the processor needs 0.37 ms for this forest in place of 2.67 ms (Direct3D 11, middle of 60 frames). GPU time went from 2.74 to 2.80 ms.

## Plants on the graphics card

A terrain with 2,000 plants or more gives them to a compute shader (`cs_plants.sc`). The processor tests whole squares of the terrain, and writes a table of the distances at which each plant changes its form. The shader does the rest for each plant: view, size, level of detail, impostor, soft change and the shadow maps of the sun. No setting is necessary. The processor still does the work in these cases:

- The card has no compute shaders or no indirect draws.
- The wireframe view, and `Lighting::draw`.
- Shadows of lamps, for the squares near them.
- A field that needs more than 256 different draws, 16 forms for one part, or a million copies.

Only the card knows how many plants it drew. So **Performance** shows how many it looked through, and its numbers of objects, triangles and impostors do not include them. In code, `Lighting::plantsOnCard(SIZE_MAX)` turns it off.

The mean difference from the full picture is less than 1 of 255. To repeat this, run `build/engine/Runtime/DetailTests.exe d3d11 Runtime <folder>`. The folder is optional and gets the pictures.

## Limits

- The steps between levels of detail of one mesh change at once. They differ by about 1 pixel. Grass also changes at once.
- In a detail group, **Soft change** sets how far around each limit both steps are drawn (0 to 50 %). At 0, the object changes at once. The shadow changes in the middle, at once.
- An object that stays at the distance of the change shows a mix of both, with a fine pattern of pixels.
- `Lighting::draw` does not use impostors. `Lighting::render` does.
- Shadows of impostors come from the mesh, with levels of detail.
- A level holds at most 32,768 objects. For more, use plants: see [Terrain.md](Terrain.md).
- An impostor less than about 45 pixels wide uses only the nearest of its pictures.
- An older build of Studio cannot open a level with impostors.
