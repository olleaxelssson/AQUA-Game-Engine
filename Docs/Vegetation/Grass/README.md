# Grass trials

The comparison uses the woodland and wetland from [Vegetation](../README.md). The source levels stay unchanged. The generated copy starts at the woodland with 15 grass types and the geometry option. Use **Play** to walk through the field.

## Results on 30 December 2026

**Geometry was fastest in both runs of each walk.** At the meadow edge, the 15-type geometry version took 12.8% less GPU time than the original four-type field. The hybrid took 7.2% less. The hybrid fills gaps between blades in isolated tufts, but the difference is small in a dense field. The geometry version looks closer to the original at walking height. The wetland difference between the two 15-type options was only 0.03 ms. Treat that as a tie.

![Meadow edge with 15 grass types](edge-15.jpg)

Whole-frame GPU time in milliseconds at 1920 × 1080 on an RTX 3050 OEM, Direct3D 11. Lower is faster. “Current” uses the existing mesh budgets for the selected mix.

| Walk | Grass types | Current | Geometry | Hybrid |
|---|---:|---:|---:|---:|
| Woodland trail | 4 | 10.90 | 9.58 | 9.93 |
| Woodland trail | 15 | 11.10 | 9.78 | 10.08 |
| Meadow edge | 4 | 10.77 | 9.24 | 9.96 |
| Meadow edge | 15 | 10.78 | 9.39 | 10.00 |
| Wetland road | 4 | 6.20 | 5.49 | 5.57 |
| Wetland road | 15 | 5.88 | 5.63 | 5.65 |

With the same 15 grass types, the meadow started at 2.60 million color-pass triangles for current, 1.80 million for geometry and 1.80 million for hybrid. The hybrid still shades and tests the card masks. The 15-type mix increased CPU submission time for geometry from 1.65 to 2.53 ms at the meadow and 2.05 to 2.91 ms on the trail. The meadow had 104,602 cover plants in the original mix and 101,380 in the expanded mix. See [both runs, p95, CPU, plant counts and triangle counts](walks.csv).

[Woodland](trail-15.jpg) · [Wetland](wet-15.jpg) · [Middle detail](middle.jpg) · [Moving camera](edge.mp4) · [Wind with and without footsteps](contact.mp4)

![Distant meshes enlarged to show the tradeoff](far.jpg)

![Grass types during a gust and after pressure](bend.jpg)

All 27 row tests passed on each of Direct3D 11, Direct3D 12, Vulkan and OpenGL. Each of five screen regions changed under wind and after pressure. After 16 seconds of simulated recovery, the original lighting and wind gave zero pixels with a green-channel difference above 8 of 255.

The outdoor contact comparison uses the same eight-frame anti-aliasing cycle for both runs. In the 1280 × 720 source frames, zero pixels exceeded that threshold just before contact and 133,582 did at three seconds. The clips use scripted pressure. A separate gameplay test checks that a character supplies contact on terrain with only procedural cover.

## Meshes and materials

| Per tuft | Current | Geometry | Hybrid |
|---|---:|---:|---:|
| Near grass | 420–581 | 420–581 | 420–581 |
| Middle grass | 75–97 | 48 | 48 |
| Far grass | 33–44 | 12 | 12 |
| Near reeds | 957 | 957 | 957 |
| Far reeds | 475 | 42 | 48 |

These are the triangle counts in the files. AQUA can also simplify large meshes at run time.

- Geometry uses 16 wider blades in the middle and four in the distance. The generator samples several fans so that the blades have different roots.
- Hybrid uses three crossed cards at the base. The other 42 or 6 triangles form 14 or two modeled blades. The color map has an alpha mask. The opaque strip of the same atlas supplies the near blades and the tips. Each plant uses the same material for all three meshes, so the hybrid also pays for alpha testing near the camera.
- The current and geometry versions share the two existing 64 × 256 blade maps. The hybrid uses one 512 × 256 color atlas and one normal atlas. That pair would take about 1.33 MiB as RGBA8 with full mip chains. This is a size estimate. Other plants in the scene can still use the original pair.
- The screen size thresholds, draw distances, wind strengths and grass density setting stay the same. The level uses the existing terrain instances and Living plants shader. Grass and reeds do not cast shadows in these two levels.

## Plant mix

Each field uses meadow grass or wet grass, arching grass, clover grass and verge grass. Each of the four has young, healthy and old forms. Two have dry forms. Clover has a trampled form. That gives 15 grass types per field, in addition to the other plants. Young blades are shorter and greener. Old blades lean and have warmer tips. Dry grass has a straw color and a different lean. The trampled type lies low even after temporary footprints fade.

The 15 types split the original four planting budgets. Each extra rule has its own seed. Dry grass favors open patches. Trampled grass favors the path layer. Placement and total instance counts therefore change between the two mixes. Within a mix, the three methods use identical rules and placement. Each terrain can now have up to 32 plant types. Older builds with a limit of 16 cannot open the 15-type examples with their trees and other plants.

## Repeat the comparison

Use a Windows x64 developer shell with a Release build in `build/engine`. Use Python with NumPy and Pillow. FFmpeg with drawtext and the Windows Segoe UI fonts is needed for the report. The generator uses local assets.

```powershell
cmake --build build/engine --target VegetationBench
./Scripts/CompareGrass.ps1 -Out build/grass -Measure -Pictures
python Docs/Vegetation/tools/grass-report.py build/grass
```

Choose a new output folder for a new copy. Use `-Reuse` to repeat the measurements or pictures in an existing copy. Open `build/grass/Vegetation/Vegetation.aqua-proj` in the rebuilt Studio. Select the level by its suffix. Open `build/grass/report/index.html` for synchronized zoom and the original captures.

The benchmark labels D, E and F select current, geometry and hybrid in the original fields. G, H and I select the same methods with the 15 types. The walk uses 360 frames after 4.5 seconds of warmup for each method and view. The camera moves 3 cm per frame. The simulated weather advances by 1/60 s per frame. The run order is reversed for the second pass. GPU timings cover the whole frame. CPU times cover render submission. Each summary value is the mean of the two per-run statistics. The benchmark reads indirect draw counts in a separate fixed-camera pass. The ordinary bgfx primitive counter omits indirect plant instances.

The movement test puts the 15 grass types in three rows of five. It shows each row at each detail step. The camera stays fixed. It compares a repeated frame, a gust, pressure, release and recovery with the original wind. The comparison videos run at 20 frames per second. They show scripted motion. The contact control uses the same camera and wind without the simulated foot.
