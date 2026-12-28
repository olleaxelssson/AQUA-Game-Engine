# Frustum and occlusion culling in AQUA

28 December 2026 · [Triangle study](README.md) · [Raw frames, comparison logs and probe patches](Culling.zip)

**Dense levels benefit most.** On the 1080p grid, the sun caster scan and frustum classification of plain objects took 1.745 ms before and 0.970 ms after. Behind a wall, the renderer now avoids about 97% of the submitted color triangles in the medium-mesh test. **Forest showed no reliable FPS improvement.** On that route the engine already rejected about 98 of 435 queued objects by frustum and reported zero hidden objects. Its plants are counted separately.

## What was already working

In [lighting.cpp](../../Runtime/src/lighting.cpp), `gather` checks a sphere against six planes, then tests transformed bounds. Shadow cascades also check whether a caster can reach the receiving slice. Objects outside the camera can still cast visible shadows. [Occlusion](../../Runtime/src/occlusion.cpp) rasterizes selected solids and conservative terrain into 8×8 pixel cells on the CPU. An object must be behind full coverage across its padded projection. Both mechanisms save drawing work. Neither unloads assets.

I measured the original paths at `e562eb4` by disabling one check at a time in a separate build. These are exploratory 85-frame 720p runs.

* **Camera frustum.** With occlusion off, enabling camera rejection for plain meshes raised the grid from 66.7 to 198.7 FPS. It rejected 23,395 of 25,479 boxes on average, reducing color triangles from 305,748 to 25,003. Shadow frusta stayed active.
* **Occlusion.** With camera culling on, adding occlusion hid 473 of 720 high-detail spheres behind a wall and raised FPS from 258.9 to 706.8. With shadows enabled the same comparison was 186.0 to 281.8 FPS. Forest was 273.3 to 269.9 FPS.
* **Missed opportunity.** The previous 500-triangle minimum skipped every 360-triangle sphere in a denser test, even when over a million triangles were behind one large wall.

## Before and after

Mean FPS, original → all four changes. Columns are separate moving-camera workloads. Grid and wall are synthetic stress tests using AQUA primitives. Forest uses the repository's `Runtime/assets/Forest.level`.

| Client and backbuffer | 25,479 boxes with sun | Wall and 2,880 medium spheres | Forest, 10k plant limit |
|---|---:|---:|---:|
| 640×360 | 201.5 → 210.4 | 651.3 → 863.2 | 445.5 → 462.1 |
| 960×540 | 178.8 → 218.1 | 590.9 → 801.0 | 353.3 → 352.2 |
| 1280×720 | 178.0 → 204.2 | 639.7 → 781.3 | 260.9 → 259.9 |
| 1600×900 | 177.0 → 202.4 | 536.7 → 743.9 | 190.7 → 190.8 |
| 1920×1080 | 158.6 → 188.6 | 509.3 → 588.6 | 153.0 → 153.6 |
| 2560×1440 | 181.6 → 196.4 | 351.0 → 631.2 | 98.5 → 97.9 |
| 3840×2160 | 196.8 → 222.6 | 216.2 → 296.7 | 48.8 → 51.8 |

At 1080p, 95th percentile frame times in ms were 9.13 → 7.63, 2.92 → 2.64 and 7.80 → 7.77 respectively. Individual grid rounds spanned 134–196 FPS before and 174–207 after. The wall spanned 463–564 and 462–727. System load and clocks were uncontrolled. Compare within each pair and treat small differences cautiously. The grid was CPU limited enough that a larger window sometimes measured faster. Two Forest rounds cannot establish a 4K gain.

### Independent builds

I also compiled the same test harness against the unmodified runtime at `e562eb4` and the committed runtime at `4acfbba`. These runs have no experimental switches or extra timers in the renderer. Each workload ran in four separate processes in original, optimized, optimized, original order, 150 frames per size per process. Absolute FPS varies with the run and camera sequence.

| Client | Grid | Medium wall | Forest |
|---|---:|---:|---:|
| 1280×720 | 181.9 → 181.5 | 664.8 → 775.6 | 286.8 → 285.0 |
| 1920×1080 | 179.4 → 158.6 | 561.5 → 756.2 | 175.8 → 177.4 |
| 2560×1440 | 142.1 → 234.6 | 429.1 → 713.4 | 113.6 → 115.0 |
| 3840×2160 | 166.7 → 205.8 | 253.5 → 348.4 | 56.4 → 57.8 |

**1080p grid retest.** The short independent runs disagreed with the first table. One optimized run fell to 139.8 FPS. I repeated just this size with six pairs of independent processes, alternating which build ran first and recording 450 frames each. Across 2,700 frames per build, FPS rose from **159.2 to 197.1** and p95 frame time fell from **10.30 to 7.16 ms**. Mean gather time fell from 4.712 to 3.638 ms. All six pairs favored the optimized build. This is stronger evidence than the two short runs, though the magnitude will depend on hardware and load.

## Changes and isolated measurements

Each change is active by default on its applicable path. These comparisons come from separate interleaved runs, so their FPS deltas do not add up to the table above.

| Commit | Change | Evidence |
|---|---|---|
| `d42035e` | Normalize the sun direction once, find maximum projected reach per 2,048-object range and merge the maxima. Include off-camera casters. | On the 1080p grid, 158.6 → 188.6 FPS with unchanged visibility and draw counts. Only the sun change has substantial work here. |
| `bb2b994` | Reset partial coverage on first use each frame. Full-depth cells and one byte per cell still clear up front. | In the high-detail hall at 1080p, 600.7 → 642.6 FPS. At 4K, 263.7 → 267.6 FPS and CPU grid construction 0.672 → 0.528 ms. The extra flags cost 129,600 bytes at 4K. |
| `375d9cf` | Let eligible rigid meshes from 256 triangles contribute to the existing 300,000-triangle work threshold. Keep the 500-triangle general threshold for shadows and more complex meshes. | At 1080p, 554.3 → 687.0 FPS before parallel queries. About 2,793 spheres hidden per frame, 1,036,791 → 31,269 color triangles. With no wall, the full series measured 528.3 → 529.9 FPS. |
| `4acfbba` | Query the finished grid in independent ranges and queue results in the original order. The existing worker helper runs small ranges synchronously. | Medium wall at 1080p, 687.0 → 723.3 FPS and gather 1.243 → 1.162 ms. High-detail hall, 659.2 → 713.4 FPS. |

Parallel queries saved CPU time more consistently than FPS. In the high-detail hall at 1440p they measured 524.4 → 470.1 FPS initially and 557.7 → 570.6 in a longer repeat. At 4K the repeat measured 281.6 → 266.8 despite gather improving from 1.748 to 1.643 ms. The 4K result warrants monitoring on other systems. Skipping precise bounds checks for spheres fully inside frusta gave mixed grid results, so the existing camera tests remain intact.

## Quality and regression tests

* Compared postprocessed RGBA bytes, full-resolution D32F depth values and the 3072×1024 sun depth atlas within each graphics API. The sun atlas matters in scenes with shadows. Inspected sample images of the grid, wall edges and Forest. No change to LOD, shader quality, resolution, clipping margins or shadow resolution.
* D3D12, Vulkan and OpenGL matched exactly at 720p for six camera positions each in the grid, wall and Forest. D3D11 initial checks included all seven sizes for the grid and medium wall. A few D3D11 captures differed even when repeating the baseline. The largest was the first 1440p Forest frame, with 742 color bytes and 811 depth values differing from the first capture for both the candidate and a repeat baseline.
* Rechecked D3D11 after four warm frames at each pose, rendering baseline, candidate and baseline in sequence. Across 114 comparisons, 111 had identical buffers throughout. In the other three, baseline repeats differed by 6, 13 or 111 color bytes. Every candidate byte matched at least one baseline at its position. Depth and shadow data matched exactly. This covers sampled frames, with no evidence of a visibility regression. It cannot guarantee every scene or driver.
* [Core test](../../Runtime/tests/core.cpp) checks that two half-walls fill a cell only within the same frame. [GPU wall test](../../Runtime/tests/gpu.cpp) compares occlusion off and on at three camera positions, requiring identical pictures and over 2,048 hidden objects each time. This also exercises multiple worker ranges and partially visible silhouettes.
* All 12 selected Release CTests passed on the combined source, covering core, host, detail, Forest and GPU tests. A separate D3D12 Forest run also passed.

## Method and reproduction

Windows x64, MSVC Release, Core i5-13400F, RTX 3050 OEM, driver 610.60. FPS uses D3D11 with VSync off, a hidden Win32 client sized to the backbuffer and the default post settings. Each frame calls `Lighting::render` and `bgfx::frame`. FPS is 1,000 divided by mean wall milliseconds. GPU counters are asynchronous. Shader compilation, asset loading, editor UI and gameplay are outside the timed workload. A hidden window does not measure monitor presentation. No optional plant or shadow reuse was enabled.

The first table uses instrumented builds with alternating order per round. Each process warms 70 frames, then 24 more before each block. Each mode repeats the same camera path. Grid rotates around the origin with a 78 m far plane. The other cameras move sideways. Wall scenes use fixed mesh detail. Forest uses normal distance selection and GPU plant selection above 2,000. The CSVs are `sweepGrid` (4 × 100 frames per arm per size), `combinedMid` (4 × 120) and `sweepForest` (2 × 75). `sweepMid`, `sweepHall`, `checkHall` and `sweepOpen` separate the changes. The high-detail hall uses 2,880 spheres of 5,000 triangles each. With shadows off and no eligible occludees in the original medium wall, modes 1 and 2 do the same work there.

Extract the ZIP outside the source tree. Run `python cull/analyse.py sweep combinedMid checkHall base` and `python real.py` from the extracted directory with NumPy installed. To rerun, use disposable copies of the repository with dependencies and assets. For independent builds, replace only `Runtime/tests/triangles.cpp` with `probes/stand.cpp` in each revision. For instrumentation, apply **one** patch with `git apply` to a fresh copy of `e562eb4` and build the Release `TriangleBench` target. Arguments are API, Runtime directory, scene, output CSV, frames per block, rounds, mode digits and client widths.

```text
base.patch     TriangleBench d3d11 Runtime grid basegrid.csv 85 1 034 1280 2560
timing.patch   TriangleBench d3d11 Runtime mid sweepMid.csv 120 4 156 640 960 1280 1600 1920 2560 3840
bracket.patch  TriangleBench d3d11 Runtime forest brForest.csv 0 10 060 1280 1920 2560
stand.cpp      TriangleBench d3d11 Runtime grid grid.csv 150 1 6 1280 1920 2560 3840
```

In the base probe, 0 is stock, 3 disables occlusion and 4 also bypasses plain camera rejection. In the timing and bracket probes, 0 is stock logic and modes 1, 2, 5 and 6 add each change cumulatively. Bracket mode 8 tests the rejected sphere shortcut. Zero frames requests image comparisons. The bracket probe prints per-element differences from both controls to stdout. Capture that stream alongside its CSV. In `stand.cpp`, the mode digit is a label only, 0 for original or 6 for optimized. Its extra frustum and raster columns are placeholders.
