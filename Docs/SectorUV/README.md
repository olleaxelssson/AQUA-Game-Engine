# Saint Barth packed lightmaps and lighting across sectors

[Compare the waterfront](index.html) · [D3D12 GPU samples](frames.csv) · [Five viewpoints per resolution](comparison.txt)

The previous build (ee743d1) projected six views per small sector. The new baker groups triangles by material surface and plane, packs independent UV charts into a 256 × 256 atlas and evaluates indirect lighting at covered triangle positions. The shader reconstructs UVs from each plane and excludes taps from other charts. Material UVs and vertex buffers stay unchanged.

## Bake on a copy of Saint Barth

| Metric | Projected | Packed UV |
|---|---:|---:|
| Bake time, one run each | 85.87 s | 103.08 s |
| Volumes with maps / total | 111 / 149 | 148 / 149 |
| Covered texels | 957,553 | 3,578,354 |
| Probes | 95,109 | 95,109 |
| Total .aqualight bytes | 181,819,168 | 181,819,168 |

The earlier time comes from the previous test. Each new map uses nine pages including lookup data, down from twelve. The 37 extra maps bring total storage back to the same size. All output floats passed a finiteness check. Counts measure atlas occupancy. A camera may see only a fraction of those texels.

## Moving camera in Gustavia

Direct3D 12 on an NVIDIA GeForce RTX 3050 OEM. Seven sectors, 4,302 objects, automatic local lighting enabled. The harness renders the same route without gameplay, physics, audio or streaming transitions. Each run warmed up for 240 frames at 1080p and 48 at each higher resolution, then requested 100 frames per resolution. Only distinct valid GPU timestamps count. Timing runs used profiling. Image comparisons used separate captures with profiling off.

Pooled samples from two runs per build in A–B–B–A order.

| Resolution | Before median / p95 (ms) | After median / p95 (ms) | Median change | Samples before / after |
|---|---:|---:|---:|---:|
| 1080p | 15.262 / 17.695 | 15.465 / 17.537 | +0.204 ms | 200 / 200 |
| 1440p | 19.880 / 21.153 | 19.744 / 21.360 | -0.136 ms | 199 / 196 |
| 4K | 28.982 / 29.939 | 29.256 / 30.050 | +0.274 ms | 200 / 199 |

## Reading the images

[4K porch detail](porch.png) shows the previous bake on the left and the new one on the right. The wall under the balcony picks up more light, especially beside the recessed doorway. In [the wider shot](waterfront.png) the previous bake is above the new one. The difference is local. On frame 32, 6.21%, 6.22% and 6.28% of pixels respectively changed by at least 4 levels in any RGB channel. The mean absolute channel change was about 0.75 on a 0–255 scale at each resolution. These measurements describe the change, not physical accuracy.

## Reproduction

Run ForestGpuBench in D3D12 mode on a copy of the parent level with its linked Region files. Bake separately using each revision and distinct output folders. Set A to the previous shaders and B to the new shaders. Run the corresponding executable for each build.

```
ForestGpuBench d3d12 old/shaders Runtime/shaders Maps225 0 B plain Levels/Saint-Barthelemy.level bake
ForestGpuBench d3d12 old/shaders Runtime/shaders after2 100 B profile Maps225/Baked.level moving
ForestGpuBench d3d12 old/shaders Runtime/shaders matched 0 B plain Maps225/Baked.level moving
```

Use the same matched folder and capture A first. Each compare line gives resolution and camera frame followed by changed pixels, maximum difference, draws and triangles. Each rgb line gives mean absolute RGB error and the count with a channel difference above eight.

## Limits

Up to 512 planar charts per volume fit in the atlas. Four candidates per axis and cell bound shader work. Small, curved, densely layered and unmatched surfaces can fall back to probes. The island root exceeds the 2,048 m limit and uses probes. The sector border pass includes static meshes within 16 m and local lights by range. Neighbor terrain, generated paths and vegetation instances are excluded. This does not guarantee seamless transitions between probe grids.
