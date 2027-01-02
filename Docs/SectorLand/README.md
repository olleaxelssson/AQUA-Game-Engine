# Saint Barth terrain and plant lighting

[Full-resolution divider](index.html) · [Frame timings](frames.csv) · [Five camera positions per resolution](comparison.txt)

## Bake

The baseline is f8d7dbd. Both builds use packed planar UV charts and the same D3D12 shaders. The new offline baker gathers terrain from the parent and sibling regions in local sector coordinates. A 100 m margin bounds the terrain patch. Large patches over 65,536 cells use a reduced height field. Ground reflectance uses the first layer as in the local solver. Plant density uses the existing 40 m neighborhood plus crown reach. The baker remaps each terrain's plant roots and preserves the transforms, cutouts, colors and shadow settings of their parts.

A scan of the copied Saint Barth parent found 23 visible terrain tiles with 1,304,450 authored plant instances. The linked regions contain no terrain of their own. Those totals describe the source scene. Only nearby instances contribute to a sector. The extra terrain and plants affect ray transport without taking receiver chart slots. A new bake is required for existing projects.

| Metric | Before | After |
|---|---:|---:|
| Full bake | 103.08 s | 164.11 s |
| Sector atlases | 148 | 148 |
| Covered texels | 3,578,354 | 3,577,560 |
| Probes including root | 95,109 | 95,109 |
| Bake bytes | 181,819,168 | 181,819,168 |

All 148 sector files changed. All 94,944 sector probes had at least one coefficient change above 0.00001. Every output float was finite. The island root remains on its original probe path. The earlier bake time comes from the previous test. The new bake overlapped some build and regression work, so these single-run bake times are indicative. The timed rendering runs started after those jobs finished.

## Controlled D3D12 regression

A floor in one file receives light from a translated sector. Summing the red irradiance of the floor atlas gives 4,592.95 with the neighbor far away, 4,880.13 with nearby bare ground, and 4,666.14 with a canopy from a hidden parent and a mesh child. Turning off that child's shadow flag restored the bare-ground result within 0.01. These are test-scene values. Studio also baked, reopened and exported byte-identical lighting in its small workflow test.

## Gustavia waterfront

The benchmark loads seven regions and moves through the waterfront with automatic local lighting enabled. It excludes gameplay, streaming transitions, physics and audio. The renderer uses Direct3D 12 on an NVIDIA GeForce RTX 3050 OEM. Warmup is 240 frames for 1080p and 48 for each higher resolution. Each timing run requests 100 frames per resolution. Only distinct valid GPU timestamps enter the statistics. Separate unprofiled captures use five camera positions at each resolution. The slider shows frame 32.

Pooled samples from two runs per build in A–B–B–A order.

| Resolution | Before median / p95 (ms) | After median / p95 (ms) | Median change | Samples before / after |
|---|---:|---:|---:|---:|
| 1080p | 14.487 / 15.106 | 14.594 / 15.078 | +0.107 ms | 200 / 200 |
| 1440p | 17.940 / 18.513 | 17.990 / 18.580 | +0.050 ms | 200 / 200 |
| 4K | 26.526 / 27.288 | 26.615 / 27.197 | +0.090 ms | 200 / 200 |

[4K harbor crop](harbor.png) shows before on the left and after on the right. The distant facades and quay are slightly warmer and darker. The effect is subtle in [the full view](waterfront.png), with before above after. At frame 32 the fraction of pixels changing by at least four levels on any channel was 3.25%, 3.26% and 3.27% respectively. Mean absolute RGB differences were 0.188, 0.189 and 0.188 on a 0–255 scale. The waterfront comparison measures the combined effect. The controlled canopy test isolates vegetation.

## Repeat the comparison

Use separate output folders for the previous and current bakes on copies of the same level. Use the corresponding executable for each build. Replace B with A for the previous executable and capture A first in the same matched folder.

```
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders audit 0 B plain Levels/Saint-Barthelemy.level land
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders Maps226 0 B plain Levels/Saint-Barthelemy.level bake
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders after2 100 B profile Maps226/Baked.level moving
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders matched 0 B plain Maps226/Baked.level moving
```

The comparison file lists changed pixel count, maximum difference, draws and triangle count for each camera position. Its RGB rows show mean absolute channel error and pixels with a channel difference above eight. Image differences include changes to chart packing and sampling as geometry enters the bake. They do not measure physical accuracy.
