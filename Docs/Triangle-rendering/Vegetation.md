# Nearby vegetation shading in Forest

29 December 2026 · [Forest GPU profile](Forest.md) · [Raw timings, comparisons and benchmark patch](Vegetation.zip)

The renderer now uses a smaller fragment shader for simple instanced meshes and grass in the Vulkan and OpenGL material pass. In Forest this includes the nearby tree and branch meshes, their transitions, grass and other compatible instances such as stones. The change leaves the assets, LODs, camera distances, impostors, plant count, depth prepass, shadow maps and post effects in place.

## Frame rate

At 1080p the material pass took 15.7% less GPU time on Vulkan and 10.5% less on OpenGL. Frame rate improved in both 1080p runs. At 1440p on Vulkan the two runs disagreed on frame rate despite a faster material pass.

The first table shows mean FPS on the moving camera route for paired blocks without observed interference. Each size used the same number of frames in both modes. The renderer used a hidden Win32 client and matching backbuffer with VSync off. These results exclude gameplay, editor UI and display scanout.

| Window | Vulkan before | After | Change | OpenGL before | After | Change |
|---|---:|---:|---:|---:|---:|---:|
| 640×360 | 360.9 | 371.8 | +3.0% | 281.6 | 284.0 | +0.8% |
| 1280×720 | 194.3 | 207.1 | +6.6% | 165.1 | 167.9 | +1.7% |
| 1920×1080 | 111.3 | 115.5 | +3.7% | 99.1 | 105.2 | +6.2% |
| 2560×1440 | 77.1 | 80.6 | +4.5% | 70.6 | 73.3 | +3.8% |
| 3840×2160 | 41.2 | 42.4 | +2.8% | 37.2 | 39.1 | +5.2% |

The first table uses 100 measured frames per block with GPU pass profiling off. It includes four pairs per size through 1080p and at 1440p on Vulkan, and two pairs at the other sizes. The percentages use unrounded timings. At 1080p, p95 frame time fell from 9.55 to 9.30 ms on Vulkan and 11.43 to 10.39 ms on OpenGL.

**Concurrent work mattered.** A separate GPU benchmark kept starting and stopping. I sampled its presence about once per second and checked the block progress during each run. I used complete pairs from intervals with no observed overlap. These are shared desktop measurements. At 360p Vulkan GPU time moved by just 0.034 ms, so the small-window FPS changes are inconclusive. The first Vulkan sweep even showed a 4.4% loss at 360p with nearly unchanged GPU time. A disrupted 4K Vulkan retry measured 27.4 → 26.1 FPS.

The archive contains the full runs, including disrupted blocks. The first table uses the second sweep (`clean`) through 1440p on Vulkan and through 1080p on OpenGL. For 4K on Vulkan the first two pairs finished before the other workload appeared. For the two largest OpenGL sizes the gap in the first sweep (`fps-gl`) covered rounds 2 and 3 at 1440p and rounds 0 and 1 at 4K. The separate `hi` runs were retries with additional interference. Use `python leaf/sweep.py` followed by `python leaf/table.py sweep` to recreate the first table from the archive.

### Repeat with all blocks included

I later repeated the sweep for three full pairs per size, 100 timed frames per block. The table below includes all frames in those runs (`idle`). No second benchmark was detected during these sweeps. Other system activity can still affect timings.

| Window | Vulkan before | After | Change | OpenGL before | After | Change |
|---|---:|---:|---:|---:|---:|---:|
| 640×360 | 252.8 | 265.4 | +5.0% | 224.0 | 232.4 | +3.7% |
| 1280×720 | 174.4 | 180.6 | +3.5% | 144.0 | 149.2 | +3.6% |
| 1920×1080 | 106.6 | 107.8 | +1.1% | 90.4 | 93.8 | +3.8% |
| 2560×1440 | 53.6 | 51.6 | -3.6% | 61.1 | 64.2 | +5.0% |
| 3840×2160 | 32.1 | 39.8 | +24.1% | 32.6 | 35.2 | +8.1% |

At 1440p on Vulkan the last pair dropped from about 70 FPS to 36.7 and 34.5 FPS respectively. At 4K the first baseline block ran at 23.6 FPS, then the next two at 36.9 and 41.3. That depressed the baseline and exaggerated the apparent gain. The cause of these stalls is unknown. Use the pass timings below to judge the amount of shading saved. All compared frames had matching draw, object, triangle and plant counters. Individual triangles inside the indirect plant draws are not included in the engine's triangle count.

The results isolate commit `5c3902b` against its previous material path at `b522028`. Later changes on main to impostors, object gathering and shadow updates are outside this comparison.

## What the shader saves

The old program handles many combinations of materials. Even when a mesh supplies only its color texture it can sample the white textures bound for occlusion, surface properties and emission. The new program uses the same white values directly. It also removes branches for triplanar projections, height and detail mapping, and the extra reflectance model for features such as clear coat. The shader still samples normals, including the default normal whose red and green channels are 128/255. Replacing it with a perfectly flat normal would change the lighting. Both paths use the same vertex shader, mip gradients, alpha transition pattern, root shading, weather, local lights and sun filtering.

[lighting.cpp](../../Runtime/src/lighting.cpp) checks the materials again each frame after the depth prepass. The small programs apply only with GPU plant candidates. Any incompatible non-impostor batch keeps the group on the original shader path. This includes cutouts, custom graphs, fur, extra maps and non-default surface layers. Switching the group together preserves the relative program order for equal-depth fragments. Single-object programs and impostors keep their own shaders. This conservative choice limits the savings in mixed scenes. See [lit.sh](../../Runtime/shaders/lit.sh) and the [shader builder](../../Runtime/shaders/compile.ps1).

## GPU pass timing and backend choice

With bgfx pass timers enabled in separate runs, OpenGL material time at 1080p went from 3.122 to 2.794 ms, down 10.5%. At 1440p it went from 5.053 to 4.461 ms, down 11.7%. The 1440p depth prepass stayed near 3.70 ms and sun shadows near 0.93 ms. These timings cover all material draws. They isolate the pass affected by the new shader and explain why the whole-frame speedup is smaller.

In the Vulkan repeat with pass timers on, material time fell from 2.851 to 2.403 ms at 1080p (15.7%) and from 4.810 to 4.131 ms at 1440p (14.1%). The corresponding whole-frame rates were 104.4 → 107.3 and 69.1 → 72.0 FPS. This is stronger evidence for a reduction in shading work than the variable wall-clock results at 1440p and 4K.

Direct3D keeps its original programs. In the Direct3D 11 repeat the proposed shader gave 230.5 → 231.8 FPS at 720p, 143.9 → 142.4 at 1080p and 94.5 → 94.0 at 1440p. Material time at 1080p increased from 2.073 to 2.117 ms. Earlier trials of compiler flags, alternate interpolator layouts and simpler shading also showed no reliable Direct3D benefit. No Direct3D improvement is claimed. None of these backend choices have been tested on another GPU family. The extra programs add about 607 kB of shader binaries across OpenGL and Vulkan. Cold driver compilation was outside the timed blocks.

## Image checks

The comparison covers 210 matched camera and size combinations across Vulkan and OpenGL. For each pose I drew the original, the candidate and the original again with a fixed plant list in one renderer. I compared the final RGBA8 target, every D32F depth value and the 3072×1024 sun atlas. The two controls agreed throughout. All depth and shadow values matched the candidate.

| Backend | Compared pixels | Changed color bytes | Largest channel difference | Lowest frame PSNR |
|---|---:|---:|---:|---:|
| Vulkan | 319,334,400 | 202 | 4 / 255 | 97.2 dB |
| OpenGL | 319,334,400 | 645 | 18 / 255 | 89.9 dB |

The result is visually unchanged in the inspected pairs, with small numerical differences. PSNR uses the squared error of the final readback divided by three times the pixel count and a peak of 255. In the largest outlier, OpenGL at 2560×1440 in the canopy at step 4, only ten pixels changed. One changed from RGB (49, 48, 36) to (67, 65, 46). Each of the other nine changed by at most three levels per channel. I repeated that capture and checked the same area at native resolution. The archive includes this crop and paired overview images. OpenGL readbacks have the origin at the bottom left. These samples cannot guarantee identical output on every driver, pose or material.

## Reproduction

Use a disposable checkout of `5c3902b`, a Windows x64 Release build, the checked-in shader binaries and the original Forest.level. The measurement machine used an RTX 3050 OEM and Core i5-13400F. The benchmark loads the original and new programs together. Mode 0 bypasses the new choice, mode 1 uses the production condition. The small amount of startup work for the extra programs falls outside these warm-frame measurements.

Unzip Vegetation.zip at the checkout root and run `git apply paired.patch` there. Build the TriangleBench target. In the following commands replace the executable path with the build output as needed. Repeat for `gl` in place of `vk`.

```powershell
$bench = "build/engine/Runtime/TriangleBench.exe"
& $bench vk Runtime near leaf/idle-vk.csv 100 3 01 640 1280 1920 2560 3840
& $bench vk Runtime close leaf/idleprofile-vk.csv 85 2 01 1920 2560
foreach ($scene in 'actual','near','canopy') {
    & $bench vk Runtime $scene "leaf/images-final-vk-$scene.csv" 0 7 01 640 1280 1920 2560 3840
}
python leaf/summary.py idle-vk idle-gl idleprofile-vk idleprofile-gl
python leaf/validate.py idle-vk idle-gl
python leaf/check.py 'images-final-*'
```

The timing runs recompute the plant lists and shadows. After the initial warmup each block starts with 32 additional frames, then replays the same moving camera. Each round reverses which mode goes first. FPS is the measured frame count divided by total wall time. GPU view timings are captured separately and grouped by GPU frame, view and type. Readback frames are never timed.

For frame index i, the near route moves the eye to (8 sin(0.037i), 2, −35 + 18 cos(0.037i)) and looks toward (0, 6, 0). The additional image checks use the earlier overview at 7 m and a close view through the leaves. Seven poses per route use i = 0, 19, …, 114. The normal runtime plant limit and default post settings apply. The test checks the actual window and framebuffer size and rejects loading or dropped draws.

The archive labels the two-round OpenGL profile `passes-gl`. The analysis scripts use NumPy. The optional pixel inspection script also uses Pillow. To reproduce the peak crop, change the PNG condition in the probe to `w==2560 && k==4` and capture the OpenGL canopy path. Crop 512×384 pixels from (1019, 775) in the saved image.

In a separate checkout, `control.patch` replaces `paired.patch` for two controls. The `guard` route adds a clear coat of 0.33 to the trees in memory. All ten Vulkan comparisons at 720p and 1080p matched exactly on the general shader. The second control allows Direct3D to load the two temporary plant shaders. Compile both with the other fragment shaders using the dxbc profile in `compile.ps1` after removing its plant exclusion in the disposable checkout only. Run `close` with 90 frames, 2 rounds, modes 01 and widths 1280, 1920, 2560.

The uninstrumented build passed all ten CTest cases matching `^(detail-.+|forest-.+|gpu-.+)$` and the additional Direct3D 12 Forest run. Rebuilding the new shaders reproduced all four binaries. For the existing general lighting and terrain shaders the local compiler produced identical outputs from the old and new sources. Some of these local builds already differed from the repository binaries before the change. The existing binaries were left in place.
