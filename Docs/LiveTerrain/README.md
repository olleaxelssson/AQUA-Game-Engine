# Saint Barth live terrain probes

[Resolution slider](index.html) · [Raw GPU measurements](frames.csv) · [Five viewpoints at each resolution](comparison.txt)

## Setup

Both runs use the same copy of Saint Barth, including all 149 baked lighting files from 1fce979. The baseline uses mean terrain colors for automatic probes. The new build decodes the four terrain layer textures and generates color mip chains on the lighting worker. Live ray hits use the terrain's inverse transform and full-resolution painted weights. The solver interpolates between adjacent bilinear texture samples at the estimated mip level, applies the material height rule to the filtered samples and blends the four layer colors. Texture variation uses the same patch offsets as the material shader.

The perspective footprint estimates metres per pixel from distance to the probe camera, vertical field of view and render height. It adjusts for surface angle up to a factor of four. Orthographic cameras use view height divided by render height. Scale and layer repeat size convert metres to texels. This estimate does not reproduce screen-space anisotropic filtering. The offline baker still uses mip zero.

Live probes reuse a camera position until movement reaches half a probe spacing or one metre, whichever is larger. The periodic state check can delay updates. Projection changes request a refresh through the same asynchronous queue. The earlier probe stays visible until the new job completes. Disk-backed volumes retain their own cache keys.

## D3D12 timing

NVIDIA GeForce RTX 3050 OEM. Seven frozen regions, 4,302 objects and a moving camera on the Gustavia waterfront. The automatic lighting radius is 32 m. The route excludes gameplay, streaming transitions, physics and audio. Each timing run warms up for 240 frames at 1080p and 48 at each higher resolution, then requests 100 frames per resolution. Only distinct valid GPU timestamps enter the statistics. Unprofiled captures use five viewpoints. The slider shows frame 32.

Pooled samples from two runs per build in A–B–B–A order.

| Resolution | Before median / p95 (ms) | After median / p95 (ms) | Median change | Samples before / after |
|---|---:|---:|---:|---:|
| 1080p | 15.252 / 16.004 | 15.359 / 16.586 | +0.106 ms | 200 / 200 |
| 1440p | 18.602 / 19.504 | 18.626 / 19.463 | +0.024 ms | 198 / 199 |
| 4K | 27.457 / 29.303 | 27.526 / 29.890 | +0.070 ms | 198 / 200 |

[Matched frames](waterfront.png) show before above after. The [96x absolute difference](difference.png) isolates changes around the shaded porches and waterfront objects. It was amplified before downsampling and includes any run-to-run variation.

At frame 32 the mean absolute RGB differences were 0.1441, 0.1499 and 0.1554 on a 0–255 scale for 1080p, 1440p and 4K. Only 0.009%, 0.014% and 0.020% of pixels respectively changed by at least four levels on an RGB channel. The visual effect in the unamplified harbor shot is very small.

## Live probe refresh

[Solver log](probes.txt). This separate CPU diagnostic directly recomputes the natural volume at the waterfront with the same seven frozen regions, fixed camera and environment. The first call starts with an empty RoomFiles cache. Each row represents one complete solve on the new build. Timings exclude loading the scene and creating the environment. These are elapsed times for work normally dispatched to a worker, not a cost per rendered frame.

| Height | Cache | Solve ms | Coefficients changed from previous solve |
|---|---|---:|---:|
| 1080 | Empty | 2967.57 | First sample |
| 1080 | Warm | 841.55 | 0 |
| 1440 | Warm | 848.37 | 60,683 |
| 2160 | Warm | 838.55 | 61,000 |

Each solve produced 62,208 coefficients. The threshold is an absolute change above 0.000001. The four CPU image pyramids contain 89,478,480 bytes (85.33 MiB). This excludes other caches and GPU memory. Full live updates can lag camera motion. The renderer test uses ordinary asynchronous updates and does not force the worker to finish before each capture. There is no baseline CPU solve measurement. The GPU timings do not establish parity in CPU cost.

## Reproduction

Run each revision against the same baked copy. Use A for the old executable and B for the new one. Use the same matched folder and capture A first.

```
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders after2 100 B profile Maps228/Baked.level moving
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders matched 0 B plain Maps228/Baked.level moving
ForestGpuBench d3d12 Runtime/shaders Runtime/shaders probes 0 B plain Maps228/Baked.level probes
```
