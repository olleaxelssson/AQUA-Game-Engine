# Surfaces: results

2026-12-30. RTX 3050 OEM, i5-13400F. "Before" is commit b8ed660, with Natural light on. [Guide](README.md).

![Before and now](images/before-after.jpg)

No picture on this page was changed after the engine made it, except its size.

## What makes the difference

Four versions of each view show it: A is before, B has only the new textures, C has only the new drawing, D has both.

![A, B, C and D](images/abcd.jpg)

- **The textures give the most.** Ground, walls, bark and boards look like materials with B alone.
- **The new drawing gives less.** It is easy to see in fog under trees and in rain. In dry sunlight it is hard to see.

| New drawing | What it does | Judgment |
|---|---|---|
| Shade in the fog | Takes the blue haze away under trees and roofs | The largest gain |
| Takes up water | Boards get dark in rain and do not shine as glass. Damp asphalt differs from damp plaster | Clear in rain, nothing when dry |
| Bumps and roughness of layers | Leaves and stones on the ground catch the light. The ground has fewer blocky reflections | Small, clear near the ground |
| True distance | A fine checker keeps its light far away: 201, not 151, where 201 is correct | Correct in the test, hard to see in the two levels |

![One thing at a time](images/one-at-a-time.jpg)

![Details without scaling](images/details.jpg)

![At 640 x 360](images/low.jpg)

## Cost

Milliseconds of the graphics card, median of 360 pictures, Direct3D 11. At 1920 x 1080: median of three runs, old and new by turns. Other sizes: one run.

| Scene | Before | New engine, old look | Now |
|---|---|---|---|
| Forest path, 1920 x 1080 | 6.56 | 6.57 | 6.81 |
| Forest path, walking | 6.24 | 6.22 | 6.47 |
| Wet street, 1920 x 1080 | 4.71 | 4.73 | 5.02 |
| Wet street in rain | 4.62 | 4.57 | 4.86 |
| Forest path, 1280 x 720 | 4.32 | 4.30 | 4.50 |
| Wet street, 1280 x 720 | 2.59 | 2.60 | 2.76 |
| Forest path, 2560 x 1440 | 9.47 | 9.48 | 9.86 |
| Wet street, 2560 x 1440 | 7.78 | 7.77 | 8.26 |

The 95th percentile is 0.2 to 0.4 ms above the median. The program needs at most 0.06 ms more for each picture.

Cost of each new thing at 1920 x 1080, found by turning it off:

| | Forest path | Wet street in rain |
|---|---|---|
| Shade in the fog | 0.08 | 0.0 |
| Bumps and roughness of layers | 0.09 | 0.0 |
| True distance | 0.01 | 0.0 |
| Takes up water | 0.0 | -0.14: less shine to compute |

Other graphics APIs, 1920 x 1080, one run:

| | Path before | Path now | Street before | Street now |
|---|---|---|---|---|
| Direct3D 12 | 7.93 | 8.25 | 5.95 | 6.39 |
| Vulkan | 7.46 | 7.86 | 5.64 | 6.14 |
| OpenGL | 8.80 | 9.55 | 7.02 | 8.08 |

**The Forest level, with 390 and 10,000 plants.** This level had no light in its fog. Shade in the fog adds that pass, so the cost is larger: 0.45 to 0.6 ms on Direct3D 12 and Vulkan with 390 plants. On Direct3D 11 the numbers go down, from 6.55 to 6.02 ms with 390 plants and from 7.15 to 6.50 ms with 10,000. The main pass gets faster there with the same shader and picture. This looks like an effect of the driver. Do not count on it.

**Worst picture.** Single pictures of 230 to 280 ms came in the Forest level, with the engine from before and with the new one. They are not in the two examples, where the worst is 14 ms (Direct3D 12).

**Loading, without the folder Cache:** forest path 0.26 s before and 0.6 s now, wet street 0.09 and 0.44 s. The time with a filled Cache was not measured.

**Memory of the graphics card:** 35 to 40 MB more on Direct3D 11. **Disk:** the example has 44 MB of textures. The exported game with the forest path is 68 MB, and the export takes 9 s.

## Tried and not used

- **Textures of 2048 pixels.** At eye height and 1920 x 1080 no more detail is visible than with 1024. Loading takes 2.2 s and not 0.6 s, and the memory grows by about 80 MB. The time for a picture is the same.
- **More and shorter steps for reflections.** The blocky edges stayed. The cause was bumps in the standing water, so pools are now flat.

## Motion

A walk of 60 pictures at 640 x 360, with the light that each point has up and down again from picture to picture (0 to 255):

| | Before | Now |
|---|---|---|
| Forest path | 2.21 | 2.70 |
| Near the ground | 3.86 | 4.96 |
| Wet street | 0.81 | 1.87 |

The new pictures have more detail, so they flicker more than plain surfaces. **True distance** does not make this measurably less (2.69 and 2.70). No jump was found: the largest step between two pictures is near that of before.

When the sign of the street goes off, its light on the wall is gone in the next picture. The light that it threw further is gone after half a second to one second.

The exposure uses real time, so it is as fast at 30 as at 120 pictures for each second by its formula. After a cut it is right at once (`exposureCut`).

## Checks

- All 16 test programs of the engine pass, with Direct3D 11, Direct3D 12, Vulkan and OpenGL.
- TestSurfaces: commands and limits, undo, save, load, a moved file, an exported game without Cache on three APIs, and the rain key of the example.
- TestNaturalLight, TestWeather, TestWater, TestDeveloper, TestStudio and TestExport pass.
- Old look in the new engine against the engine from before, exposure held: the mean difference is 0.00 to 0.58 of 255 in four views. Two runs of the old engine differ by 0.09 to 0.46.

## Known faults

- **Vulkan:** when the fog has light or shade, a picture takes about 3 ms longer than the graphics card needs (7.5 and 10.5 ms). The engine from before does this too. With **Shade in the fog** it now also comes in levels with Natural light and fog that had no light in the fog. The cause is not known. `fog_shade 0` avoids it.
- The trees and the grass are the simple ones of the engine. They look less real than the ground now.
- The plaster repeats visibly on the wall at the end of the street.
- The mirrored sign has steps at its edge.
- Flat wet ground without bumps still has blocky reflections.

## Not tested

- Light through leaves where a tree becomes an impostor. This part was not changed.
- Light that moves past a tree, a drive at night, and a camera that moves fast through fog.
- A whole game with these settings.
