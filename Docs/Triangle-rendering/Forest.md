# Forest GPU profile and optimizations

28 December 2026 · [Triangle study](README.md) · [Raw measurements, comparison counts and reproduction tools](Forest.zip)

**At 1080p and above, the GPU spends most of its time drawing vegetation into the depth and material passes.** The most expensive individual pass on the tested route was the depth prepass. In it, the renderer samples distant tree images to find the real depth of each visible pixel. The two changes reduce those texture reads. They keep the same meshes, plant density, view distance, LODs, image resolution, lighting and post effects.

## FPS with GPU pass timers off

The original and optimized renderers ran in the same process, alternating which ran first. Each renderer had 32 warm frames per block and four blocks of 130 measured frames per size. The same 130-step camera sequence ran in each block. This test did not reuse plant lists or sun shadows. Lower p95 frame time is better.

| Window and backbuffer | Before FPS | After FPS | p95 frame time in ms |
|---|---:|---:|---:|
| 640×360 | 591.9 | 601.7 | 2.00 → 1.99 |
| 960×540 | 386.1 | 396.4 | 3.04 → 2.97 |
| 1280×720 | 286.9 | 295.1 | 3.92 → 3.82 |
| 1600×900 | 213.1 | 220.7 | 5.18 → 5.01 |
| 1920×1080 | 168.6 | 175.5 | 6.47 → 6.19 |
| 2560×1440 | 109.6 | 114.0 | 9.66 → 9.31 |
| 3840×2160 | 55.3 | 57.4 | 18.90 → 18.15 |

Mean frame time at 1080p fell from 5.93 to 5.70 ms. At 4K it fell from 18.09 to 17.42 ms. This leaves about 0.75 ms to reach an average of 60 FPS at 4K on this machine.

## Measured bottleneck

I measured the renderer on Windows x64, MSVC Release, D3D11, a Core i5-13400F and an RTX 3050 OEM. The main comparison uses the repository's `Runtime/assets/Forest.level` at `d87aa51` and the normal runtime plant limit. Each frame moves the eye sideways by up to 8 m from (0, 7, −13) while looking at (0, 3, 25). The far plane is 900 m. The window is hidden, the Win32 client and backbuffer match, and VSync is off. This measures rendering without gameplay, editor UI or display scanout.

GPU timestamps from bgfx grouped by pass, mean milliseconds before → after. Selection is the compute work submitted at the start of the first sun view. Sun includes draws for all three cascades. The remaining work includes SSAO, copies, water, bloom, tone mapping and FXAA.

| Resolution | Selection | Sun | Depth prepass | Material shading | Remaining passes | CPU submit |
|---|---:|---:|---:|---:|---:|---:|
| 720p | 0.27 → 0.27 | 0.70 → 0.70 | 1.02 → 0.94 | 0.88 → 0.86 | 0.45 → 0.44 | 1.37 → 1.49 |
| 1080p | 0.26 → 0.26 | 0.71 → 0.70 | 2.16 → 1.92 | 1.79 → 1.75 | 0.96 → 0.94 | 1.44 → 1.61 |
| 1440p | 0.25 → 0.26 | 0.72 → 0.73 | 3.44 → 3.17 | 2.93 → 2.98 | 1.63 → 1.58 | 1.42 → 1.57 |
| 2160p | 0.25 → 0.24 | 0.71 → 0.71 | 6.74 → 6.15 | 6.48 → 6.46 | 3.12 → 3.08 | 1.37 → 1.36 |

CPU and GPU overlap. The original CPU submit cost stayed near 1.4 ms as the original GPU frame rose from 3.49 to 17.41 ms. At 4K the two main passes accounted for about 76% of GPU frame time. At 360p, the earlier 10,000-plant profile measured 0.27 ms for selection, 0.59 ms for sun draws and only 0.27 ms for depth. Small windows have much less to gain from a pixel optimization.

**How I isolated vegetation.** In an earlier diagnostic build at `84130e5`, I skipped one class of draws at a time. At 4K the depth prepass went from 7.02 to 3.56 ms when I removed impostors and to 3.78 ms when I removed the other GPU-selected plant draws. Removing those plant meshes also reduced material shading from 6.66 to 3.26 ms. These experiments alter what is visible and how much other geometry draws. The differences overlap. The production renderer keeps every class of draw.

## Changes in the depth shader

The [impostor sampler](../../Runtime/shaders/impostor_sample.sh) projects a ray into either one or three atlas views. Each view starts with a coverage read. For coverage above 0.02 the shader can move the ray using baked depth. It then samples the corrected position. The [depth pass](../../Runtime/shaders/fs_farpass.sc) uses accumulated coverage and position. The color pass also needs surface data.

1. **Skip empty samples** (`4f61c0a`). If the first sample has zero coverage, the ray stays put. Reading coverage again at those coordinates adds zero to both coverage and weighted position. The shader skips this view and still evaluates the others. Partially covered texels keep their original treatment.
2. **Stop when the remaining views cannot reach the cutoff** (`0d833ca`). The RGBA8 atlas supplies coverage of at most 1. Each remaining view can add at most its blend weight. After the first and second views the shader checks this upper bound. It rejects a pixel only below 0.499 to leave room for rounding. The final acceptance threshold remains 0.5. Derivatives are evaluated before these branches.

Both changes are confined to `COVER_ONLY`. Only the compiled `fs_farpass.bin` changes for DXBC, GLSL and SPIR-V. Both D3D backends use DXBC. The color and shadow shaders are unchanged.

### Isolated results

These are paired FPS measurements with GPU pass timers enabled. Every cell compares two variants on the same camera path. Each pair has four rounds of 104 measured frames per variant and size. The order alternates each round. The three comparisons ran separately. Use the last column for the total effect.

| Window | Empty sample shortcut | Remaining coverage check, after first change | Original → both |
|---|---:|---:|---:|
| 1280×720 | 284.8 → 289.8 | 297.9 → 301.9 | 285.8 → 292.0 |
| 1920×1080 | 165.8 → 169.2 | 171.4 → 174.9 | 165.4 → 174.3 |
| 2560×1440 | 108.1 → 110.3 | 111.2 → 114.1 | 109.0 → 111.8 |
| 3840×2160 | 54.7 → 55.7 | 56.0 → 57.0 | 57.3 → 59.5 |

At 1080p the first change reduced the depth pass from 2.203 to 2.109 ms. The second reduced it from 2.066 to 1.982 ms in its own comparison. Across the four profiled sizes the combined result reduced mean depth time in each case. The material shader remains a major cost. One earlier run of the first change alone showed lower FPS at 360p, 720p and 900p despite lower depth time in two of those cases. System load and clocks varied. These are measurements on one machine.

The repeat of the second change measured 175.2 → 178.8 FPS at 1080p and 55.8 → 57.5 at 4K. At 1440p the depth pass fell by 0.14 ms but FPS was flat. The preliminary 360p block was unstable, with one optimized round at 391 FPS and another at 617. The small-window result is less certain than the pass savings at higher resolutions.

## Image checks

* **Same renderer, same plants.** The fixed probe alternates depth programs on the same renderer at a fixed pose. It verifies that the plant list was reused for each captured frame. With both programs warmed, the final shader matched the first baseline byte for byte for RGBA, full D32F depth and the 3072×1024 sun atlas across 49 D3D11 comparisons at seven sizes. D3D12, Vulkan and OpenGL matched exactly at 720p and 1080p across 14 comparisons each. The first change alone also passed. In one of its D3D11 frames, 51 color bytes differed from the first control but matched the repeat control.
* **Repeatability.** Each candidate capture sits between two original captures. With separate renderer instances, D3D12 had 16 color bytes of variation across three frames. Two original instances produced the same differences. One D3D11 4K comparison differed in 1,201 color bytes and 722 depth samples. Individual original frames also varied. The first D3D11 fixed test warmed only the original program and showed transient differences at small sizes. Repeating the test with 100 warm frames for each program resolved those differences. The specific cause is unconfirmed. The raw files include both sets of results.
* **Extra 4K checks.** Two more seven-pose D3D11 runs matched exactly. Reversing the paired probe to mode 30 exposed a warmup issue in that probe. Its initial `set(0)` warmed the second renderer twice and left the first cold. The cold run showed large differences even between repeated controls. Starting that reverse test at 360p moved the differences to the beginning of the sequence, and all 4K frames then matched. Mode 03, used for the main FPS comparison, warms both renderers. For mode 13 the ZIP also includes a repeat with a preliminary 360p block. Use the fixed renderer with equal warmup for quality decisions.
* **Additional checks.** Moving grass and a lower camera each passed 16 D3D11 comparisons against the bracketing controls. I inspected the Forest before and after images. The ZIP includes a sample pair. A float32 test with 8,388,608 blends, including 435,818 within 0.001 of the threshold, found no false rejections. Run `python forest/coverage.py` to repeat it.
* All 10 detail, Forest and rendering CTests passed, plus a separate D3D12 Forest test. Both commits' three shader binaries matched fresh compilations of their respective shader source. These checks cover sampled views on one GPU. They cannot establish identical output for every possible scene and driver.

## Other trials

* Packing depth and coverage into one atlas lookup reduced the initial 4K prepass from 6.92 to 6.45 ms together with the empty-sample shortcut. It changed color in all 18 comparisons. A 720p sample had a worst channel difference of 55/255. I discarded the packing change.
* Changing depth program order, reusing shadow vertex programs and testing a simpler lighting program for plain materials produced no consistent improvement. The next substantial target is the cost of nearby plant meshes in the material pass. The measurements do not separate shader arithmetic, texture traffic and geometry throughput within those draws.

## Reproduce the measurements

Extract the ZIP into a separate working directory. Run `python forest/summary.py "latest*" speed "images*"` with NumPy installed. Wall FPS is 1,000 divided by mean wall milliseconds around rendering and bgfx frame advancement. GPU queries are asynchronous. The summary keeps one timing per GPU frame number, view and work type within each size and arm. Only columns from active timers are meaningful. The inherited `frustum_ms` and `occlusion_ms` fields are placeholders.

Use disposable checkouts for the probes. The diagnostic `profile.patch` applies to `84130e5`. Apply each later patch separately to `d87aa51`. Build the Release `TriangleBench` target with the repository's Windows build environment. The paired probe uses two renderers and exposes depth and sun handles for comparison. The diagnostic probe permits draw removal. The fixed probe selects a different depth program on the same renderer. Use `hot.patch` for the D3D11 fixed check with matching warmup.

For the paired and fixed probes, copy each revision's compiled `Runtime/shaders` directory under `forest/base/shaders`, `forest/zero/shaders` and `forest/trial/shaders` respectively. Use the original build for 0, the first optimization for 1 and both changes for 3. Run from the directory containing `forest`. In the examples, replace `Runtime` with the checkout's Runtime path if needed.

```text
TriangleBench d3d11 Runtime all forest/skip.csv 60 2 012345678 1920 3840
TriangleBench d3d11 Runtime all forest/latest03.csv 104 4 03 1280 1920 2560 3840
TriangleBench d3d11 Runtime actual forest/speed.csv 130 4 03 640 960 1280 1600 1920 2560 3840
TriangleBench d3d11 Runtime actual forest/images-d3d11-03.csv 0 7 03 640 960 1280 1600 1920 2560 3840
```

In the first command only, 0 draws everything, 1 omits impostors and 2 omits GPU-selected plant meshes. The additional diagnostic modes are defined in the patch. In later timing commands, change 03 to 01 or 13 to isolate a step. Zero measured frames selects image comparisons. The other APIs are `d3d12`, `gl` and `vk`. The controls use 720p and 1080p on those APIs. The earlier `baseline` and `paired` files predate the change to the fading path on main. The `latest` series supersedes them. All tools operate on separate build copies. Production assets stayed unchanged.
