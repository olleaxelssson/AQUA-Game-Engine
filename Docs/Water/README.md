# Water trials

**New coastal pass** · [Surf comparisons and clips](Surf/index.html) · [Setup and results](Surf/README.md). Open Beach to start on sand. The measurements and limitations below describe the previous build.

Open [Water](../../Projects/Water/Water.aqua-proj) in Studio. Select River, Lake or Ocean and press Play. In Lake and Ocean, try E beside the skiff and WASD to steer. Space rises while swimming. The river uses a path. The other levels use Water boxes. Set detail from 0 to 1 in the component inspector to blend in the new shading. The scenes use 1. Older levels default to 0. River clearance, the flow profile, edge refraction and reflection selection changed globally.

[Compare frames](index.html) or watch [River](River.mp4), [Lake](Lake.mp4) and [Ocean](Ocean.mp4). A is the original engine. C uses the new water on the same scene. D adds bed and wood maps and grounds the stones. F adds the skiff and swimming trigger and adjusts the water extent to fit the physics limit. The movies advance the camera and water clock with fixed object poses. They do not measure gameplay physics.

## Results

GeForce RTX 3050 OEM, driver 610.60, Direct3D 11, 1920 × 1080. Each run has 1.5 s of warm-up and 360 frames. The camera stays at (0, 1.65, -4) looking toward (0, 0.12, 6). Measurements cover the entire renderer in milliseconds. One run per version cannot distinguish small differences from noise.

| Scene | GPU median A → F | GPU p95 A → F | CPU submission median A → F | Frame p95 A → F |
|---|---:|---:|---:|---:|
| River | 6.35 → 6.43 | 8.03 → 7.83 | 1.91 → 1.93 | 8.16 → 7.84 |
| Lake | 5.54 → 5.48 | 7.07 → 6.92 | 1.40 → 1.45 | 7.10 → 6.94 |
| Ocean | 3.58 → 3.52 | 5.09 → 4.85 | 0.30 → 0.31 | 5.23 → 4.91 |

[Original](before.txt) · [Textured](after.txt) · [Final](final.txt). Build WaterBench in build/engine. From the repository root run `build/engine/Runtime/WaterBench.exe d3d11 Runtime/shaders Projects/Water build/tides/repeat bench all F 1920 1080`. Use shots at 1280 720 for PNGs. The letter labels the current build. Archived A used 0a99161 and the initial demo geometry. The generator produces the final levels only.

## Sources and limits

Run tools/textures.py then tools/make.py from the repository root to regenerate the demo. This overwrites demo assets. The three 1K diffuse and DirectX normal pairs are [Poly Haven CC0](https://polyhaven.com/license). Rob Tuytel made [mud](https://polyhaven.com/a/brown_mud_02) and [sand](https://polyhaven.com/a/coast_sand_03), and [river gravel](https://polyhaven.com/a/river_small_rocks) with adjustments by Rico Cilliers. Scale is 1.3, 3 and 2.9 m respectively. Trees, stones, grass and weathered planks come from the existing Surfaces project.

The ocean uses four analytic waves with a nonlinear crest correction shared with buoyancy. Foam is procedural and has no history. Banks still show straight edges. River foam can form away from rocks. There is no new current solver, breaking surf, persistent shoreline wetness, FFT, calibration pool or weather sequence. The existing wake and swimming scripts run in the lake and ocean. Steering, mixed-body joins, a clean export of these levels and underwater transitions still need manual verification. The existing box impact export test passed on D3D11, Vulkan and OpenGL.

