# Saint Barth terrain texture sampling

[Interactive waterfront comparison](index.html) · [D3D12 timings](frames.csv) · [Five viewpoints per resolution](comparison.txt)

## What changed

The baseline is f8c5fc8. The baseline uses four painted weights with one average diffuse color per layer. In the new bake each terrain ray hit is transformed back to terrain coordinates. The solver samples the full paint field and scales the texture coordinates by terrain size divided by the layer tile size. It uses wrapping and bilinear filtering at mip zero and the terrain shader's noise-driven offsets for varied layers. Source images are decoded once per file per bake and reused across the sectors.

For a mean alpha below 0.99 the sample alpha supplies height. Otherwise height is half the sampled brightness divided by mean brightness, with a 0.02 denominator floor and the result clamped to 0–1. Each paint weight is multiplied by 2 raised to the power of 12 times blend strength times height. The solver normalizes these weights, applies the shader's 2.2 power to sampled RGB and multiplies by the layer tint.

This is diffuse reflectance at the ray hit. No screen derivatives are available to choose the camera's mip level. The CPU uses the image-wide mean as the shader's coarsest mip reference. Dynamic tracks, root shading, view-dependent filtering, normal maps and the shader's cosmetic brightness variation are outside this calculation. Live automatic probes keep the previous mean-color method. Existing baked files need a new bake to pick up the change.

## Test coverage

The Saint Barth copy uses four distinct terrain textures. All 23 visible terrain tiles use height blending and all 92 layer slots use variation. The full island was baked using the shared engine functions through ForestGpuBench.

The D3D12 regression suite passed. These controls measure summed red irradiance on the receiving floor in a two-sector test. They are not frame times or island brightness readings.

| Controlled change | Result |
|---|---:|
| Low alpha on red layer | 4,042.21 |
| Low alpha on competing layer | 18,723.30 |
| Opaque bright band in center, blend off | 8,325.14 |
| Same histogram with bright ends, blend off | 5,378.29 |
| Center band with brightness-based blending | 12,584.60 |

## Bake on the island copy

| Metric | Mean colors | Per-hit texels |
|---|---:|---:|
| Full bake | 234.94 s | 169.89 s |
| Sector atlases | 148 | 148 |
| Covered texels | 3,330,415 | 3,330,415 |
| Probes with island root | 92,291 | 92,291 |
| Lighting file bytes | 181,605,000 | 181,605,000 |

All 149 light files passed the finite-value check. The chart ID at every atlas location matched the baseline. Of 3,330,415 covered texels, 3,330,290 changed by more than 0.00001 on at least one irradiance channel. Studio also passed the bake, reopen and export test on a small project.

The baseline bake time comes from the earlier test. Both single bakes overlapped other build and test work. The faster observed bake is not a controlled speedup measurement. The GPU measurements below used fresh runs after the other work finished.

## Gustavia waterfront

The moving camera loads seven regions. Both builds keep automatic local lighting and use the same D3D12 shaders on an NVIDIA GeForce RTX 3050 OEM. The harness excludes physics, gameplay, audio and streaming transitions. Each timing run warms up for 240 frames at 1080p and 48 at each higher resolution, then requests 100 frames per resolution. Only distinct valid GPU timestamps enter the statistics. Unprofiled captures use five viewpoints. The slider shows frame 32.

Pooled samples from two runs per build in A–B–B–A order.

| Resolution | Before median / p95 (ms) | After median / p95 (ms) | Median change | Samples before / after |
|---|---:|---:|---:|---:|
| 1080p | 15.278 / 16.049 | 15.171 / 15.895 | -0.107 ms | 200 / 200 |
| 1440p | 18.681 / 19.642 | 18.698 / 19.602 | +0.017 ms | 197 / 196 |
| 4K | 27.493 / 29.400 | 27.386 / 28.995 | -0.107 ms | 198 / 197 |

[Original frames](waterfront.png) show the previous bake above the new bake. They look nearly identical. The [96x absolute RGB difference](difference.png) highlights the distant waterfront, hillside and water. It is a diagnostic from the 1080p pair, amplified before downsampling. It can include minor renderer variation.

At frame 32 the mean absolute RGB differences were 0.0311, 0.0314 and 0.0318 on a 0–255 scale for 1080p, 1440p and 4K. Only 0.008%, 0.007% and 0.008% of pixels respectively changed by at least four levels on an RGB channel. The controls verify that individual texture samples affect indirect light. The harbor shot does not show a substantial visible improvement.

## Repeat

Use the matching executable and a separate bake folder for each revision. Use A for the previous executable and B for the new one. Use the same matched folder and capture A first.

```
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders audit 0 B plain Levels/Saint-Barthelemy.level land
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders Maps228 0 B plain Levels/Saint-Barthelemy.level bake
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders after2 100 B profile Maps228/Baked.level moving
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders matched 0 B plain Maps228/Baked.level moving
```

The comparison file lists changed pixel count, maximum difference, draws and triangle count for each camera position. Its RGB rows show mean absolute channel error and pixels with a channel difference above eight.
