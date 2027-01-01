# Saint-Barthélemy • Harbor GPU comparison

[Compare the screenshots](index.html) · [Raw frame samples](frames.csv) · [Profiler log](passes.txt) · [Pixel checks](pixels.txt)

Depth time fell by 15.1% at 1080p, 12.8% at 1440p and 2.7% at 4K. Metallic roughness remains the most expensive pass. Its 0.014–0.027 ms change is smaller than the variation between runs. Median frame time fell at each size, but 4K p95 rose from 30.99 to 33.71 ms. The measurements do not establish which individual change caused the frame savings.

| Resolution | Depth prepass ms | Metallic roughness ms | Frame ms | Time saved |
|---|---:|---:|---:|---:|
| 1080p | 2.993 → 2.542 | 13.295 → 13.268 | 23.251 → 22.681 | 2.46% |
| 1440p | 3.670 → 3.201 | 12.349 → 12.323 | 24.160 → 23.360 | 3.31% |
| 4K | 3.761 → 3.660 | 11.057 → 11.043 | 26.184 → 25.094 | 4.16% |

All pairs read before → after. Negative savings indicate a slower result. The frame timer includes work outside the two passes. Each pass has its own measurement window. Adding median pass times does not give the median frame time.

| Resolution | Unique GPU samples A / B | Frame p95 ms |
|---|---:|---:|
| 1080p | 352 / 347 | 28.589 → 27.845 |
| 1440p | 328 / 323 | 31.400 → 25.264 |
| 4K | 359 / 357 | 30.987 → 33.712 |

## What the camera shows

Saint-Barthélemy (game revision 67c104e), at the start near the waterfront. The camera looks from (178, 3.2, 60) toward (215, 3, 20) and moves 0.6 m to either side. The renderer loads the level and the seven sectors inside the spawn radius. The loaded flag hides the distant versions of those sectors. Together they contain 4,153 objects. The benchmark uses the level post settings, a 4,200 m far plane, fixed simulation time and an offscreen render target. It excludes the player controller, scripts, physics, HUD and live weather progression. The game files and exported player are unchanged.

The pictures differ slightly. At sample 32 the mean absolute RGB differences on a 0–255 scale were 0.00012, 0.00307 and 0.00025 from 1080p through 4K. Repeating the original shaders gave 0.00014, 0.00305 and 0.00029. The largest single channel change over all 15 pairs was 75. These captures show no obvious quality loss but do not establish pixel identity.

PNG files show camera sample 32 with display alpha set to opaque. The raw comparison includes alpha at samples 0, 32, 63, 94 and 126 for each resolution. Each line in pixels.txt gives the width and sample, number of different pixels, largest absolute channel difference in 8-bit values, draw count and triangle count. A second baseline run measures variation without shader changes.

## How it works

The depth prepass evaluates position with the same model and view-projection multiplication order as the material pass. For opaque instances it reuses the position shader with the same sway function. The lightweight programs omit material attributes and fragment shading. Skinned, cutout, fading and displaced surfaces keep their existing paths. Older shader folders use the original vertex and fragment pair.

In the mesh material shader, a draw flag from C++ marks the white occlusion and surface textures. With conventional UVs the shader can use their exact constant value. Triplanar materials retain the weighted texture sum. When all three emissive components are zero, the emission texture cannot contribute to lighting. The shader skips this lookup. No shadow taps, mip bias, rendering resolution, material features or meshes were removed.

C++ now computes the sea transform and quality vector once per view and uploads only the active light and room entries. With no local lights this avoids recording 96 four-float values per lit draw. This is a command-buffer saving. The driver may still upload a full constant buffer.

## Capture protocol

Windows Release build, GeForce RTX 3050 OEM, driver 610.60, Direct3D 11. A uses the 58d10a4 shader pack and original depth path. Its benchmark build adds sector loading and computes a fallback-map flag that the original shaders ignore. B uses the new shaders, position-only depth programs and smaller per-draw light uploads. The GPU measurements are D3D11 only.

Each block runs in a separate process. The two A blocks bracketed an initial shader experiment. The two final B blocks ran later. This order leaves some uncertainty due to changes in system load. For each run, warm up for 240 frames at 1080p and 48 frames at each subsequent size. Submit 180 frames per size with per-view GPU profiling enabled. Remove duplicate GPU frame numbers. The CPU draw and triangle counts in frames.csv can lead the GPU timestamp. Use pooled medians and sorted index floor(0.95 × sample count) for frame statistics. Pass results use the average of the two per-run medians. Each profiler line lists sample count, middle value and p95. The first line of each block identifies the variant. Windows scheduling and CPU submission gaps can affect elapsed GPU timestamps. These results describe this route and device only.

## Reproduce

Run from the engine root with the game in the adjacent Engine-My-Games folder. Use a configured Release build with test targets enabled. To make the A executable, create a separate source tree at 58d10a4 and copy the new Runtime/tests/forest_gpu.cpp into it. Apply [the baseline harness patch](baseline.patch) there with git apply. Configure the same Release options. Build ForestGpuBench there and set $baseline to its executable path. The current executable with the old shader pack isolates only the depth and shader differences.

~~~powershell
git archive -o build/old-town.zip 58d10a4 Runtime/shaders
Expand-Archive build/old-town.zip build/old-town -Force
cmake --build build/engine --config Release --target ForestGpuBench
$bench = "build/engine/Runtime/ForestGpuBench.exe"
$level = "../Engine-My-Games/Saint-Barthelemy/Levels/Saint-Barthelemy.level"
$old = "build/old-town/Runtime/shaders"
$baseline = "../Engine-baseline/build/engine/Runtime/ForestGpuBench.exe"
foreach ($run in "A1","A2","B1","B2") {
    $exe = if ($run.StartsWith("A")) { $baseline } else { $bench }
    & $exe d3d11 $old Runtime/shaders "build/town$run" 180 $run.Substring(0,1) profile $level
}
foreach ($version in "A","B") {
    $exe = if ($version -eq "A") { $baseline } else { $bench }
    & $exe d3d11 $old Runtime/shaders build/town-images 0 $version plain $level
}
New-Item -ItemType Directory -Force build/town-repeat
Copy-Item build/town-images/*.rgba build/town-repeat
& $baseline d3d11 $old $old build/town-repeat 0 B plain $level
~~~

## Renderer regression tests

Direct3D 11, Vulkan and Direct3D 12 passed under CTest. OpenGL exceeded the 60-second timeout. The same OpenGL test passed when run directly in 68.33 seconds.
