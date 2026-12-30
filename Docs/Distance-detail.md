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

### Pictures from above only

Normally, half of the pictures show the object from below. For trees, rocks and houses that stand on the ground, select **Pictures from above only** in the Inspector, or run `impostor above`. In code, set `Object::impostorAbove`. All 169 pictures then show the object from above and from the side. They are closer together, and the graphics memory stays the same.

- If the camera is not more than 10 degrees below the middle of the object, the engine uses the pictures from the side.
- If the camera is lower than that, the engine draws the mesh. This change is at once, without a soft change.
- Do not use this for objects above the player, such as bridges and arches. They would be meshes most of the time.
- Objects with the same mesh, but with different settings, use two sets of pictures.

`DetailTests` compares both sets with the full mesh, for one tree from 24 directions in each row (mean difference of a channel in the normals view, 2026-12-29, Direct3D 11):

| Camera above the horizon | From all sides | From above only | Less |
|---|---|---|---|
| 0 to 30 degrees | 0.100 | 0.086 | 14 % |
| 30 to 60 degrees | 0.102 | 0.083 | 18 % |
| 60 to 90 degrees | 0.083 | 0.067 | 20 % |

In `Forest.level` (10,000 trees with leaves, 1920 x 1080, Direct3D 11, RTX 3050 OEM) the gain is smaller. The table shows the mean difference from the same picture without impostors, for eight places of the camera in each row, and the middle GPU time:

| Camera | From all sides | From above only | Less | GPU time |
|---|---|---|---|---|
| Walking, 1.7 m | 0.418 | 0.395 | 5 % | 6.49 to 6.56 ms |
| 7 m high | 0.151 | 0.133 | 12 % | 6.26 to 6.41 ms |
| 60 m high, at a slant | 9.36 | 9.11 | 3 % | 5.50 to 5.54 ms |
| 110 m high, straight down | 8.32 | 7.99 | 4 % | 4.47 to 4.53 ms |

From high above, most of the difference stays with both settings: impostors of leaves are softer and about 4 % brighter than the mesh. Compared with a mesh that has 3 x 3 samples in each pixel, they are about 2 % brighter.

**Larger pictures do not help (tried 2026-12-29, not kept).** A grid of 9 x 9 pictures of 116 pixels from above uses the same memory as 13 x 13 of 80. From high above, the leaves were as soft as before and about 2 % brighter still. The difference from the mesh with 3 x 3 samples was 1 % less, and that from the normal mesh changed by 1 % or less. GPU time stayed within 2 %. The limits for one picture and for mipmaps made no clear difference.

**Why the leaves were soft (traced 2026-12-29).** `Forest.level`, 1920 x 1080, Direct3D 11, camera 60 m high. "Edges" is the mean difference between two pixels side by side. The reference is a mesh with 3 x 3 samples in each pixel.

| Picture | Edges | Mean brightness |
|---|---|---|
| Reference | 10.7 | 94.5 |
| Mesh before / after FXAA | 18.2 / 8.7 | 94.0 / 94.3 |
| Impostor before / after FXAA | 9.9 / 6.1 | 98.2 / 98.4 |
| Impostor, sun times the length of the mixed normal, after FXAA | 6.0 | 93.2 |

- **FXAA is the largest step.** The pixels of a mesh are jagged and need it. Those of an impostor are already mixed, and `fs_fxaa.sc` has no lower limit of contrast, so it blurs them again.
- **Mixing of pictures and mipmaps** takes a part of the color detail before that (4.2, reference 5.7).
- **The brightness comes from the normals.** Many leaves become one mean normal, which is made 1 long and then lit as one smooth surface. The color itself has the correct mean.
- Pictures 3 times as large, 4 times as many pictures, an exact search in the depth, and the full mesh in the pictures each gave little or nothing after FXAA.

**What changed after that.** Two changes are in the shaders, for all impostors:

- `lit.sh` gives an impostor less sun where its mixed normal is short: 0.25 + 0.75 x the length. Lamps do not have this.
- An impostor writes 0.5 to the alpha of the scene, and other things write 1. `fs_fxaa.sc` mixes its result by the largest alpha of the pixel and its four diagonal neighbors. Thus an outline before other things gets all of it. Without any FXAA, impostors show dark single pixels, and the difference from the reference is larger.

| Camera 60 m high, 1920 x 1080 | Before | After | Mesh |
|---|---|---|---|
| Edges after FXAA | 6.1 | 7.1 | 8.7 |
| Mean brightness | 98.4 | 94.4 | 94.2 |
| GPU time, Direct3D 11 | 5.52 ms | 5.63 ms | |

Vulkan is a little softer than the other APIs, also for a mesh. That is older than this change, and its cause is not known.

**A shorter distance (measured 2026-12-29, not changed).** `Forest.level`, 1920 x 1080, Direct3D 11, RTX 3050 OEM: GPU time in ms, the mean of two runs, for the width at which an object changes to an impostor. Now it is 144 pixels (`stretch` = 2 in `lighting.cpp`).

| Camera | No impostors | 108 px | 144 px | 180 px | 216 px | 288 px |
|---|---|---|---|---|---|---|
| Walking | 15.5 | 7.10 | 6.66 | 6.38 | 6.22 | 6.19 |
| 7 m high | 15.5 | 7.03 | 6.53 | 6.20 | 6.08 | 6.05 |
| 30 m high | 16.8 | 7.40 | 7.01 | 6.67 | 6.65 | 6.10 |
| 60 m high | 16.7 | 6.18 | 5.63 | 5.40 | 5.36 | 5.36 |
| 110 m high | 9.5 | 4.90 | 4.63 | 4.63 | 4.63 | 4.63 |

At 180 pixels the difference from the mesh grows by 55 % for walking, 94 % at 7 m and 37 % at 30 m. From 60 m on nearly all trees are impostors already.

**Where the GPU time goes (measured 2026-12-29).** The same level, size and graphics card, in ms. The passes are from the profiler of bgfx, as in the window Performance.

| Pass | Walking | 30 m high | 60 m high | 110 m high |
|---|---|---|---|---|
| Depth prepass | 1.98 | 2.11 | 1.45 | 0.82 |
| Color and light (`Metallic roughness`) | 2.36 | 3.04 | 2.69 | 2.24 |
| Shadows of the sun | 1.08 | 0.67 | 0.39 | 0.23 |
| FXAA, tone mapping, bloom | 0.49 | 0.51 | 0.51 | 0.51 |
| Ambient occlusion, copies, water | 0.39 | 0.37 | 0.38 | 0.57 |
| Sum | 6.30 | 6.71 | 5.42 | 4.37 |

What a frame loses when a part is left out (the mean of two runs):

| Part | Walking | 30 m high | 60 m high |
|---|---|---|---|
| Near trees, as meshes | 3.2 | 2.4 | 0.9 |
| Far trees, as impostors | 1.2 | 2.8 | 3.1 |
| Shadows of trees (a part of the two above) | 0.6 | 0.5 | 0.1 |
| Grass | 0.5 | 0.5 | 0.1 |
| All that is left without trees | 2.2 | 2.2 | 1.9 |

With half as many pixels a frame takes 4.0, 4.0 and 2.9 ms. Without the depth prepass and ambient occlusion it takes 1.0 to 2.5 ms more, so the prepass pays for itself.

Measure the time after each change of the impostor part of `lit.sh`. With Direct3D 11 and Vulkan on an RTX 3050 OEM, the same calculation in another line made it 7 % slower.

### Loose leaves

A mesh with `"aqua_vegetation": "leaves"` in its glTF `extras` keeps half of its leaves in each level, and those get larger. The usual method removes corners and makes a crown thin. See [Vegetation](Vegetation/README.md).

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
| `impostor above` | Turn them on, with pictures from above only |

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
- A field that needs more than 384 different draws, 16 forms for one part, or a million copies.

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
