# Saint Barth painted terrain and procedural path lighting

[Full-size comparison](index.html) · [D3D12 samples](frames.csv) · [Five viewpoints at each resolution](comparison.txt)

## Scene and lighting

The previous build, 81791ab, used one ground color for a whole tile. The new solver transforms each terrain hit back into tile coordinates and bilinearly samples the four full-resolution paint weights. It multiplies each layer tint by the mean color of that layer's diffuse texture and blends the four contributions in linear space. This approximates diffuse bounce. It does not sample the exact image texel, surface normal map or shader height blend. Changing paint, layer colors or texture references now changes the ground cache key.

The baker uses the generated triangles of visible static procedural surfaces, including roads that have control points and no model asset. It generates neighboring geometry with the source level's transforms, translates it into the receiving sector and tests its bounds against a 16 m border. Foreign paths block rays and contribute bounce and emission. They do not consume receiver slots in the neighboring atlas. Rivers and water stay excluded. Rebake existing projects after changing terrain or paths.

On a copy of Saint Barth, the scene audit counted 23 visible parent terrain tiles and 877 eligible generated paths in linked regions. No parent paths were found. The four layers had 3,110,732, 2,019,741, 362,496 and 6,926,020 points with nonzero paint respectively. A point can contribute to multiple layers. These are scene totals, not counts of paths visible to the waterfront camera.

## Verification

The D3D12 suite passed. In a translated two-sector test the sum of red irradiance across the receiver atlas was 3,811.58 for dark soil, 11,344.90 for a 127/128 blend and 18,958.80 for red rock. A road generated from three control points in the neighbor produced 4,974.12 with ordinary material and 146,025 with exaggerated emission. Moving the road 200 m away restored the original 4,592.95. These controls check that both materials and position affect the receiver. The small Studio workflow test baked, reopened and exported byte-identical lighting.

## Bake on the island copy

| Metric | First layer | Painted layers and paths |
|---|---:|---:|
| Full bake | 164.11 s | 234.94 s |
| Sector atlases | 148 | 148 |
| Covered texels | 3,577,560 | 3,330,415 |
| Probes with island root | 95,109 | 92,291 |
| Lighting file bytes | 181,819,168 | 181,605,000 |

All 149 light files passed the finite-value check. Including generated paths as local receivers can expand the bounds of a sector. With adaptive spacing and fixed chart budgets, 65 sectors changed grid dimensions and total occupied atlas texels fell by 6.9%. Coverage counts do not measure quality at a given surface. The previous time is from the earlier test. Both bakes overlapped other build and test work, so treat them as indicative single runs. Timing captures started after those jobs finished.

## Gustavia waterfront

Direct3D 12 on an NVIDIA GeForce RTX 3050 OEM. The moving camera loads seven regions with automatic local lighting enabled. The harness excludes physics, gameplay, audio and streaming transitions. The two builds share D3D12 shaders. Each timing run warms up for 240 frames at 1080p and 48 at each higher resolution, then requests 100 frames per resolution. Only distinct valid GPU timestamps enter the statistics. Unprofiled captures use five viewpoints. The slider shows frame 32.

Pooled samples from two runs per build in A–B–B–A order.

| Resolution | Before median / p95 (ms) | After median / p95 (ms) | Median change | Samples before / after |
|---|---:|---:|---:|---:|
| 1080p | 15.166 / 15.898 | 15.357 / 16.835 | +0.191 ms | 200 / 200 |
| 1440p | 18.691 / 19.973 | 18.624 / 19.517 | -0.067 ms | 195 / 199 |
| 4K | 27.434 / 28.899 | 27.350 / 29.547 | -0.084 ms | 198 / 199 |

[Harbor crop at 4K](harbor.png) shows the previous lighting on the left and new lighting on the right. The plaster, shutters and stone quay across the water are brighter and warmer. Some dark patches at the windows have lifted and local shadow contrast is lower. The effect is less pronounced in the foreground of the [full view](waterfront.png), with before above after. On frame 32, 24.46%, 24.47% and 24.55% of pixels respectively changed by at least four levels on an RGB channel. The mean absolute channel change was 2.54, 2.54 and 2.55 on a 0–255 scale. This comparison shows differences, not proof of greater physical accuracy.

## Repeat

Use the matching executable and a separate bake folder for each revision. Use A for the previous executable and B for the new one. Use the same matched folder and capture A first.

```
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders audit 0 B plain Levels/Saint-Barthelemy.level land
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders Maps227 0 B plain Levels/Saint-Barthelemy.level bake
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders after2 100 B profile Maps227/Baked.level moving
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders matched 0 B plain Maps227/Baked.level moving
```

The comparison file lists changed pixel count, maximum difference, draws and triangle count for each camera position. Its RGB rows show mean absolute channel error and pixels with a channel difference above eight. Image changes include both features, new receiver coverage and differences in chart packing.
