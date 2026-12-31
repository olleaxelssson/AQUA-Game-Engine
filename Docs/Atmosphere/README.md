# Light in the air

[Interactive comparisons](index.html) · [Sun Hall walk](Hall.mp4) · [Raw timings](timings.txt)

Open [Surfaces](../../Projects/Surfaces/Surfaces.aqua-proj) in Studio and load [Sun hall](../../Projects/Surfaces/Levels/Sun%20hall.level). For the captured view, use eye (0, 1.65, -4), target (0, 0.12, 6), vertical FOV 62°. The windows are on the left. The hall uses existing Surfaces plaster and wood maps. The other captures use the Forest path and Wet street levels with fixed test lighting.

In Studio, set Fog density above zero and turn up **Light in fog**. Enable shadows and the air quality setting. For the hall, density is 0.04, height 10 m, Light in fog 1.75, bloom 0.1 and threshold 1.2. The separate God rays slider stays off so a second pass does not double the shafts. The renderer keeps fog disabled on levels that requested no fog.

## What changed

The baseline is commit 8cccffe with the same comparison cameras compiled into its benchmark. AQUA already had logarithmic froxels, point and sun shadows, Halton jitter, world-space reprojection, analytic height fog and an HDR bloom pyramid. Existing visual settings drive the updated implementation.

- Each froxel takes one sun visibility sample in each half of its depth interval. The paired samples use a spatially rotated Halton sequence and stay inside their shadow-atlas tiles. The last tenth of each split blends toward the next cascade. A narrow forward lobe and wider aerosol lobe distribute the transmitted light. Local lights retain coherent samples.
- History weight responds to angular motion, translation, fog lighting and local density differences. A changed depth range, water clip height, shadow switch or large camera jump discards the old volume. Camera cuts still clear history explicitly.
- Surface fog, particles and the volume share RGB extinction. The volume integrates three transmittance channels along the ray. A short-segment approximation avoids subtracting almost equal floats. The analytic surface integral starts at the lower end of each segment to avoid overflowing on steep downward views. The same angular skylight tint is removed from occluded air.
- HDR bloom extracts each of four samples before reducing resolution. The prefilter uses linear luminance, a quadratic knee and a hue-preserving peak limiter. The existing multiscale upsample then feeds tone mapping.

## Timings

Direct3D 11, RTX 3050 OEM, 1920 × 1080 offscreen. Two 360-frame runs per version in A/B/B/A order after 1.5 s warmup per view. Numbers in milliseconds are the means of run medians, or of run p95 values for the last timing column. CPU submission and GPU time overlap. The camera and object poses stay fixed while the world clock advances. Gameplay physics, editor drawing and screenshot readback are excluded from the timed loop.

| Camera | GPU | CPU submission | Frame | Frame p95 | Frame change |
|---|---:|---:|---:|---:|---:|
| Sun Hall | 3.512 → 3.471 | 0.322 → 0.325 | 3.522 → 3.499 | 4.182 → 4.253 | -0.022 |
| Canopy | 6.986 → 6.863 | 1.067 → 0.905 | 6.970 → 6.910 | 8.408 → 7.916 | -0.060 |
| Forest trail | 7.272 → 7.304 | 1.220 → 1.175 | 7.299 → 7.324 | 9.038 → 8.580 | +0.025 |
| Wet street | 4.855 → 4.938 | 0.396 → 0.386 | 4.874 → 4.968 | 5.595 → 5.812 | +0.094 |

Small changes overlap run-to-run variation. The measurements compare the complete passes together. A timing decrease in one camera is not evidence that the extra samples speed up rendering.

## Verification

The full RenderTests executable passed on Direct3D 11, Direct3D 12, Vulkan and OpenGL. Studio opened a copy of the Surfaces project, loaded Sun hall and completed 60 simulation steps. The renderer test with a roof over half the scene measured a red-channel value of 80 on each side under direct sun on D3D11. Adding the roof reduced the covered sample to 7 and left the exposed sample at 80. The camera-turn test reported zero pixels over its change threshold on all four APIs. These checks cover one controlled turn and shadow configuration.

## Reproduction

Build the WaterBench CMake target in build/engine. The camera harness in [shots.cpp](../Water/tools/shots.cpp) supports the atmosphere switch. To reconstruct the control, use that same harness against the engine and shaders from 8cccffe. From the repository root, run [CompareAtmosphere.ps1](../../Scripts/CompareAtmosphere.ps1) with -Before pointing at the baseline executable and -OldShaders pointing at its unmodified shader directory. The local defaults use build/atmo/old.exe and build/atmo/old. The script reuses the benchmark's River camera to load a temporary copy of Sun Hall. The level and assets are identical between versions. For stills it saves the second capture to give indirect lighting extra time to settle.

Use -Walk with a separate -Output directory for the two sets of 60 PNGs. The paired video shows 800 × 450 per side at 15 fps. It follows 4 seconds of simulated motion. No interpolation or color correction is applied.

## Scope

This is a single-scattering approximation with a finite camera-aligned grid. Thin shadows can soften, especially at long range. The last shadow cascade fades to unshadowed sun. Reprojection cannot recover detail that was never sampled and may leave brief trails from moving occluders. Spectral response uses RGB coefficients rather than a full wavelength simulation. The compute path needs writable 3D RGBA16F textures. The existing analytic fog path remains available without it.
