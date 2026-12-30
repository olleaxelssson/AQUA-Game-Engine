# Vegetation: results

Measured on 2026-12-30: RTX 3050 OEM, i5-13400F, Direct3D 11, 1920 x 1080. The old engine is commit 70521b5.

## What removed the flat look

![Four versions](what-did-it.jpg)

From left to right: A old plants and old engine, B new plants in the old engine, C old plants in the new engine, D both.

1. **Colors in the corners of models.** The old engine ignored them. In B the grass and palms are white. This is the largest single cause.
2. **Real blades and small leaves** in place of large flat plates. C shows that the engine alone does not repair the old plants.
3. **Light through leaves.** Right: the same picture without it, after rain.

![With and without light through leaves](thin-leaves.jpg)

The mean change of the picture when one thing is off, 0 to 255, in the views trail and edge: Natural light 16.2 and 9.2, living plants 15.3 and 10.5, True distance 14.1 and 8.1, thin leaves 13.1 and 9.8, cover 6.6 and 11.3. In a picture full of leaves a small movement also changes much, so these numbers do not say how good a thing looks.

![Overcast, noon, up into the crowns, and after rain](light.jpg)

![The plants](library.jpg)

[A walk of four seconds, before and now](walk.mp4).

## Cost

Median of the graphics card in ms, two runs in turn. The camera walks.

| View | Before (A) | Now (D) | p95 now | Triangles now |
|---|---|---|---|---|
| Trail | 4.5 | 10.2 | 10.5 | 3.1 million |
| Edge of the meadow | 4.1 | 10.0 | 10.3 | 2.7 million |
| In the grass | 3.5 | 8.9 | 9.2 | |
| Up into the crowns | 3.4 | 6.8 | 7.1 | |
| Wetland | 4.1 | 5.7 | 6.0 | 0.7 million |
| Forest.level, 390 plants | 6.05 | 6.20 | 6.5 | |
| Forest.level, 10,000 plants | 6.57 | 6.78 | 7.0 | |

- **Forest.level is an old level with all new things off, and costs 0.15 to 0.2 ms more (2 to 3 %).** Each corner of a model now has a color, and is 52 bytes in place of 48.
- Passes at the edge of the meadow: materials 5.2 ms, depth 1.9, shadows of the sun 1.25, all other 1.3.
- The cover costs 2.9 ms on the trail and 4.6 ms at the edge. Living plants cost 0.6 to 0.7 ms, True distance 0.5, thin leaves 0.3, Natural light 0.9 to 1.0.
- Processor: 1.9 ms on the trail, before 1.6.
- 1280 x 720: trail 7.7, edge 7.4, wetland 3.5. 2560 x 1440: 13.6, 13.3, 8.5.
- Cover on the trail: 103,606 plants in 311 tiles, 10.8 MB. The first picture makes all tiles and takes 18 to 38 ms for that. After that a picture spends at most about 1 ms on new ones. The worst picture of the walk took 13 ms.
- Graphics memory in total: 2.28 GB, before 1.91 GB. Loading: 0.95 s, before 0.70 s. The exported game has 82 MB.

The setting for grass of a game gives cheaper pictures. These runs varied more, so this is the range of the runs:

| Grass | Trail | Edge | Wetland |
|---|---|---|---|
| 100 % | 10.2 to 10.6 | 9.9 to 10.8 | 5.7 to 6.1 |
| 60 % | 9.1 to 10.3 | 8.3 to 9.6 | 5.2 |
| 30 % | 7.9 to 8.7 | 6.9 to 7.6 | 4.6 to 5.0 |

After this table, a last change made wet leaves rougher. Three views measured again with it, while other programs ran, took 11.2, 10.9 and 6.0 ms.

There is no setting above 100 %. To get more, increase **Plants** and **Drawn to** in the level.

## Checks

- Vertex colors of the Gravel Rally tree pack: all 153 primitives agree with the file. Mean of the oak leaves: spring 0.197, 0.250, 0.075, summer 0.123, 0.192, 0.073, autumn 0.454, 0.295, 0.123. In three primitives the importer leaves out triangles without area, as before. The pack is not in this repository, because its license is not certain.
- `Runtime/assets/painted.glb` tests colors, alpha and a part without colors on a clean machine.
- New engine tests: `groundCover`, `leavesAndColors`, and `living` on each graphics API. New Studio test: `Scripts/TestVegetation.ps1`.
- The example looks the same on Direct3D 11, Direct3D 12, Vulkan and OpenGL. The mean difference is at most 3 of 255.
- The exported example runs from another folder on Direct3D 11, Vulkan and OpenGL.

Problems that the pictures and tests showed, now repaired:

- Feet tore single blades apart. Now each plant bends as one.
- Trodden grass stayed two thirds as high, because a stalk that only curves cannot lie down. Now it also turns at the foot.
- Wet leaves mirrored the clouds and looked like snow.
- A glTF material with holes lost them when the file had no other material values.
- A smooth gray alpha picture became fully solid in small sizes.

## What still looks wrong

- Below 0.5 m, leaves on the ground and seed heads show their few corners.
- The spruce has thin branches and few needles near the camera.
- Trunks are smooth cylinders with bumps. There are no roots that go into the ground.
- The ground has a visible edge between leaves and grass where the cover is thin.
- Tops of rocks look white after rain when bright clouds are behind them. This comes from the standing water of the last version.

Not made: an arrow that shows the wind in Studio, moss and bark with real depth, and a setting above 100 %. Not measured: the time on Direct3D 12, Vulkan and OpenGL, and tests on another graphics card.

## Sources

Only what was read is used here. Nothing from a game is in the example.

| Source | What it says | What AQUA does |
|---|---|---|
| [Crysis, GPU Gems 3, chapter 16](https://developer.nvidia.com/gpugems/gpugems3/part-iii-rendering/chapter-16-vegetation-procedural-animation-and-shading-crysis) | The whole plant bends by its height, leaves move on their own, and the code keeps the length. Light through leaves is a term of its own | Bend and flutter apart. A rod with constant length. AQUA does not use colors for stiffness, so they stay free for color |
| [Castaño, alpha mipmaps](https://www.ludicon.com/castano/blog/articles/computing-alpha-mipmaps/) | Find the alpha for each size that keeps the solid area | The same, for leaves. Test picture: 25.3 % solid, 24.8 % at an eighth of the size, 16.6 % without it. The older boost in `cut.sh` is then off |
| [Horizon Zero Dawn, placement](https://www.guerrilla-games.com/read/gpu-based-procedural-placement-in-horizon-zero-dawn) (summary only) | Artists make rules, and the world grows around the player | Rules, tiles around the camera and strokes on top, on the processor |
| [Ghost of Tsushima](https://gdcvault.com/play/1027033/) (summary only) | Single blades made on the graphics card | Not used. Tufts of modeled blades use the shaders that AQUA has. Not compared in cost |
| [Ghost of Yōtei](https://blog.playstation.com/2025/10/23/ghost-of-yotei-tech-deep-dive/) | Grass moves with characters. It does not say for how long | A picture of 16 m with the trodden places. The time is a choice of AQUA |
| [God of War, SIGGRAPH 2019](https://advances.realtimerendering.com/s2019/index.htm) (summary only) | Wind that differs in space, sway without bones | Gusts of 14 m that go from the grass into the trees |
| [Far Cry 5](https://www.gdcvault.com/play/1025557/Procedural-World-Generation-of-Far) (summary only) | Tools fill the land and still let people tune small places | Strokes stay when the rules change |
| [Red Dead Redemption 2, settings](https://www.shacknews.com/article/115067/red-dead-redemption-2-pc-graphics-settings-guide) | The distance of grass and its shadows cost most | Fewer plants with distance, and simple shapes far away |
| [Horizon Forbidden West](https://gdcvault.com/play/1028035/Adventures-with-Deferred-Texturing-in) (summary only) | Another renderer, for foliage in many layers | Not used |
| [The Last of Us Part II](https://80.lv/articles/how-naughty-dog-created-the-immersive-world-of-the-last-of-us-part-ii) | Density against cost, and enough sun for plants | Growth by shade |

Not read: the slides of Horizon Zero Dawn (2018) and Far Cry 4, which were too large for the reader, the slides of Battlefront, and the video of Red Dead Redemption 2. The page of GTA VI has no text about plants.

## Credits

The example uses pictures of [Poly Haven](https://polyhaven.com/license), CC0. The list with links and checksums is in `Projects/Vegetation/Assets/Textures/SOURCES.json` and `SOURCES-ground.json`.

- Leaves, needles and ferns: Rico Cilliers, Rob Tuytel. Bark: Rob Tuytel, Dimitrios Savva.
- Ground: eye-candy.xyz, Rob Tuytel, Dario Barresi, Greg Zaal.
- All shapes of plants come from `Scripts/MakePlants.py`. Rocks, the old tree and the old grass come from `Projects/Surfaces`.

## Repeat it

`tools/scenes.cpp` writes the levels, and `tools/shots.cpp` makes the pictures and measurements. They build with the flags of `DetailTests`.
