# Triangle rendering implementation and measurements

28 December 2026 · [Original study](README.md) · [Trial data and isolated probes](Trials.zip)

## What changes in a normal build

**Moving cameras** benefit from a smaller CPU loop in `Lighting::Data::pickOnCard` (14c3b0b). Each plant part keeps only squares containing that kind within its possible range. Each retained distance interval refers back to the same square and count. The old placeholder for an empty square could never overlap a positive distance interval. Square order, range endpoints, selection shaders, seeds, list allocation and the CPU fallback stay the same. This saves CPU time. In the 720p GPU-bound Forest it did not raise frame rate.

**Fixed cameras** can opt into two independent savings. Neither is enabled globally. Use them on a single persistent `Lighting` instance and call `cut()` on renderer reset or camera cut. Disable them when profiling the baseline.

```cpp
light.reusePlants(true); // 1fe6ad2
light.reuseSun(true);    // 09c1ce2
```

- Plant reuse compares the ordered shader constants, root handles and upload generation, dispatch sizes, list identities, room assignments, ranges and offsets. These include the computed camera, receiver, terrain, limit, LOD, fade, wind strength and active-square inputs. A hit keeps the GPU counts, instances and indirect arguments. It still gathers and builds CPU jobs.
- Sun reuse compares the atlas, cascade transforms, terrain ranges, bounds, poses, ordered opaque caster batches, grass, pushes, animation clock and the plant comparison. It skips both depth clear and draws on a hit. Plant compute still runs if its switch is off. Partial direct instance uploads prevent reuse. A change to the clock alone invalidates the sun, even for an otherwise static scene. This limits the usefulness in normal play.
- These checks compare bytes and lengths. There is no hash collision allowance. Unsupported casters, cutouts, custom depth programs, skins, glass, monitors and other views conservatively prevent or invalidate sun reuse. Camera switches, reload, preparation, resize and cuts invalidate retained work. No second atlas or extra persistent GPU buffers are allocated. CPU storage scales with the compared inputs.
- Keep the switches off in general gameplay pending Player and Studio hit-rate traces. A stationary benchmark is an upper bound. Real wind, scrolling and camera changes can consume validation time with zero hits. Changing clock or pushes can preserve the plant selection while invalidating the shadow. The on-demand sample exposes both hits and the time spent comparing inputs.

## Performance

Release MSVC/Ninja, isolated checkout of eecc634, Windows, RTX 3050 OEM 8 GB. Hidden bgfx test window, Forest.level at 1280 × 720, fixed camera or horizontal camera motion, antialiasing and SSAO on, default detail, no VSync or adaptive scale. The table uses D3D11. Each cell gives the mean of eight run medians in milliseconds, baseline → trial. The order alternates within pairs. Each arm warms for 60 frames after the initial load and 80-frame warmup, then measures 600 frames. GPU timings are asynchronous and deduplicated by GPU frame number within each arm. Wall covers render through bgfx frame return, excluding CSV output. Submit covers the CPU render call including gather. These intervals overlap.

| Change and scene | CPU submit | GPU | Wall | Paired 95% interval, ms saved |
|---|---:|---:|---:|---:|
| Plant reuse, fixed 390 | 1.644 → 1.712 | 2.796 → 2.520 | 2.825 → 2.562 | GPU 0.166 to 0.384 |
| Plant reuse, fixed 10,000 | 1.537 → 1.550 | 3.822 → 3.712 | 3.829 → 3.721 | GPU −0.165 to 0.402 |
| Sun reuse, fixed 10,000 | 1.768 → 1.711 | 3.715 → 3.006 | 3.743 → 3.078 | GPU 0.700 to 0.721 |
| Both, fixed 390 | 1.485 → 1.444 | 2.709 → 2.152 | 2.715 → 2.158 | GPU 0.542 to 0.567 |
| Both, fixed 10,000 | 1.510 → 1.454 | 3.691 → 2.730 | 3.709 → 2.741 | GPU 0.952 to 0.969 |
| Sparse squares, moving 390 | 1.427 → 1.275 | 2.783 → 2.788 | 2.778 → 2.786 | CPU 0.140 to 0.164 |
| Sparse squares, moving 10,000 | 1.454 → 1.291 | 3.771 → 3.786 | 3.766 → 3.790 | CPU 0.152 to 0.173 |
| Sparse squares, CPU-limited 390 | 1.019 → 0.897 | 0.952 → 0.951 | 1.264 → 1.136 | Wall 0.119 to 0.138 |
| Indexed skin trial, moving 400 walkers | 4.626 → 4.638 | 5.154 → 5.498 | 7.927 → 7.987 | GPU −0.383 to −0.306 |

The CPU-limited control uses 640 × 360 without shadows, SSAO, bloom or FXAA **in both arms**. These settings are confined to the experiment. Sparse squares passed the 0.15 ms and 3% CPU criterion at 720p. The wall cost for moving 10,000 rose by 0.024 ms (interval 0.011 to 0.037), about 0.6%. At 390 the change was within noise. Prefer this optimization for CPU headroom. GPU-bound scenes still need a separate GPU optimization.

For both caches at 10,000, GPU p95/p99 fell from 5.291/5.479 to 4.340/4.511 ms. Validation in the diagnostic hit took 0.022 ms CPU. The D3D11 query dropped from 3,362,506 to 1,654,612 input primitives and from 241,280 to zero compute invocations. The enabled, warmed static paths are designed for a hit on every unchanged frame. Hits were checked outside timings. No play-session hit fraction was measured.

**Variance and cost.** The 390 plant-only result and the sun-only result had worse submit p95 (2.248 → 2.548 and 2.234 → 2.346 ms). Neither reproduced as a comparable slowdown with both switches and 10,000. Background work, including some concurrent compilation, varied between runs. The plant-only 10,000 result was inconclusive. The two switches stay optional. Sparse squares improved submit p95 in both 720p runs. Detailed p50/p95/p99, GPU memory readings and all pairs are in Timing.csv. Memory fluctuated with other GPU activity. Reported present time was zero for this hidden target and gives no display-latency result. Cold first-frame observations are in the logs and include loading. They are unsuitable for attributing startup cost to these hot-loop changes. Intervals use 10,000 paired bootstrap resamples of runs with seed 42. The variant trials used isolated builds before splitting the two switches into separate API calls. Do not add savings from separate rows.

## What was rejected

| Trial | Evidence | Decision |
|---|---|---|
| CPU instead of GPU selection | At limits 0, 390, 1,999, 2,000, 5,000 and 10,000 the pooled moving wall medians in ms were 3.245 → 1.913, 2.877 → 2.520, 2.902 → 2.656, 2.915 → 2.681, 3.348 → 3.053 and 3.810 → 3.548. Two pairs of 100 frames. At every nonzero limit 1,181–1,691 pixels across nine frames changed, with a worst channel delta of 46. On the synthetic 12,083 trees and 82,526 bushes wall time rose from 2.92 to 3.64 ms. | Keep the current crossover. Zero alone matched. Defer a zero-only shortcut until testing first visibility and impostor baking on re-enable. |
| Packed roots by kind | Retained square and original index in one buffer with prefix offsets. At 10,000 compute invocations fell 241,280 → 17,216 but GPU median only moved 3.799 → 3.788 ms. Two paired process runs of 180 frames. Synthetic comparison changed 159 pixels over nine frames. | Reject. Synthetic GPU ordering and repeatability need more study. |
| Impostor rejection | In the single-view branch only, return if the first alpha is at or below 0.02. It cannot trigger depth displacement or reach the 0.5 coverage cutoff. No change to derivatives or multi-view accumulation. Recompiled DXBC, GLSL and SPIR-V. Only fs_farpass, fs_impostor and fs_farlit binaries changed. Two paired process runs of 200 moving frames, 3.809 → 3.812 ms GPU. | Exact sampled images on all four APIs but no gain. No shader changes or depth pyramid. |
| Indexed skin records | Used meshoptimizer multi-stream remapping of the full lit record, joint weights, joint IDs and morph offsets/counts, preserving order and LOD ranges. Bound the same index order for depth, color, motion and wireframe. One walker used 70,968 vs 241,824 uploaded bytes including indices. Crowd VS invocations fell 4,267,350 → 1,633,680 at unchanged primitive count. GPU p95 rose 6.239 → 6.566 ms. | Reject on measured time. The stress case repeats one pose. A new asset or hardware profile could yield another result. |

No new asset simplification, building occlusion or paid tool integration was justified by these captures. The report made those trials conditional on a different bottleneck.

## Quality and diagnostics

- `69d8c4e` adds an optional `GeometrySample*` at the end of `Lighting::render`. Use a sample per camera and associate it with the caller's frame. Existing `Stats` semantics are unchanged. Only the single-camera benchmark reads the dynamic count buffer, outside timing, and retains destination storage through completion. There is no readback or GPU wait in normal rendering.
- At 390 the CPU-selected and GPU-selected passes both summed to **1,914,375** triangles on all four APIs. D3D11 input assembly counted 1,914,391 or 1,914,397 depending on the frame. The 16–22 residual includes helper work outside the geometry counters and was not assigned per draw. At 10,000, color and depth each drew 778,146, the cascades drew 48,816, 264,586 and 1,394,492, and overlays drew 98,304. That is **3,362,490** against 3,362,506 input primitives. Of 38 GPU lists, 26 were nonempty. The capture found zero overflow.
- `candidates` counts plant-part visits in eligible squares before the limit. `selectedColor` counts submitted instances including transitions. The duplicate counter covers CPU choices. Exact rejected GPU roots and GPU transition duplicates cannot be separated from aggregate list counts. Subtracting these two counters would be misleading. The legacy color-only count was 254,490 at both limits. Aggregate equality is insufficient to certify equal pixels.
- Against the stock renderer the two fixed diagnostic images matched. With sampling toggled, mean CPU medians were 1.517 → 1.522 and 1.488 → 1.489 ms. At 390 the corresponding GPU medians were 2.842 → 2.895 ms, below the optimization threshold. Stock and new executables ran at different times. This checks overhead within the new build and does not isolate a zero-cost claim for disabled instrumentation.
- The accepted fixed tests compared all RGBA bytes at full resolution on the same API. A scratch variant also blitted and read the **3072 × 1024 D32F sun atlas and 1280 × 720 D32F scene depth**, checked both were nonuniform, and compared the first frame after each edit and its repeat to the uncached reference. The hit, cut, camera, sun, limit, clock, push, second view and terrain-transform cases matched on D3D11, D3D12, Vulkan and OpenGL. The clock and push retained plant lists but invalidated the atlas. The maintained `check` mode asserts the hits and checks RGBA. The separate depth probe is in the archive.
- Moving-square tests compared nine frames at camera steps 0, 19, …, 152 across both directions. Zero changed RGBA pixels on all four APIs at 10,000 and on D3D11 at 390. The small CPU-limited control also matched. The skin tests compared a posed walker, facial weights, wireframe, motion mode and the crowd. All matched on D3D11. These checks cover the sampled frames. Visual inspection included Forest and posed asset captures. Object IDs, independent human review, controlled power and a second GPU remain open. No fleet-wide performance claim is warranted.

## Final regression run

The Release sources matched 14c3b0b. All 12 selected CTest cases passed in 176.84 seconds. They included core and host, detail and Forest on D3D11, Vulkan and OpenGL, and RenderTests on all four APIs. An additional D3D12 Forest run and the cache `check` mode on all four APIs also passed. The full Studio UI, game export, device-loss recovery and long gameplay sessions were outside this run. Keep both switches opt-in until those tests and target-device benchmarks are complete.

## Repeat the checks

Build the optional `TriangleBench` target in a clean Windows Release tree. These examples assume the build directory is `out` and the working directory is the repository root. Choose a new writable prefix for each run. Each benchmark writes a CSV and two raw RGBA files. The check mode only tests correctness.

```powershell
cmake --build out --config Release --target TriangleBench
./out/Runtime/TriangleBench.exe d3d11 Runtime 390 0 0 smoke check
./out/Runtime/TriangleBench.exe d3d11 Runtime 10000 600 8 fixed both
./out/Runtime/TriangleBench.exe d3d11 Runtime 390 100 2 selector cpu move
```

With a multi-config generator include `Release` in the executable path. The other API arguments are `d3d12`, `vk`, `gl`. Modes are `off`, `sample`, `plants`, `sun`, `both`, `cpu`, `check`. The last optional argument enables motion. Benchmark timings exclude pipeline queries and image readback. The runner prints pass rows in color, depth, sun 0–2, lamps, overlays order.

For historical A/B experiments, use **disposable** copies of 09c1ce2. The archive's patches are alternatives. Apply one in each clean copy with `git apply`, except the shader variant which uses plain plus shade. The probes include rejected code and test-only switches. Do not apply them on main.

- `depth.patch` adds the two D32F readbacks to `check`. `abspan.patch` compares the original and compact square loops in one executable. Run with `off move`. `low.patch` repeats that comparison with the CPU-limited settings.
- `crowd.patch` uses the limit as the copy count. Use 400 and `walk move`, or 1 and `face move`, `wire move`, `motion move`. Trial toggles indexing on each skin upload.
- For `plain.patch` and `packed.patch`, put the original shader tree in `stockshaders` under the launch directory. Compile the packed shader in its own copy using `Runtime/shaders/compile.ps1` and put those outputs in `packshaders`. Compile the shader rejection variant separately and use `shadeshader`. With the two executables named plain.exe and packed.exe and a disposable project under src, use `python ab.py plain packed pack 10000 180 2` or `python ab.py plain:stock plain:shade shade 10000 200 2`. Limit 100000 selects the synthetic scene in these probes.
- `results.py` takes run prefixes and uses Python with NumPy. `summarize.py` produces the compact CSVs from local captures. The archive contains per-frame timing CSVs, run percentiles, diagnostic logs, hashes and deltas, omitting raw frame dumps. The independent process comparisons use the first timed arm of each executable. The in-process trials use both arms.
