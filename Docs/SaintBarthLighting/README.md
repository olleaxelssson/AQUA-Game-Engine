# Saint Barth lighting measurements

[Compare the waterfront frames](index.html) • [GPU samples](frames.csv) • [Pixel differences](comparison.txt)

Direct3D 12 on an NVIDIA GeForce RTX 3050 OEM. The baseline uses 4183032 and the previous island grid. The new build loads the baked sector volumes. Both runs keep the existing automatic local lighting. The camera moves through Gustavia with seven sectors loaded. The scene uses the same source assets and weather settings. Gameplay, physics, audio and streaming transitions are excluded.

The first four runs used 100 measured frames per resolution in before, after, after, before order. A later pair used 160 each. GPU timestamps can be delayed or missing. Counts below include only valid, distinct frame numbers within each run. Each resolution warms up for 48 frames, or 240 frames for the first resolution. Times are median / 95th percentile in milliseconds. One other game process remained open. Background load and memory pressure make the 4K results particularly variable.

| Run | 1080p | 1440p | 4K |
|---|---:|---:|---:|
| before1 | 15.96 / 17.01 | 20.64 / 23.16 | 53.72 / 62.59 |
| after2 | 16.36 / 20.87 | 19.99 / 23.64 | 33.46 / 40.28 |
| after3 | 16.24 / 17.31 | 19.68 / 21.38 | 30.13 / 31.42 |
| before4 | 15.82 / 16.92 | 18.25 / 19.51 | 29.31 / 31.68 |
| before5 | 16.38 / 17.53 | 19.87 / 22.18 | 28.99 / 31.60 |
| after6 | 16.33 / 17.01 | 19.99 / 21.73 | 29.89 / 31.06 |

Across three runs per build, the median of the run medians was 15.96 to 16.33 ms at 1080p, 19.87 to 19.99 ms at 1440p and 29.31 to 30.13 ms at 4K. The first 4K baseline was unusually slow. Small differences are within observed run variability.

![Before above and after below](waterfront.png)

## Bake

The full bake took 85.87 seconds from the start of the bake routine to completion of lighting file writes. This excludes initial level loading and saving the parent level. The previous island-only bake took about 9.58 seconds and did not process the 148 sectors. The new bake generated 181,819,168 bytes in 149 files. All 95,109 probes and all surface data were checked for finite values. There were 134 different grid dimensions.

Each grid adapts to the number of static receivers and the sector span. There is no within-grid subdivision. The island and 37 large sectors use probes alone. The 111 smaller sectors have 957,553 valid lightmap texels across six 128 × 128 projections per sector. Each texel uses 16 cosine-weighted rays and samples the indirect probe solution. The lighting shader rejects receiver depth mismatches and falls back to probes on occluded layers. The maps are world-space projections. They do not require UV unwraps. Sectors are baked separately, so a building in one sector cannot cast indirect shade into another.

The five sampled camera positions at each resolution include frame 32, used in the viewer. At 1080p, 205,737 pixels in that frame changed by more than eight levels in at least one RGB channel. This measures a difference, not a quality score.

## Reproduction

Build ForestGpuBench in both revisions and keep the baseline shader folder. Run the new executable with the bake route on a copy of the project. Set the destination to a new folder under Levels. Use the resulting Baked.level for the new run.

```text
ForestGpuBench d3d12 old/shaders Runtime/shaders Levels/Maps 0 A plain Levels/Saint-Barthelemy.level bake
baseline d3d12 old/shaders Runtime/shaders before 160 A profile Levels/Saint-Barthelemy.level moving
ForestGpuBench d3d12 old/shaders Runtime/shaders after 160 B profile Levels/Maps/Baked.level moving
```

For matched captures use zero frames, the same capture folder for both runs and plain in place of profile. Run A first.
