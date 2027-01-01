# Moving camera shadows

[Image slider](index.html) • [Frames](frames.csv) • [Timings](passes.txt) • [Image checks](pixels.txt)

Saint-Barthélemy harbor. A is b74714d. B reuses fixed sun cascades across camera movements. Both builds used the moving route in ForestGpuBench.

| Native size | GPU median ms | Saved | GPU p95 ms | Median draws | GPU samples |
|---|---|---|---|---|---|
| 1080p | 19.20 → 18.03 | 6.1% | 27.23 → 27.27 | 3321 → 2226 | 174 → 190 |
| 1440p | 20.21 → 20.16 | 0.2% | 25.71 → 25.69 | 3338 → 2203 | 208 → 204 |
| 4K | 28.70 → 23.54 | 18.0% | 30.89 → 25.75 | 3339 → 2148 | 240 → 240 |

The 240-frame run had approximately one-third fewer draw calls at every size. The far static cascade appeared in 10 of 240 GPU samples at 4K, down from 240. The two runs disagree on the size of the GPU savings, especially at 4K. Treat the timings as observations of this camera route.

## Image checks

Across 15 readbacks, the largest mean channel error was 0.0117 out of 255. At most 0.0028% of pixels in any one frame changed by more than eight levels in at least one RGB channel. The frames are not bit-identical.

The comparison shows camera sample 32 at each size. The same seven sectors and the same 4,153 objects are loaded. The engine compared five RGBA frames per size. Each compare line in pixels.txt gives width and sample, changed pixels, maximum channel difference, draws and triangle counter. Each rgb line gives mean absolute RGB error on a 0–255 scale and the number of pixels with at least one channel differing by more than eight. The table measures the displayed pairs.

| Size | Mean absolute channel difference out of 255 | Pixels over 8 | Max difference |
|---|---:|---:|---:|
| 1080p | 0.00361 | 24 | 27 |
| 1440p | 0.01168 | 95 | 38 |
| 4K | 0.00303 | 163 | 45 |

## Test conditions

RTX 3050 OEM, D3D11, Release. Seven preloaded Saint-Barthélemy sectors. The camera moves from side to side by up to 0.6 m about (178, 3.2, 60), tracking (215, 3, 20). Lighting, weather and actor poses are held fixed. This is a rendering replay with the level post settings, not live gameplay. Each size uses 240 submissions after 240 warm-up frames at 1080p and 48 thereafter. GPU timestamps arrive asynchronously. Invalid and duplicate IDs are omitted. Timings use upper medians and the 95th percentile. Draws are CPU submissions and can be offset from their corresponding GPU timestamp. Small timing differences can be noise.

The optimized run preceded the clean baseline timing. The earlier 150-frame comparison is listed separately because a build overlapped part of baseline startup. The before screenshots use the same baseline executable. Images were read back separately from the timed run.

## Implementation

- Leave 12.5 cm above the highest caster when the light depth range is set by that caster. This covers the 10 cm near plane and rounding. No extra shadow texture is needed beyond the existing fixed-depth atlas.


- Keep each cascade's light-space projection independently. Test all eight corners of the current perspective slice, including the overlap with its neighbor, the temporal sample envelope and a three-texel filter margin. Check light direction, texel scale, depth range and caster height.
- Continue gathering current casters. Compare fixed geometry and material inputs before retaining depth. Render the moving layer separately when necessary. Rebuild a rejected cascade at normal resolution. The unit of reuse is a cascade, not a row of individual depth texels.
- Cuts, unsupported views and a changed sun can require full redraws. Native resolution, shadow atlas dimensions, filter settings and scene detail stay unchanged.

## Reproduce

Build Runtime/tests/forest_gpu.cpp against both renderers. Run from the repository root with VERSION set to A or B and separate OUTPUT folders. For image readback use 0 frames and the same output folder, A first.

    build/engine/Runtime/ForestGpuBench.exe d3d11 Runtime/shaders Runtime/shaders OUTPUT 240 VERSION profile ../Engine-My-Games/Saint-Barthelemy/Levels/Saint-Barthelemy.level moving

## Earlier run

Earlier 150-frame run, A first. A compiler was active during baseline startup. Negative savings mean slower rendering. [Frames](first.csv) · [Timings](first.txt)

| Native size | GPU median ms | Saved | GPU p95 ms | Median draws | GPU samples |
|---|---|---|---|---|---|
| 1080p | 19.17 → 19.83 | -3.5% | 26.90 → 26.82 | 3318 → 2214 | 146 → 125 |
| 1440p | 20.14 → 19.93 | 1.0% | 27.24 → 25.45 | 3333 → 2193 | 127 → 130 |
| 4K | 23.43 → 23.20 | 1.0% | 24.69 → 24.74 | 3334 → 2138 | 150 → 149 |
