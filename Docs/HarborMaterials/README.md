# Saint-Barthélemy • Material rendering

[Interactive comparison](index.html) · [D3D11 frames](frames.csv) · [Profiler](passes.txt) · [RGBA checks](pixels.txt) · [Document decisions](priorities.md)

## Direct3D 11

The metallic roughness pass used 27.0% less time at 1080p, 35.0% less at 1440p and 19.5% less at 4K. Its elapsed GPU timestamps include gaps while the CPU submits commands. Resolving shader handles once and rejecting covered rigid parts can reduce both the commands and the time the GPU waits for them. The test measures these changes together.

| Resolution | Depth prepass ms | Metallic roughness ms | GPU frame ms | Frame time saved |
|---|---:|---:|---:|---:|
| 1080p | 2.528 → 2.523 | 12.029 → 8.780 | 21.534 → 18.113 | 15.89% |
| 1440p | 3.198 → 3.178 | 12.372 → 8.036 | 23.243 → 18.781 | 19.20% |
| 4K | 3.530 → 3.536 | 10.823 → 8.708 | 24.538 → 22.611 | 7.85% |

| Resolution | Valid frames A / B | GPU p95 ms |
|---|---:|---:|
| 1080p | 300 / 300 | 23.205 → 19.791 |
| 1440p | 268 / 267 | 25.208 → 20.868 |
| 4K | 300 / 298 | 26.158 → 24.405 |

The two optimized runs were faster than both baseline runs at every size. The depth pass stayed close to its original duration. Use the GPU time for comparison. Its reciprocal does not predict gameplay FPS.

## Why the material pass changed

The label covers forward shading for ordinary opaque surfaces, including walls, terrain, foliage and wood. AQUA used to search its string-keyed uniform map for each texture and parameter on each draw. The renderer now resolves those handles once at creation. Uniform values and texture contents still change with each draw. The map retains ownership and the cache has the same lifetime as the renderer.

The existing software occlusion grid used to skip tests for small rigid parts. When a grid is already available, AQUA now also tests smaller rigid meshes without animation, a custom surface, an open fade or a detail transition. This only affects camera visibility. It keeps existing shadow caster selection, the threshold for constructing the grid and the original draw order. This matters for Saint-Barthélemy because one hidden architectural detail can cost an entire draw. Shaders and art assets are unchanged.

| Sample 32 | Draws before → after | Submitted triangles before → after |
|---|---:|---:|
| 1080p | 3,428 → 3,320 | 908,088 → 900,343 |
| 1440p | 3,439 → 3,329 | 907,270 → 899,055 |
| 4K | 3,443 → 3,329 | 981,791 → 973,512 |

## Image checks

The images look alike but differ numerically. At sample 32 the mean absolute RGB error was 0.00023, 0.00522 and 0.01077 on a 0–255 scale. Repeating the baseline alone gave 0.00250, 0.00307 and 0.01003. No resolution, quality or LOD settings changed.

At sample 32 the counts of pixels with any RGB channel differing by more than three were 39, 85 and 349 respectively. The original run compared with itself in another process gave 46, 49 and 309. Each PNG uses opaque display alpha. The 15 raw comparisons include alpha. Each row in pixels.txt contains width and camera sample, changed pixel count, maximum channel difference, draws and triangles. The after section compares A against B. The control section compares independent A runs. One 1080p sample had 557,556 changed pixels, well above the repeat at that point. Only sample 32 is exported to PNG. A further [raw RGB capture](additional-pixels.csv) from the rebuilt benchmark compared each optimized frame against the original baseline. The 1080p outlier dropped to 6,469 changed RGB pixels, 99 of them over three levels. Across the 15 repeat pairs, the largest mean absolute RGB error was 0.01817 of 255. This is a separate repeat, not a replacement for the first results.

## Direct3D 12 cross-check

One run per version with no pipeline cache, using the same geometry, camera and level. These are the middle samples from the profiler logs [before](A12.txt) and [after](B12.txt). The underlying data are available for [A](A12.csv) and [B](B12.csv).

| Resolution | Material ms | GPU frame ms | Wall ms per submission |
|---|---:|---:|---:|
| 1080p | 4.776 → 4.747 | 15.546 → 15.594 | 20.98 → 17.66 |
| 1440p | 6.501 → 6.794 | 19.001 → 19.216 | 22.13 → 19.85 |
| 4K | 10.726 → 10.728 | 27.214 → 27.274 | 27.46 → 27.60 |

D3D12 submitted faster at the lower sizes but showed no GPU frame gain. The 1440p material time increased by 0.293 ms. These measurements do not support forcing a backend change. The disk cache targets repeat pipeline creation and was tested separately.

## Test protocol

GeForce RTX 3050 OEM, driver 610.60, Windows Release, AQUA baseline f71d479. The benchmark loads the actual Saint-Barthélemy level and seven nearby sectors at the harbor. It suppresses their distant stand-ins and renders 4,153 objects in the loaded world. The camera moves sideways near (178, 3.2, 60), looking toward (215, 3, 20). Fixed simulation time, level post settings, native offscreen targets, and unchanged geometry and material inputs. This test excludes game scripts, active streaming, moving characters, weather progression, presentation and HUD.

Separate processes ran in A B B A order on D3D11. Each process warmed up for 240 frames at 1080p and 48 frames at each larger size, then submitted 150 frames per size with per-view profiling. Full-frame medians pool unique valid GPU timestamps by variant and resolution within blocks. The p95 is sorted index floor(0.95 × count). Pass numbers average the two run medians. A block log reports sample count, middle value and p95. Pass medians cannot be added to derive the frame median. In frames.csv, CPU draw counts may lead the GPU timestamp. Use pixels.txt for counts tied to a camera sample.

The timing builds preceded the separate D3D12 disk cache and additional console statistics. The benchmark now also prints CPU submission duration and a p99 column. These additions did not contribute to the gains in the tables. The screenshot process and the timing process are separate. No capture or file encoding occurs inside the timed frames.

## Reproduce

Build the ForestGpuBench target in separate Release trees at f71d479 and the current source. Copy the old executable to build/before.exe. Run from the engine root with the game in the adjacent Engine-My-Games folder. Both versions use the same shader files.

~~~powershell
$level = '../Engine-My-Games/Saint-Barthelemy/Levels/Saint-Barthelemy.level'
$old = 'build/before.exe'
$new = 'build/engine/Runtime/ForestGpuBench.exe'
foreach ($tag in 'A1','B1','B2','A2') {
    $v = $tag.Substring(0,1)
    $exe = if ($v -eq 'A') { $old } else { $new }
    & $exe d3d11 Runtime/shaders Runtime/shaders "build/measure/$tag" 150 $v profile $level
}
& $old d3d11 Runtime/shaders Runtime/shaders build/measure/compare 0 A plain $level
& $new d3d11 Runtime/shaders Runtime/shaders build/measure/compare 0 B plain $level
~~~

## Pipeline cache and regression checks

The Studio and Player Direct3D 12 callbacks use a versioned cache under %LOCALAPPDATA%/AQUA/D3D12/v1. A slot holds a single blob up to 1 MiB. A maximum of 512 live slots bounds storage. A colliding key, invalid length or checksum failure causes a miss. The driver validates the blob and bgfx retries creation without it on rejection. Writes use temporary files in the same folder. Other backends keep their previous callbacks.

In an isolated Forest D3D12 smoke test, the cold run created 77 entries totaling 6,316,758 bytes. The next run retained 54 unchanged file timestamps and still had 77 entries. Whole-process time was 4.79 s cold and 3.84 s warm. This is one pair and includes other caches. It is not a measurement of pipeline creation alone. Flipping one payload byte in the largest test entry caused a rewrite on the next successful run. No live user cache data was changed.

The RenderTests executable passed directly on D3D11, D3D12, Vulkan and OpenGL. The OpenGL suite took 82 seconds while the applications were building. The 60-second default CTest limit would not have been sufficient.
