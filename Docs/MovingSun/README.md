# Shadows in motion

[Image slider](index.html) • [Frames](frames.csv) • [Timings](passes.txt) • [Image checks](pixels.txt)

Saint-Barthélemy harbor. A is f41a592. B separates the fixed and moving sun casters. Both builds used the wind route in ForestGpuBench.

| Native size | GPU median ms | Saved | GPU p95 ms | Median draws | GPU samples |
|---|---|---|---|---|---|
| 1080p | 18.34 → 17.75 | 3.2% | 20.85 → 19.00 | 3329 → 2223 | 150 → 136 |
| 1440p | 19.16 → 18.75 | 2.2% | 20.17 → 20.85 | 3342 → 2197 | 150 → 125 |
| 4K | 21.29 → 20.57 | 3.4% | 22.51 → 21.53 | 3340 → 2142 | 149 → 150 |

## Image checks

The comparison shows camera sample 32 at each size. The foreground mesh is in both captures. The same seven sectors and the same 4,153 objects are loaded. The engine compared five RGBA frames per size. Each line in pixels.txt gives width and sample, changed pixels, maximum channel difference, draws and triangle counter. The table measures RGB values of the displayed pairs.

| Size | Mean absolute channel difference out of 255 | Pixels over 8 | Max difference |
|---|---:|---:|---:|
| 1080p | 0.00011 | 12 | 46 |
| 1440p | 0.00090 | 10 | 54 |
| 4K | 0.00206 | 233 | 89 |

## Test conditions

RTX 3050 OEM, D3D11, Release. One run per version. Camera at (178, 3.2, 60), looking toward (215, 3, 20). Wind speed is 4 m/s. The animation clock advances by 1/60 s per submitted frame. Physics, gameplay and audio are disabled. The benchmark uses Lighting defaults and level post-processing. The Player can also reuse the far cascade. Each size uses 150 submissions after 240 warm-up frames at 1080p and 48 at each larger size. GPU timestamps arrive asynchronously. Invalid and duplicate IDs are omitted. Medians use the upper middle timing. Draw counts measure submissions and can be offset from GPU samples. Small differences can fall within run-to-run variation.

## What changed

The renderer keeps a separate D32F atlas for fixed geometry when a stable projection has animated casters. It allocates 3072 × 1024 × 4 bytes (12 MiB) on demand. A full-depth copy restores the background before dynamic rigid bodies, posed and generated meshes, and wind-driven foliage draw over it. This prevents stale silhouettes after an object moves away. The original lighting and shadow samplers still read one combined depth map. An unsupported backend, changed near projection, camera cut or alternate far-map frame can fall back to ordinary shadow drawing.

The cache checks fixed geometry per cascade. A changing sun, a moving fixed object, changing terrain LOD or asset uploads can still trigger static work. This system does not reproject shadows to a new camera. It preserves shadow resolution, shader quality, view distance and scene detail.

## Reproduce

Build the same wind-enabled Runtime/tests/forest_gpu.cpp against both renderers. Run from the repository root. Replace VERSION with A or B and OUTPUT with a separate folder per run. For image readback use 0 frames and the same output folder, A first.

    build/engine/Runtime/ForestGpuBench.exe d3d11 Runtime/shaders Runtime/shaders OUTPUT 150 VERSION profile ../Engine-My-Games/Saint-Barthelemy/Levels/Saint-Barthelemy.level wind

## Camera motion

Separate moving-camera run with fixed animation time and a lateral camera shift of up to 0.6 m. B ran first. Positive changes mean longer frame times. Replace wind with moving in the command above. [Frames](motion.csv) · [Timings](motion.txt)

| Native size | GPU median ms | Change | GPU p95 ms | Median draws | GPU samples |
|---|---|---|---|---|---|
| 1080p | 18.37 → 18.28 | -0.5% | 23.95 → 20.72 | 3318 → 3318 | 150 → 150 |
| 1440p | 18.92 → 19.07 | +0.8% | 19.90 → 21.59 | 3335 → 3335 | 136 → 139 |
| 4K | 22.53 → 22.56 | +0.1% | 23.56 → 24.68 | 3334 → 3333 | 148 → 149 |
