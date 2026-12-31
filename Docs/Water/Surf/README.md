# Surf on a sloping beach

[Compare the scenes](index.html) · [Beach video](Beach.mp4) · [Jetty video](Ocean.mp4)

The left side uses the previous water pass with the same new ground. The right side enables surf. To walk to the breaking waves, open Projects/Water/Water.aqua-proj, choose Beach and press Play. Turn left toward the water. In Ocean you start on the jetty instead. Depth steps is a separate calibration pool with surfaces at 0.1, 0.5, 1, 2 and 5 m below still water.

## Make another beach

1. Use a horizontal Water box. Place a sand bank that rises one metre for each eight metres along positive world X. The demo uses an angle of −0.124355 radians about Z. Check the collision shape too.
2. Set the Water fields detail and surf to 1. Set beach_x to the world X where the bed meets still water and beach_z to the center of the active strip. The example uses 14 and 15. Height, length and speed control the waves. Foam controls the visible amount.
3. Give the bank a material with a positive soak value. Use the normal shaded material path. Leave the snow and mud track texture free. The shore reuses its sampler when there are no tracks.
4. Watch from (18, 3, 14) facing (9, 0, 24). Follow the leading white edge toward land. The foam should break up as the wave drains. The exposed sand should keep a dark reflective strip and then lighten. Set surf to zero to return to the previous model.

## How it works

The CPU evaluates six directional wave trains with gravity dispersion, shorter waves in the shallows, refraction toward the shore and a height correction at steep crests. It advances phase along each grid column by rotation. The same wave model supplies the buoyancy and swim height queries. The renderer samples a 192 × 256 field at 25 cm spacing. Each update uploads 768 KiB. Four channels carry displacement, foam, wetness and active breaking. The GPU reconstructs slopes from neighboring heights and mixes in fine ripples. The strip fades into the existing four-wave ocean offshore and toward its two ends.

Foam travels landward by sampling the prior field upstream. A breaking crest and shallow contact add bubbles. On open water the foam loses half its strength in about 0.96 seconds. Sand stores maximum recent coverage with a drying half-life of about 3.65 seconds. The surface history stops with the clock. It resets after a time reversal, a jump over half a second, disabling the field or moving the reference point. The stills give the new field four seconds to settle. The movies use fixed object poses with a moving camera and water clock.

## Limits

This is a spilling breaker on a single-valued height field. It cannot form an overhanging tube. The active area is 48 × 64 m and belongs to the selected horizontal Water surface. The simulation assumes a straight uniform slope. It does not derive bathymetry from arbitrary terrain or simulate diffraction behind headlands. It does not add FFT waves, volumetric spray or a new river solver. Use the existing analytic ocean beyond the nearshore band. Wetness can disappear when a track map takes its sampler. The step tests exercise crest decay, wet history, pause and agreement with direct height evaluation. An actual boat trip through the breaker still needs a manual check.

## Measurements on the RTX 3050 OEM

The comparison uses D3D11 at 1920 × 1080 with the same sloped beach, sand maps, lighting and cameras. Each run warms up for 1.5 s, then times 360 frames with advancing water time. The table averages the two run medians and the two 95th percentiles separately. The CPU column includes field evaluation, upload submission and rendering commands. The frame time includes overlap between CPU and GPU. All values are milliseconds.

| Camera | GPU median before → after | CPU median before → after | Frame median before → after | Frame p95 before → after |
|---|---:|---:|---:|---:|
| Beach | 3.22 → 3.20 | 0.26 → 1.31 | 3.24 → 3.30 | 4.06 → 3.83 |
| Jetty | 3.45 → 3.39 | 0.50 → 1.50 | 3.47 → 3.48 | 4.80 → 4.20 |

Raw sequence in order of execution: [previous](B3.txt), [surf](N3.txt), [surf](N4.txt), [previous](B4.txt). The earlier B1/N1/N2/B2 trials are kept separately because other workloads were active and some p95 values exceeded 100 ms. Small changes in GPU or frame times do not show a reliable speedup. The CPU cost of about 1 ms is the main tradeoff. This benchmark does not include stepping gameplay.

Run Scripts/CompareWater.ps1 for a fresh comparison of the surf switch in the current executable. The archived results use the actual previous executable and shaders. Compile tools/field.cpp from the parent directory as described at the top of that file to run the field test. At 30, 60 and 120 Hz, after six seconds there were 2498, 2497 and 2499 cells with residual foam away from a crest. Each had 1303 drying cells. Maximum error between the CPU field and direct height evaluation was 0.000008 m at cell centers. Mesh interpolation is a separate source of error.

[Exported game frames](Backends.png) show D3D11 and D3D12 across the top row, Vulkan and OpenGL below. Scripts/TestWaterScenes.ps1 plays each demo and builds a clean Ocean export for all four APIs.
