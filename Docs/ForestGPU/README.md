# AQUA Forest GPU comparison

[Inspect the paired PNGs](index.html) · [Raw frames](frames.csv) · [Block statistics](timings.txt) · [Profiler](passes.txt) · [Pixel differences](pixels.txt)

Windows Release build, GeForce RTX 3050 OEM, driver 610.60, Direct3D 11. Both versions use the same executable and Forest.level. A loads shader files from af8cdac. B loads the optimized files. No settings, assets, draw distances or render scales changed.

| Size | Before ms | After ms | Time saved | FXAA ms |
|---|---:|---:|---:|---:|
| 1080p | 5.951 | 5.887 | 1.08% | 0.229 → 0.182 |
| 1440p | 9.130 | 9.058 | 0.79% | 0.407 → 0.319 |
| 4K | 18.684 | 18.481 | 1.09% | 0.902 → 0.703 |

| Size | Samples A / B | Total p95 ms | Depth prepass ms | Metallic roughness ms |
|---|---:|---:|---:|---:|
| 1080p | 579 / 587 | 7.185 → 7.066 | 1.217 → 1.224 | 2.563 → 2.580 |
| 1440p | 600 / 600 | 10.438 → 10.390 | 2.018 → 2.028 | 4.613 → 4.496 |
| 4K | 600 / 600 | 19.916 → 19.929 | 4.768 → 4.390 | 10.005 → 9.568 |

## What changed

* Distant foliage sometimes uses one atlas view. With initial coverage at or below 0.02 the existing algorithm applies no parallax correction, so the second lookup sees the same coverage. This cannot pass the final 0.5 test. Reject that fragment before the second lookup and material reads. Three-view blending still evaluates all contributing frames.
* FXAA returns the center color for exactly zero search direction. All four filtered taps would sample that point. A saturated center blend mask also makes four HDR neighbor reads unnecessary. Remaining taps specify mip zero on single-level targets to avoid implicit derivatives in divergent branches.
* Earlier LOD rejection, alternate atlas sampling, shadow gathering and SSAO changes did not give reliable enough gains or pixel equivalence. They were excluded. The whole-frame comparison tests the retained changes together. The individual foliage gain is unresolved.

## Measurement

For each block the renderer reloads, then tests the resolutions in increasing order. The camera moves sideways on a sine curve with fixed simulation time. Each resolution gets 48 warmup submissions and 150 measured submissions. Eight blocks in ABBABAAB order balance early and late runs. Whole-frame results pool valid GPU timestamps by resolution and version, dropping repeated GPU frame numbers per block. The median uses the midpoint for even counts. The p95 is sorted index floor(0.95 × count). The CSV draw and triangle counts refer to CPU submissions. GPU timings arrive asynchronously and can lag those counts. The timer measures offscreen rendering and excludes display presentation. Background activity, clock changes and camera position affect the results. Small changes within the block spread should be treated as uncertain.

The separate BAAB profile uses 110 submissions per size. Each pass value above is the median of two block medians for that version. Each log lists sample count, middle value (upper for even counts) and p95 in milliseconds. Profiling adds overhead. Pass medians cannot be added to reconstruct frame time.

Five camera samples per resolution matched exactly in all RGBA8 channels before PNG export. The viewer shows sample 32 with display alpha forced opaque. This checks 70,272,000 pixel pairs across 15 frames. It does not cover every camera, animation or backend. GLSL and SPIR-V were compiled only.

## Reproduce from the repository root

Extract the baseline shader directory first. Use a configured Release build with the test targets enabled.

~~~powershell
git archive -o build/baseline.zip af8cdac Runtime/shaders
Expand-Archive build/baseline.zip build/baseline -Force
cmake --build build/engine --config Release --target ForestGpuBench
$bench = "build/engine/Runtime/ForestGpuBench.exe"
$common = "d3d11","build/baseline/Runtime/shaders","Runtime/shaders"
& $bench @common build/images 0 AB
& $bench @common build/timing 150 ABBABAAB
& $bench @common build/profile 110 BAAB profile
~~~
