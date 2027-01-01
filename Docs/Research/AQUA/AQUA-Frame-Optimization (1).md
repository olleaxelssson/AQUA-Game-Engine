# Frame-time optimization for AQUA
### Research report and implementation guide for `AQUA-Game-Engine` at `58d10a4`

**How to read this.** Part I is the research: how frame time is made up, how to measure it, and which techniques reduce it, with the evidence for each. Part II applies that to AQUA: what the repository's own measurements already show. Part III answers the question "should AQUA leave bgfx?". Part IV is a step-by-step tutorial with code. Part V ranks the experiments.

**What this report is based on, and what it is not.**
- I read the engine source (Runtime, host, shaders, CMake) and the measurement reports already in `Docs/` (GPU-Performance, Performance-start, Polygon-performance, ForestGPU, Triangle-rendering, Culling). All AQUA numbers below come from those reports: Windows, i5-13400F, RTX 3050 OEM, Direct3D 11, 1080p unless stated. **I did not run anything.** The sandbox is Linux and cannot build or run the Windows renderer.
- Code in Part IV uses real bgfx, Jolt and C++ APIs. Where it touches AQUA internals I have not read line by line (mostly inside `lighting.cpp`), it is marked **sketch** and must be adapted.
- Every proposed change comes with an acceptance test. No gain counts until it is measured on your machine.

---

## Summary: decisions

0. **Decision (January 2027): AQUA targets Direct3D 12 only.** Windows and Xbox both use D3D12. Vulkan, OpenGL and Direct3D 11 are being removed as shipping backends. Part VI covers what this changes, how to migrate without breaking the build, and what stays open (PS5/AGC). Where the rest of this report mentions other APIs, it is either historical measurement (the AQUA numbers were taken on D3D11) or general background.

1. **AQUA is GPU-bound and pixel-bound in its heavy scenes, and CPU-bound only in scenes with many separate objects.** Forest at 4K: depth prepass 4.0–4.8 ms plus metallic-roughness shading 9.6–10 ms, out of 18.5 ms. At 1080p the CPU needs 1.5 ms of a 6.4 ms frame. 25,600 boxes: GPU 1.7 ms, CPU 6.2–6.8 ms.
2. **The biggest GPU lever left is rendering fewer pixels: temporal upscaling.** Rendering at 67 % scale already measured −1.4 ms (−20 %) in Forest at 1080p, before the cost of the upscaling filter. At 4K the gain is larger, because the frame scales almost linearly with pixel count (5.9 → 9.1 → 18.5 ms for 1080p → 1440p → 4K). AQUA already has TAA ("Steady edges") and motion vectors. Turning it into a temporal upscaler (TAAU) is the fallback that runs everywhere. FSR (MIT) and DLSS come after that.
3. **The second GPU lever is not redoing work that hasn't changed.** Reusing unchanged sun shadow maps and plant lists saved 0.59–1.06 ms of GPU time with identical pixels, in a test that forced the reuse. Building this properly needs a reliable test for when the shadows really are unchanged.
4. **The biggest CPU lever is parallel submission.** AQUA records all draws on one thread. bgfx already supports several encoders recording on worker threads. This targets the many-objects case (dense city blocks, interiors) that the milestone levels will look like.
5. **For the milestone, pacing matters more than averages.** Region entry runs on the main thread (`Regions::update` → `d.enter`, then `Lighting::request`). On the first use of each shader and state combination, D3D12 and Vulkan must build a pipeline, and bgfx does that when the draw happens. Both cause single long frames. Budgeting the region work per frame and building shaders and pipelines ahead of time are what remove them.
6. **Leaving bgfx won't give meaningful frame-time gains by itself, but D3D12-only changes the long-term picture** (Part VI). In the short term: stay on bgfx, locked to its D3D12 backend. The original finding still holds for frame time: leaving bgfx won't give meaningful frame-time gains for today's content.** It would give access to features (bindless, async compute, explicit barriers, DXIL/SM6, a clean DLSS hook), and some of those features only pay off for content much larger than today's. Stay on bgfx, fix the two bgfx-specific weaknesses (single-threaded submission, DXBC shaders on the D3D12 path), and revisit the question when one of the triggers in Part III is hit.

---

# Part I: Research

## 1. Anatomy of a frame

A frame passes through three stages, and each runs on its own timeline:

```
 Game thread:      [input][sim/physics][anim][gather+cull][record draws] --> bgfx::frame()
 bgfx API thread:                                     [translate to D3D12 calls]      [Present]
 GPU:                                                                   [shadows][depth][opaque][post]
```

- **Frame N is recorded while frame N-1 is executing.** bgfx keeps a separate API (render) thread. AQUA calls `bgfx::renderFrame()` before `bgfx::init` in `Runtime/host/window.cpp`, so that thread is active. The frame time you see is roughly the **longest** of the three stages, not their sum, as long as the queues between them don't stall.
- **"Bound" means which stage is longest.** Optimizing a stage that isn't the longest changes nothing. Both the AQUA batching test (−37 % CPU submission, <1 % GPU) and the plant-selection work (big CPU gains, almost no change in a GPU-bound frame) showed this.
- **bgfx reports the stalls directly.** `bgfx::Stats::waitSubmit` is how long the game thread waited for the API thread. `waitRender` is how long the API thread waited for the game thread. A high `waitSubmit` means you are limited by the API thread or the GPU. A high `waitRender` means the game thread is the limit.

### 1.1 Averages hide hitches
A game that runs at 120 FPS on average but has one 50 ms frame every few seconds feels worse than a steady 60. Track:
- **The median (p50), p95 and p99 of frame time**, plus the **longest frame** on a fixed route.
- **Hitch count:** frames longer than twice the median. For the milestone, the acceptance test is *no hitch while crossing the region boundary*.
- **Frame pacing:** the interval between presents, not just GPU time. Use PresentMon: its `MsBetweenPresents` and `MsBetweenDisplayChange` columns show stutter that GPU timers miss.

### 1.2 Budgets
| Target | Frame | With a 10 % safety margin |
|---|---:|---:|
| 30 FPS (console cinematic) | 33.3 ms | 30.0 ms |
| 60 FPS | 16.7 ms | 15.0 ms |
| 120 FPS | 8.3 ms | 7.5 ms |

For a cinematic third-person game, 60 FPS on mid-range PC hardware is a realistic primary target. Set budgets **per system** (for example shadows ≤ 2 ms, post ≤ 1.5 ms, streaming ≤ 1 ms per frame on the main thread) and record them in the benchmark output, so that a regression shows which system caused it.

## 2. Measurement method

### 2.1 Finding the limit
1. **Resolution test.** Halve the pixel count (the render scale) with everything else fixed. If frame time drops roughly in proportion, the frame is limited by pixels. If it barely moves, the limit is the CPU or geometry.
2. **bgfx counters:** `waitSubmit`, `waitRender`, `cpuTimeFrame`, and `gpuTimeEnd − gpuTimeBegin`.
3. **Per-pass GPU time** with `BGFX_DEBUG_PROFILER`, which fills `Stats::viewStats`. AQUA already has this. Values lag by a frame or two and include profiling overhead. Don't add pass times together to reconstruct the frame.
4. **Hardware counters, for the dominant pass only:** PIX (D3D12), Nsight Graphics (NVIDIA), Radeon GPU Profiler (AMD) or RenderDoc (all APIs, for inspecting a frame rather than timing it). These tell you whether a pass is limited by ALU, texture, bandwidth or rasterization. **RenderDoc is not a timing tool.**
5. **CPU sampling:** Superluminal, VTune or the Visual Studio profiler, on a Release build *with symbols*. AQUA's Release build has no PDB files today (Performance-start report). Add `/Zi` with `/DEBUG /OPT:REF /OPT:ICF`, which keeps optimization unchanged.
6. **Tracy** is worth adding for timelines that span threads (game, jobs, API thread, GPU zones). It is BSD-3 licensed. AQUA's `ENGINE_PROFILE` scopes can forward to it.

### 2.2 Experiment design
The AQUA reports already use a good protocol. Keep it as the standard:
- **A fixed route or camera, a fixed seed and a fixed simulation step.** Warm-up frames first.
- **Alternating A/B blocks (ABBA),** repeated, comparing medians of the per-block medians.
- **An image check:** compare final pixels (PSNR, or an exact match) so a "speed-up" that changes the picture gets caught.
- **Record** GPU, driver, API, resolution, quality preset, VSync and commit in the CSV (the schema in `Docs/GPU-Performance/measurements.csv` has the right columns).

## 3. GPU techniques

For each technique: what it is, when it helps, the evidence, and whether it fits AQUA.

### 3.1 Render fewer pixels: dynamic resolution and temporal upscaling
- **What.** Render at a lower internal resolution, then reconstruct the output resolution using jittered history from previous frames (TAAU, FSR 2/3, DLSS, XeSS). Alternatively, adjust resolution on the fly to hold a frame-time target (dynamic resolution).
- **When it helps.** When the frame is limited by pixels: fill, shading, bandwidth. This is AQUA's main limit today.
- **Evidence.** AQUA measured −20 % at a 67 % render scale in Forest at 1080p, before filter cost. Frame time scales about linearly with pixel count from 1080p to 4K. Temporal upscalers typically cost a fraction of a millisecond to a few milliseconds, depending on output resolution and GPU. Measure that cost on your own hardware rather than trusting vendor numbers.
- **What it requires.** Sub-pixel projection jitter; **correct motion vectors for everything that moves** (skinned meshes, wind-swayed foliage, particles or a mask for them); depth; an exposure value; and ideally a "reactive" mask for transparency and particles. Post effects that depend on screen resolution (bloom, DOF, motion blur, grain, UI) must run *after* the upscale, at output resolution.
- **AQUA.** Has the pieces: "Steady edges" TAA, camera reprojection (`motion.sh`) and an object motion pass for moving and skinned meshes (`moving.sh`, `vs_movingskin.sc`). Missing: full-screen per-pixel velocity written for all geometry (today it is an extra pass drawn only for moving objects), motion vectors for foliage sway (unverified), the upscale itself, and a clean ordering of post effects around it.
- **Licences.** FSR 2/3: MIT (FidelityFX SDK), official backends are D3D12 and Vulkan, so D3D12-only is covered. DLSS through Streamline: NVIDIA's own licence terms. Read them before shipping. XeSS: Intel's licence. Your own TAAU has no licence question.

### 3.2 Overdraw, depth prepass and alpha testing
- **What.** Each pixel should run the expensive material shader about once. A depth prepass followed by an equal-depth test, drawing front to back, and conservative depth all push toward that.
- **Evidence in AQUA.**
  - Forest draws about 25 M pixels for a 2 M-pixel picture.
  - Keeping the prepass when AO is off: 121 → 158 FPS. Now in the engine.
  - Impostor depth rejection: disabling it raised pixel shader invocations from 12.6 to 18.4 M and GPU time from 3.79 to 5.65 ms.
- **Remaining levers.**
  - **Alpha-tested foliage** breaks early-Z in the prepass. Use cheaper alpha-only prepass shaders (only a texture fetch and `discard`). Use geometry that follows the opaque part of the leaf (tighter leaf cards), which cuts rasterized pixels that get discarded.
  - **Alpha to coverage** only applies with MSAA. It isn't relevant while AQUA uses TAA and FXAA.
  - **Early `discard`.** The Polygon report measured up to 0.7 ms from where the `discard` sits in the color pass.

### 3.3 Material and lighting cost
- **Forward vs clustered forward (Forward+).** AQUA shades in one forward pass. With many local lights, the per-pixel light loop becomes the cost. **Clustered light culling** (a 3D grid over the view frustum, built each frame, with a compute pass or on the CPU, each cluster holding a list of light indices) keeps per-pixel cost proportional to the lights that actually reach the pixel. It is needed when a level has dozens of lamps (cities, interiors at night). It is not needed for a small, well-lit level with a handful of lights.
- **Shader cost.** Cut register pressure and texture fetches. Pack material textures into channels (AQUA already has `channelpack.hpp`). Use half-precision where the backend supports it. Branch on uniforms rather than on per-pixel values.
- **Deferred or visibility buffer.** Their value is decoupling shading from geometry overdraw and handling many lights. AQUA's measured overdraw problem comes mostly from foliage, which deferred rendering doesn't fix: alpha testing still costs in the G-buffer pass. **Not recommended** without a new measurement that shows shading cost (not rasterization) dominating in opaque, non-foliage scenes.

### 3.4 Shadows
- **What costs.** Every shadow cascade and lamp map draws the geometry again. In Forest, reusing the shadow atlas removed 35–51 % of input-assembler primitives.
- **Techniques, roughly from cheapest to most complex:**
  1. **Caching static shadows.** Render static casters once into a cached map per cascade (or per lamp), then each frame copy it and draw only the *dynamic* casters on top. AQUA already detects changes for lamp shadows. The sun is rebuilt every frame.
  2. **Updating cascades at different rates.** Far cascades every second or fourth frame (a far-cascade-every-second-frame change is in, −3 %). Stagger which frames update which cascade so the cost is spread out.
  3. **Scrolling cascades.** Move cascade origins in whole-texel steps (which also stops shimmering) and redraw only the newly exposed strip. This is more complex.
  4. **Tighter bounds.** Fit cascades to the depth range actually visible (from the depth buffer) and cull casters that can't reach the visible receivers. AQUA partially does this.
  5. **Lower resolution and smaller filters for far cascades.** Contact shadows (which AQUA has) can cover the detail lost up close.
- **Measured opportunity in AQUA:** 0.59–1.06 ms at 720p from forced reuse, with identical pixels. This is the best ratio of gain to risk after upscaling.

### 3.5 Geometry: LOD, impostors, culling
- **LOD chains** (meshoptimizer, already in use), **impostors** (in use, with a 13×13 atlas) and **GPU-selected plants** (in use). These cut input-assembler primitives by 55 % and then a further 66 % in Forest.
- **CPU occlusion** (`occlusion.cpp`, 8×8-pixel coverage cells) is in use. In dense interiors it gave big wins (258.9 → 706.8 FPS behind a wall), and it didn't help in Forest.
- **GPU occlusion with a hierarchical depth buffer (Hi-Z, two-phase)** and **meshlet culling or mesh shaders:** the Polygon report measured a *perfect* occlusion test giving 0–3 % in its scenes. Do not build these until a dense city scene shows otherwise. This is the same rule you set for virtual geometry.
- **Small triangles** (smaller than a 2×2 pixel quad) waste rasterizer work. The LOD error threshold (1 px for Best) already limits this.

### 3.6 Post-processing and bandwidth
- **Fuse full-screen passes.** Each full-screen pass at 4K reads and writes about 33 MB per RGBA16F target. Combine passes that read the same inputs: tonemap, grain, vignette and chromatic aberration (AQUA's "fringe") in one pass; SSAO blur in the same compute pass as SSAO.
- **Smaller formats:** R11G11B10F for HDR color where alpha isn't needed, RG16F for velocity, R8 for AO. Half-resolution SSAO, fog and clouds with depth-aware upsampling.
- **Drop copies.** The "Scene copy" pass (0.1–0.2 ms) exists to feed effects that read scene color. Some can read the previous frame's color instead.
- **Evidence:** the individual post passes in the ForestGPU profile cost 0.02–0.5 ms each at 1080p. This is a steady source of small gains, but not the headline.

### 3.7 Scheduling features bgfx doesn't expose
- **Async compute** overlaps compute work (SSAO, light clustering, particle simulation, plant culling) with rasterization-heavy passes (shadows, depth). Typical gains are 5–15 % of GPU time, which depends heavily on the workload and needs explicit queues and synchronization. **bgfx has no async compute.**
- **Variable-rate shading (VRS)** shades less in low-detail, blurred or fast-moving regions. It needs D3D12 (Tier 1/2 VRS). **Not in bgfx.** Available once AQUA has native D3D12 (Part VI).
- **Bindless resources and GPU-driven rendering** (one indirect draw per material or shader, with instance data held in GPU buffers) mainly save CPU and API-thread cost. Gains appear with tens of thousands of objects. **Not in bgfx**, except limited indirect-draw support, which AQUA already uses for plants.

## 4. CPU techniques

### 4.1 Parallel command recording
A single thread that walks every visible object and calls `setTransform/setVertexBuffer/submit` scales with object count. bgfx supports up to `Init::limits.maxEncoders` encoders (default 8). Each worker takes one with `bgfx::begin(true)`, records draws into it, and calls `bgfx::end`. bgfx merges and sorts the encoders' draws by view and sort key, so the order in which threads finish doesn't matter. This directly targets AQUA's 25,600-box case (CPU 6.2–6.8 ms).

### 4.2 Data-oriented gather and culling
- Keep culling inputs in flat arrays (struct of arrays: centers, radii, flags). Cull several objects per SIMD instruction, or at least in a tight loop that never touches the scene-graph objects.
- Split the visible list by pass (camera, each cascade, each lamp) in *one* loop over objects, rather than one loop per pass.
- Keep per-instance transforms in persistent GPU buffers and upload only the objects that changed. This is the "later" item in the Polygon report, still not built.

### 4.3 The job system
`Jobs` today is a mutex-guarded `std::deque<std::function<void()>>` with 3 threads, where every submission returns a `std::future`. This fits loading files. For per-frame parallel loops, the overhead per task (a heap allocation for `std::function`, `packaged_task` and `shared_ptr`, plus contention on the one lock) starts to matter below about 50 µs per task. `inParts` already covers parallel loops. Improvements, in order:
1. **Two priorities:** frame work, which must finish this frame, and background work (streaming, baking). Streaming should never delay frame work.
2. **Enough threads:** hardware threads minus the game thread, minus the bgfx API thread, minus audio.
3. **Only if a profile shows the job system itself as overhead:** a task graph with work stealing, either your own or enkiTS (zlib licence).

### 4.4 Memory and allocation
The Performance-start report estimated allocations at 1–3 % of CPU time. **Leave them alone** unless a profile names them. One exception: frame-lifetime scratch allocation (a linear allocator that resets each frame) for the draw lists in 4.1, because recording on several threads multiplies the contention on the heap allocator.

### 4.5 Simulation
All 36 levels ran at ≤ 0.16 ms per simulation step. Crowds are the exception: 200 fighters cost 4.4 ms. The measured fix was to read each position once per step instead of recomputing it (about 14× faster), then a spatial grid (a further 1.5×). Jolt's job system should be given the same thread pool as the engine, rather than spawning its own threads, so the two don't compete for cores.

## 5. Hitches and frame pacing

These cause most of the stutter players notice, and they don't show up in averages.

### 5.1 Streaming work on the main thread
Loading the file on a job is not enough. What happens *after* the load on the main thread matters too:
- **Creating and adding physics bodies.** In Jolt, `BodyInterface::CreateBody` can run on workers. Prepare bodies in bulk with `AddBodiesPrepare` on a worker, then `AddBodiesFinalize` on the main thread, which is fast.
- **Creating GPU buffers and textures.** bgfx copies the data at creation and uploads on the API thread at the next `frame()`. Many megabytes in one frame means one slow frame. Limit uploads to a budget per frame (for example 8–16 MB).
- **Rebuilding render state for the whole level** when one region arrives (`Lighting::request`). Make the rebuild incremental: add only the new region's objects, lights and probes.
- **Component or script start-up,** sound banks and navmesh tiles: each should be split into slices that fit a per-frame time budget.

### 5.2 Building shaders and pipelines
On D3D12 (AQUA's only API from now on), every new combination of shader and render state requires a pipeline object (PSO), built by the driver compiler, which takes milliseconds. bgfx builds these lazily at the first draw and caches them. A cache on disk (D3D12 pipeline library, Vulkan pipeline cache) helps on later runs only. **Warm up:** at load time, draw each shader and state combination that a level will use once, off-screen. D3D11 hides most of this inside the driver.

### 5.3 Pacing and latency
- Limit the frame rate by *waiting before input sampling*, not after presenting.
- Use a waitable swap chain (DXGI `FRAME_LATENCY_WAITABLE_OBJECT`) or an equivalent, and keep at most 1–2 frames queued.
- Reflex (through Streamline) and AMD Anti-Lag do this for you on their hardware. They come later, behind the same interface as the upscaler.

---

# Part II: AQUA today

## 6. What the repository's measurements show
All numbers: RTX 3050 OEM, i5-13400F, D3D11, from the reports named. **They are historical: all of them must be measured again on D3D12** (step 3), because D3D12 moves work from the driver into bgfx or into AQUA, and the two don't perform the same.

| Scene | Limit | Numbers | Source |
|---|---|---|---|
| Forest, 1080p | GPU (pixels) | 5.9 ms GPU, 1.5 ms CPU submit. Depth prepass 1.22 ms, metallic-roughness 2.57 ms | ForestGPU, Performance-start |
| Forest, 4K | GPU (pixels) | 18.5 ms. Depth prepass 4.0–4.8 ms, material 9.6–10.0 ms | ForestGPU |
| 25,600 boxes | CPU (submission) | GPU 1.7 ms, CPU 6.2–6.8 ms | Polygon-performance |
| Wall and 2,880 spheres | Handled by occlusion | 258.9 → 706.8 FPS with occlusion | Culling |
| Simulation, 36 levels | Not a limit | ≤ 0.16 ms per step | Performance-start |
| Sun shadows and plant lists, forced reuse | Avoidable GPU work | −0.59 to −1.06 ms at 720p, identical pixels | Triangle-rendering |
| Render scale 67 % | Pixels | −1.4 ms (−20 %) in Forest, 1080p | Polygon-performance |

**Already done and measured:** LOD chains, impostors with depth rejection, GPU plant selection, CPU occlusion, the prepass kept when AO is off, reuse of batch memory, far shadows every second frame, FXAA early-out, conservative depth.

**Seen in the code that matters for performance:**
- **Single-threaded draw recording.** No `bgfx::Encoder` is used anywhere in `Runtime/`. Only `inParts` is used, and only for skinning poses.
- **The D3D12 path loads DXBC (SM5) shaders** (`compile.ps1`, as documented in the Triangle-rendering report). bgfx's D3D12 backend is designed around DXIL. DXBC on D3D12 misses SM6 features (wave intrinsics, 16-bit types) and is the less-tested route through bgfx. Treat D3D12 performance numbers as provisional until shaders are compiled to DXIL.
- **Motion vectors** are a separate overlay pass for moving and skinned objects. Everything else is reprojected from depth and the camera matrices. For an upscaler, one velocity target written by all geometry is more robust.
- **Regions:** loading happens on a job, entry on the main thread, and then a whole-level lighting request. See 5.1.
- **Skinned meshes:** both GPU skinning shaders and a CPU re-upload route (`updateMesh`) exist. Check which one characters use.

---

# Part III: Should AQUA leave bgfx?

## 7. What bgfx costs you
1. **An extra translation layer on the CPU.** Draws are recorded into bgfx command buffers, sorted, then translated on the API thread into native calls. This cost is real but runs on its own thread. Measure it: if `waitSubmit` is small, the API thread is not your limit.
2. **Missing modern features:** bindless resources, async compute, explicit barriers and resource aliasing in the render graph, VRS, mesh shaders, ray tracing, work graphs.
3. **Native interop** for DLSS, FSR 2/3 and Reflex needs native device, command list and resource handles, on the API thread, with the state bgfx expects restored afterwards. bgfx gives partial access (`bgfx::getInternalData()`, `bgfx::overrideInternal`). It works but is fragile, and has to be checked against every bgfx update.
4. **Its own shader language** (`.sc` with `shaderc`) rather than plain HLSL, and DXBC by default on D3D.
5. **Consoles:** the public bgfx has no console backends. They exist only under NDA, privately.

## 8. Options compared

| Option | Licence | Frame-time gain for AQUA's *current* scenes | What it unlocks | Cost to AQUA |
|---|---|---|---|---|
| **Stay on bgfx, with encoders and DXIL** | BSD-2 | CPU: large in object-heavy scenes (parallel recording). GPU: none directly | D3D12 with SM6. Under the D3D12-only decision: bgfx locked to D3D12, other backends removed | Small |
| **NVRHI** | MIT | GPU: none by itself. CPU: lower overhead per draw than bgfx's sort and translate, plus native multithreaded command lists | Bindless, explicit barriers, async compute queues, Streamline/DLSS with little friction, ray tracing. Only D3D11, D3D12 and Vulkan | **Very large:** rewrite about 770 bgfx call sites in `lighting.cpp` plus the rest, port every `.sc` shader to HLSL, rewrite the render graph execution, the editor viewport and ImGui rendering |
| **Diligent Engine** | Apache 2.0 | Similar to NVRHI | Similar, plus more backends (Metal, WebGPU) | Very large, as above |
| **The Forge** | Apache 2.0 | Similar | Backends for consoles exist for licensed developers. Strong GPU-driven samples | Very large, and its own framework conventions |
| **SDL3 GPU** | zlib | None. It is a simpler API than bgfx, not a faster one | D3D12, Vulkan and Metal through one API. Fewer features than NVRHI | Large |
| **Native D3D12** (the long-term target under the D3D12-only decision, see Part VI) | — | The highest ceiling: everything in 3.7 | Everything | Largest. You write and own the memory, barrier and descriptor code yourself. Not realistic for one person alongside gameplay |
| **Hybrid: bgfx plus native D3D12 passes** | — | What the native passes deliver | DLSS and FSR 3 now, async compute later | Medium. Interop is fragile, and only the D3D12 backend is supported |

## 9. Why switching would not speed up today's frames
- **Forest is limited by pixels.** Its cost is fragment shading and depth work. A different API layer runs the same shaders over the same pixels. What would help, upscaling and shadow reuse, works on bgfx.
- **The box scene is limited by the CPU.** Parallel recording in bgfx attacks that directly. If after that the **bgfx API thread** becomes the limit (high `waitSubmit` with a lightly loaded GPU), that is the first strong, measured reason to leave.
- **Features that don't pay off yet:** async compute (5–15 %, and only with enough compute work to overlap), bindless and GPU-driven rendering (at tens of thousands of distinct objects), mesh shaders and Hi-Z (measured 0–3 % here).

## 10. When to revisit (triggers)
Switch, most likely to NVRHI given your references, when **any** of these holds *after* the bgfx fixes in Part IV:
1. **The bgfx API thread is the limit** on a target scene: `waitSubmit` high, GPU idle time visible in PIX.
2. **DLSS, FSR 3 frame generation or Reflex** become required features, and interop through bgfx proves unreliable.
3. **A measured async compute or bindless experiment** (built in the hybrid mode) shows a gain of more than about 10 % on a target scene.
4. **A console deal** requires a backend you would have to write anyway.

**If you switch, do it in stages, behind a seam:**
1. Introduce a thin AQUA GPU interface (buffers, textures, pipelines, passes) that `lighting.cpp` uses instead of calling bgfx directly.
2. Implement it on bgfx first, and verify there is no change in pixels or timing.
3. Add the NVRHI implementation next to it, switch backends with a setting, and compare the same route on both.
4. The bgfx implementation stays until the NVRHI one passes every test.

---

# Part IV: Step-by-step implementation guide

Each step keeps the engine building and the existing test suite passing, and it ends with an **acceptance test**. Do the steps in order: later steps rely on the measurements from earlier ones.

## Step 1: Release builds with symbols
**Why:** sampling profilers can't name functions without PDB files.

In the top-level `CMakeLists.txt`, before `add_subdirectory(Runtime)`:
```cmake
if(MSVC)
    # Symbols for profilers. Optimization unchanged: /Zi does not affect codegen.
    add_compile_options("$<$<CONFIG:Release>:/Zi>")
    # /DEBUG turns off /OPT:REF and /OPT:ICF by default; turn them back on.
    add_link_options("$<$<CONFIG:Release>:/DEBUG;/OPT:REF;/OPT:ICF>")
endif()
```
**Acceptance:** `.pdb` files appear next to the executables. Superluminal or VS names the functions in `lighting.cpp`. The FPS on the Forest benchmark is unchanged, within noise.

## Step 2: A frame statistics recorder
**Why:** one CSV per run with the numbers from §2.1, every frame.

New file `Runtime/include/engine/framestats.hpp`:
```cpp
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace engine {
struct FrameSample {
    uint64_t frame = 0;
    double cpuMs = 0, gpuMs = 0, waitRenderMs = 0, waitSubmitMs = 0;
    double mainThreadStreamingMs = 0; // Filled by Regions, step 5.
    uint32_t draws = 0, computes = 0;
    int64_t gpuMemory = 0;
};
class FrameStats {
  public:
    void sample(uint64_t frame, double streamingMs = 0); // Once per frame, after bgfx::frame().
    void write(const std::filesystem::path& csv, const std::string& tag) const;
    struct Summary { double p50, p95, p99, worst; int hitches; }; // Hitch: > 2 x median.
    Summary summary() const;
  private:
    std::vector<FrameSample> samples;
};
}
```
`Runtime/src/framestats.cpp` (add it to the `EngineRuntime` sources):
```cpp
#include "engine/framestats.hpp"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <fstream>
namespace engine {
static double ms(int64_t ticks, int64_t freq) { return freq ? double(ticks) * 1000.0 / double(freq) : 0.0; }
void FrameStats::sample(uint64_t frame, double streamingMs) {
    const bgfx::Stats* s = bgfx::getStats();
    FrameSample f;
    f.frame = frame;
    f.cpuMs = ms(s->cpuTimeFrame, s->cpuTimerFreq);
    f.gpuMs = ms(s->gpuTimeEnd - s->gpuTimeBegin, s->gpuTimerFreq);
    f.waitRenderMs = ms(s->waitRender, s->cpuTimerFreq);
    f.waitSubmitMs = ms(s->waitSubmit, s->cpuTimerFreq);
    f.mainThreadStreamingMs = streamingMs;
    f.draws = s->numDraw, f.computes = s->numCompute, f.gpuMemory = s->gpuMemoryUsed;
    samples.push_back(f);
}
FrameStats::Summary FrameStats::summary() const {
    std::vector<double> t;
    for (auto& s : samples) t.push_back(s.cpuMs);
    if (t.empty()) return {};
    std::ranges::sort(t);
    auto at = [&](double q) { return t[std::min(t.size() - 1, size_t(q * double(t.size())))]; };
    const double p50 = at(0.5);
    const int hitches = int(std::ranges::count_if(t, [&](double v) { return v > 2 * p50; }));
    return {p50, at(0.95), at(0.99), t.back(), hitches};
}
void FrameStats::write(const std::filesystem::path& csv, const std::string& tag) const {
    std::ofstream o(csv);
    o << "tag,frame,cpu_ms,gpu_ms,wait_render_ms,wait_submit_ms,streaming_ms,draws,computes,gpu_mem\n";
    for (auto& s : samples)
        o << tag << ',' << s.frame << ',' << s.cpuMs << ',' << s.gpuMs << ',' << s.waitRenderMs << ','
          << s.waitSubmitMs << ',' << s.mainThreadStreamingMs << ',' << s.draws << ',' << s.computes << ',' << s.gpuMemory << '\n';
}
}
```
Notes:
- `cpuTimeFrame` is the interval between frames on the game thread, so it is the frame time the player sees (without display pacing). GPU times lag by a frame or two.
- Call `sample` in the Player loop and in the benchmark programs. Add a command-line switch to the Player (`--stats out.csv`) so exported builds can be measured.
- Run PresentMon next to it for presentation pacing.

**Acceptance:** a CSV is written. Its p50 matches the FPS shown in Studio. A unit test in `core.cpp` checks `summary()` on a synthetic series.

## Step 3: Baseline routes
Use three scripted camera routes that already fit the existing benchmark style (`DetailTests`, `ForestGpuBench`):
1. **Forest** (GPU and pixels), at 1080p and 1440p.
2. **Dense objects** (boxes, or a dense town block). This tests CPU submission.
3. **Region crossing:** walk from area A into area B of a `Regions` level at normal walking speed. This tests hitches.

Record p50/p95/p99, the longest frame and hitches for each, on D3D12. Also record D3D11 once, on the same commit, as the reference for the migration in Part VI. It is the backend with the most test history today. Save them in `Docs/Frame-baseline/`.
**Acceptance:** two runs on the same commit agree within 3 % at p50. Otherwise fix noise first: power plan, background apps, a fixed GPU clock if your tools allow it.

## Step 4: Classify each route
For each route, apply the resolution test (render scale 100 % vs 50 %) and read `waitSubmit`/`waitRender` from the CSV. Write the verdict per route: *pixels*, *geometry*, *game thread* or *API thread*. **Only the steps that match that verdict are worth doing.** Expected from the existing reports: Forest = pixels, boxes = game thread, region crossing = spikes on the game thread.

## Step 5: Remove the region-entry hitch (game thread, pacing)
**5a. Measure first.** Wrap the pieces in profiling scopes:
```cpp
// world.cpp, inside Regions::update, around the existing call
{
    ENGINE_PROFILE("Regions::enter");
    d.enter(r);
}
// and at the call site in the Player/Studio loop
{
    ENGINE_PROFILE("Lighting::request (region)");
    lighting.request(level, jobs);
}
```
Inside `enter`, add scopes around physics, components, sounds and GPU creation. The largest one decides which of 5b–5d comes first.

**5b. Physics bodies off the main thread** (Jolt API, real):
```cpp
// Worker job, at the end of load(file, at): create but do not add.
JPH::BodyInterface& bi = system.GetBodyInterface(); // The locking interface is safe from workers.
std::vector<JPH::BodyID> ids;
for (const auto& settings : regionBodySettings)
    if (JPH::Body* b = bi.CreateBody(settings)) ids.push_back(b->GetID());
JPH::BodyInterface::AddState state = bi.AddBodiesPrepare(ids.data(), int(ids.size())); // Builds broadphase nodes.
// Main thread, in enter(): fast.
bi.AddBodiesFinalize(ids.data(), int(ids.size()), state, JPH::EActivation::DontActivate);
```
If a region turns back before entry, call `AddBodiesAbort` and destroy the bodies.

**5c. Spread entry over frames with a time budget.** **Sketch**: adapt to the `Region` record in `world.cpp`:
```cpp
// A region enters in stages. Each update() call advances stages until the budget is spent.
enum class Stage : uint8_t { Loaded, Bodies, Objects, Components, Render, Done };
struct Entering { Region* r; Stage stage = Stage::Loaded; size_t cursor = 0; };

bool Regions::Data::advance(Entering& e, std::chrono::microseconds budget) {
    const auto until = std::chrono::steady_clock::now() + budget;
    auto left = [&] { return std::chrono::steady_clock::now() < until; };
    while (e.stage != Stage::Done && left()) {
        switch (e.stage) {
        case Stage::Bodies:     finalizeBodies(*e.r); e.stage = Stage::Objects; break;         // 5b
        case Stage::Objects:    e.cursor = addObjects(*e.r, e.cursor, 64);                     // 64 per slice
                                if (e.cursor == e.r->objectCount()) e.stage = Stage::Components, e.cursor = 0; break;
        case Stage::Components: e.cursor = startComponents(*e.r, e.cursor, 32);
                                if (e.cursor == e.r->componentCount()) e.stage = Stage::Render, e.cursor = 0; break;
        case Stage::Render:     requestRegionRender(*e.r); e.stage = Stage::Done; break;        // 5d
        default:                e.stage = Stage::Bodies;
        }
    }
    return e.stage == Stage::Done;
}
```
- Start with a budget of 1–2 ms per frame, a parameter in the project settings.
- Keep the existing safety path, `late`: when the player is close enough to fall through the world, finish the region immediately. Count these in `waits()`.
- Start loading further away so the safety path never runs (the distance depends on walking and vehicle speed).
- **Hidden until complete:** objects added in slices must not be drawn or simulated until `Done`, otherwise a half-built region appears for a few frames.

**5d. Make `Lighting::request` incremental.** Today it is called when the level changes and re-prepares everything the level uses. Add a variant that only adds a set of objects (their meshes, batches, lights, shadow casters) and only marks the shadow and light data as dirty where they overlap the new region. **Sketch**:
```cpp
// studio.hpp, next to request():
// Adds objects that joined the level (a region). Their meshes must be in the cache or loading.
void add(const Level& level, std::span<const size_t> objects, Jobs& jobs);
void remove(const Level& level, std::span<const size_t> objects);
```
Mesh preparation should already be on jobs (`lighting.cpp` prepares meshes on jobs). What has to change is the *bookkeeping*, so that it is done only for the new objects.

**5e. Limit GPU uploads per frame.** Queue creation of vertex, index and texture buffers. Each frame, create buffers until a byte budget is used (start at 16 MB per frame). Record the bytes per frame in the stats CSV.

**Acceptance:** on the region-crossing route, no frame above 2× median, `waits()` = 0, and the same final state (poses, components) as before in the `TestRegions.ps1` checks.

## Step 6: Warm up shaders and pipelines (pacing, D3D12)
- **6a. Record every combination seen.** **Sketch:** in `Lighting`, at each `submit`, record the pair (program, render state) into a set. At the end of a play session, write the set to a file next to the level (`Level.pso`).
- **6b. Warm up at load time.** At level load, behind the loading screen, draw one degenerate triangle per recorded pair into a 1×1 off-screen framebuffer, using a view that is cleared and never shown. bgfx will build the pipeline at that first draw.
- **6c. Check by counting:** log the time of the first draw of each pair during play. After warm-up, there should be none during play.

**Acceptance:** on D3D12, the first run of the region-crossing route has the same hitch count as the second run.

## Step 7: Compile D3D12 shaders as DXIL
**Why:** bgfx's D3D12 backend is built around DXIL. DXBC works there but is the less-used route, and misses SM6.
- In `Runtime/shaders/compile.ps1`, add a D3D12 output: `shaderc ... --platform windows -p s_6_0` (the profile needs a `shaderc` built with DXC support; the bgfx.cmake of your pinned revision decides this, so check it first). Write it to `shaders/dxil/`.
- At load, choose the `dxil` folder when `bgfx::getRendererType() == bgfx::RendererType::Direct3D12`, and `dxbc` otherwise.

**Acceptance:** the `gpu-d3d12` test passes with pixels identical or within tolerance. Compare Forest and region-crossing on D3D12 before and after. Under the D3D12-only decision this step is **required**: DXIL becomes the only shader output (see Part VI, phase 1).

## Step 8: Parallel draw recording (CPU)
**Why:** the 25,600-box case spends 6.2–6.8 ms on the CPU, and the dense interiors of a cinematic game look more like this than like Forest.

**8a. Measure the split.** Put `ENGINE_PROFILE` scopes around gather, culling and *recording* (the loop that calls bgfx) in `Lighting::render`. Only the recording part benefits from encoders.

**8b. Raise the encoder limit** in the host's `bgfx::Init`:
```cpp
bgfx::Init init;
// ...existing setup...
init.limits.maxEncoders = 8; // Default 8; raise if more workers record.
```

**8c. Record in parallel.** The pattern is real bgfx API. The surrounding structure is a **sketch**:
```cpp
struct DrawItem { // Flat, prepared during gather. No pointers into the scene graph.
    float model[16];
    bgfx::VertexBufferHandle vb; bgfx::IndexBufferHandle ib;
    bgfx::ProgramHandle program; uint64_t state;
    uint16_t material;           // Index into per-material uniforms/textures.
    bgfx::ViewId view;
    uint32_t depth;              // For bgfx's sort: front-to-back in opaque views.
};

void recordParallel(std::span<const DrawItem> items, const Materials& mats) {
    inParts(items.size(), [&](size_t from, size_t to) {
        bgfx::Encoder* enc = bgfx::begin(true); // true: this is not the thread that called bgfx::init.
        if (!enc) { /* maxEncoders reached: fall back to the main thread for this range */ return; }
        for (size_t i = from; i < to; ++i) {
            const DrawItem& d = items[i];
            enc->setTransform(d.model);
            enc->setVertexBuffer(0, d.vb);
            enc->setIndexBuffer(d.ib);
            mats.bind(*enc, d.material); // setTexture/setUniform on the encoder, NOT bgfx::setTexture.
            enc->setState(d.state);
            enc->submit(d.view, d.program, d.depth);
        }
        bgfx::end(enc);
    });
}
```
Rules that keep this correct:
- **Every call goes through `enc->`**, never the global `bgfx::set*`: the global versions use the main thread's encoder.
- **Create resources** (`createVertexBuffer`, `createUniform`) on the main thread, before recording. Only use them inside the encoder.
- **Transient buffers** (`allocTransientVertexBuffer`) are thread-safe in bgfx. Still, allocate them in one block before the parallel loop when that's easy.
- **Keep the sort key deterministic** (the `depth` argument and view modes), so the output does not depend on which thread finishes first.
- **`inParts` should split into chunks of a few hundred draws at least;** smaller chunks cost more than they save.
- **Stats:** check that `Stats` counters still add up. Each encoder contributes.

**Acceptance:** identical images on the box and Forest routes, and box-route CPU time down by the amount 8a predicted. The Polygon report's estimate for a parallel object loop was about −1.5 ms.

## Step 9: Persistent instance data (CPU, later)
Once 8 is in, the next CPU cost is uploading transforms for objects that didn't move. Keep per-object transforms in a GPU buffer (`createDynamicVertexBuffer` with `BGFX_BUFFER_COMPUTE_READ`, read in the vertex shader by instance ID), update only the ranges that changed, and draw same-mesh objects as instances. AQUA already does this for plants (`cs_plants.sc`), so reuse that layout.
**Acceptance:** box route CPU time drops further when nothing moves. Identical images.

## Step 10: Cache sun shadows (GPU)
**Why:** 0.59–1.06 ms measured, identical pixels. This is the best GPU step that doesn't change the picture.

Design:
1. **Split casters** into static (no body, or a body that is asleep) and dynamic (characters, moving props, foliage that sways in the shadow pass).
2. **Per cascade, keep a static depth map** rendered with static casters only. Also store the light-space matrix it was rendered with.
3. **Each frame, per cascade:**
   - If the cascade's matrix (snapped to texel increments) is unchanged, the sun direction is unchanged, and no static caster in its volume changed, **copy** the static map into the live map (`bgfx::blit`). Otherwise re-render it.
   - Draw the dynamic casters on top of the live map.
4. **Invalidation** comes from a per-cascade dirty flag, set by: the sun moving (time of day, beyond a threshold), a static object being added or removed inside the cascade's volume (region streaming), or the cascade's snapped origin changing.
5. **Snap cascade origins to texel increments.** This is required, otherwise the matrix changes every frame when the camera moves. It also removes shimmering.

The near cascade moves with the player, so its static map will be re-rendered often while walking. The far cascades stay valid much longer. Combine this with updating far cascades at different rates (already partly in) and stagger them.

**Acceptance:** identical pixels against the uncached version on a standing-still route and a walking route (with a tolerance where time of day changes). GPU time for the sun cascades in `viewStats` falls by at least half while standing. Forest GPU p50 improves.

## Step 11: Velocity for all geometry (prerequisite for upscaling)
1. **Add an RG16F velocity target** to the main geometry pass (MRT next to color), or to the depth prepass, which is cheaper because every opaque object is drawn there anyway.
2. **Each vertex shader outputs its current and previous clip-space position.** Static objects: previous = current position × previous view-projection. Moving objects: previous model matrix (kept per object, one frame). Skinned: previous bone matrices (keep last frame's palette). Foliage: evaluate the wind function at the previous time too (`wind.sh`/`sway.sh` take time as input, so call them twice).
3. **Remove the jitter from velocity:** use the *unjittered* matrices for both positions, so the upscaler receives motion only.
4. **Keep the existing `moving` pass** until the new target is verified, then remove it.
5. **Debug view:** velocity as color. Static scene with a moving camera gives smooth gradients. A swaying tree must show motion in its leaves.

**Acceptance:** debug view correct for static geometry, a walking skinned character, swaying foliage and particles (which get a mask instead). Motion blur still looks the same when it reads the new target.

## Step 12: An upscaler interface, with TAAU as the first implementation
**12a. The interface** (engine-side, no bgfx types in public headers):
```cpp
// Runtime/include/engine/upscaler.hpp
#pragma once
#include <cstdint>
#include <memory>
namespace engine {
enum class UpscalerKind : uint8_t { Off, Taau, Fsr, Dlss };
enum class UpscaleQuality : uint8_t { Native, Quality, Balanced, Performance }; // About 1.0, 0.67, 0.58, 0.5 per axis.
struct UpscaleInputs {
    uint16_t color, depth, velocity, reactive; // Renderer texture handles (bgfx indexes today).
    uint32_t renderW, renderH, outputW, outputH;
    float jitterX, jitterY;   // In pixels, in [-0.5, 0.5].
    float exposure;
    float frameMs;
    bool reset;               // Camera cut, teleport, level load: drop history.
};
class Upscaler {
  public:
    virtual ~Upscaler() = default;
    virtual UpscalerKind kind() const = 0;
    virtual bool supported() const = 0;      // Hardware, backend and licence checks.
    virtual float scale(UpscaleQuality q) const = 0;
    virtual void resize(uint32_t outputW, uint32_t outputH, UpscaleQuality q) = 0;
    virtual uint16_t evaluate(const UpscaleInputs& in) = 0; // Returns the output texture.
};
std::unique_ptr<Upscaler> makeUpscaler(UpscalerKind preferred); // Falls back to Taau, then Off.
}
```
**12b. Jitter:** offset the projection matrix each frame by a Halton(2,3) sequence, in pixels of the *render* resolution:
```cpp
inline float halton(uint32_t i, uint32_t b) { float f = 1, r = 0; while (i) { f /= float(b); r += f * float(i % b); i /= b; } return r; }
// Sequence length: about 8 * (outputW / renderW)^2, at least 8.
void jitterProjection(float proj[16], uint32_t frame, uint32_t len, uint32_t renderW, uint32_t renderH, float& jx, float& jy) {
    const uint32_t k = frame % len + 1;
    jx = halton(k, 2) - 0.5f, jy = halton(k, 3) - 0.5f;
    proj[8] += 2.0f * jx / float(renderW);  // bx matrices: column 2, rows 0 and 1 (check with your mtxProj convention).
    proj[9] += 2.0f * jy / float(renderH);
}
```
Whether it's `proj[8]/[9]` or `[2]/[6]` depends on row or column storage. Verify with a test: a jitter of 0.5 must shift a vertex by exactly half a pixel.

**12c. TAAU:** extend the existing "Steady edges" shader. It already does TAA at render resolution. TAAU differs in four ways:
- **The history buffer** is at *output* resolution.
- **Sample the current frame** at render resolution with a filter centered on the jittered sample positions, for example a 3×3 Catmull-Rom or Blackman-Harris weighted by distance to the output pixel center. AQUA already uses Catmull-Rom (`ThirdParty/ShaderParts`).
- **Reproject history** with velocity (the dilated velocity of the nearest depth in 3×3) and clip it against the current neighbourhood's color box in YCoCg.
- **Blend** with a weight that rises when the current sample falls close to the output pixel center, and when there is less motion.

**12d. Post ordering:** everything up to and including the opaque and transparent scene at render resolution, then the upscale, then bloom, DOF, motion blur, tonemapping, grain, CAS sharpening (`fs_sharp.sc` exists) and UI at output resolution. Adjust the `FrameGraph` so resources before the upscale use `renderW/H` and after it `outputW/H`.

**12e. Dynamic resolution (optional, after 12c):** choose the render scale each frame from the GPU time of recent frames to hold a target. Change it in steps of at least 5 %, with hysteresis. The upscaler needs no reset for this.

**Acceptance:** at Quality (0.67), Forest at 1440p and 4K is faster by roughly the pixel ratio minus the TAAU cost. Image comparison on still frames: PSNR within an agreed threshold against native+TAA. A reviewed walking video shows no ghosting behind the character and no smearing on foliage.

## Step 13: FSR and DLSS behind the same interface (later)
- **FSR 2/3 (MIT):** the official backends need native D3D12 (fine under D3D12-only). Use `bgfx::getInternalData()->context` for the device. Getting native resource pointers for bgfx textures, running the FSR dispatch on the bgfx API thread, and restoring state are the hard parts. Check the exact mechanism against your pinned bgfx revision before committing to it.
- **DLSS through Streamline:** the same interop problem, plus Streamline's own licence terms and NVIDIA's requirements on the integration.
- **These are where the case for NVRHI becomes strongest (§10, trigger 2).** If the interop gets flaky, stop and reconsider the backend instead of fighting it.

## Step 14: Clustered lights (only if a level needs it)
Build it when a level has more than about 16–32 local lights visible at once and the material pass shows the light loop as the cost:
- A froxel grid, for example 16×9×24 with exponential depth slices.
- A compute pass, or the CPU for fewer than a few hundred lights, that assigns light indices to clusters.
- The material shader reads the cluster's light list instead of looping over all lights.

This is all possible in bgfx (compute and buffers are supported).

## Step 15: Regression protection
Add the three routes from step 3 as a benchmark target (`EXCLUDE_FROM_ALL`, like the existing benches). It runs on demand and compares against the last saved baseline, with a failure threshold on p95 and on the hitch count. Run it before every merge that touches rendering, streaming or physics.

---

# Part V: Experiments ranked

| # | Step | Limit it targets | Expected gain | Evidence | Size | Risk |
|---|---|---|---|---|---|---|
| 1 | Measurement (1–4) | All | None, but it makes everything else verifiable | — | Small | None |
| 2 | Region-entry budget (5) | Pacing | Removes the milestone hitch | Code reading. Needs 5a to confirm | Medium | Medium (ordering of state) |
| 3 | Shader and pipeline warm-up (6) | Pacing on D3D12 | Removes first-use hitches | Known API behaviour | Small | Low |
| 4 | Sun shadow cache (10) | GPU | 0.6–1.1 ms | Measured (forced reuse) | Medium | Medium (invalidation) |
| 5 | Velocity for all geometry (11) | Quality, prerequisite | None by itself | — | Medium | Low |
| 6 | TAAU and dynamic resolution (12) | GPU (pixels) | −20 % or more at 67 % scale, larger at 4K | Measured (render scale) | Large | Medium (image quality) |
| 7 | Parallel recording (8) | CPU | About −1.5 ms on dense scenes | Estimate from Polygon report | Medium | Medium (thread safety) |
| 8 | DXIL for D3D12 (7) | D3D12 correctness and performance | Unknown. Measure | — | Small | Low |
| 9 | Persistent instance data (9) | CPU | Proportional to static objects | Pattern exists for plants | Medium | Low |
| 10 | Fused post passes and smaller formats (§3.6) | GPU (bandwidth) | 0.1–0.5 ms at 1440p | Pass profile | Small each | Low |
| 11 | Clustered lights (14) | GPU (many lights) | Scene-dependent | — | Medium | Low |
| 12 | FSR or DLSS (13) | GPU and features | Better image than TAAU at the same scale | Vendor data | Large with bgfx | High |
| — | Hi-Z and GPU occlusion, mesh shaders, visibility buffer, virtual geometry | Geometry | 0–3 % measured | Polygon report | Very large | — Not recommended |
| — | Leaving bgfx for native D3D12 | Features | None for current scenes (§9) | Analysis | Very large | High. Direction set by Part VI; timing by the §10 triggers |

**Realism for one developer.** Rows 1–8 are a realistic sequence. Each is self-contained, and each can be dropped without breaking the others. Row 12 and leaving bgfx are where the scope grows fast. Treat them as decisions to make after the measurements, not as commitments.

---

# Part VI: The switch to Direct3D 12 only

## 16. The decision and why
**AQUA's shipping API is Direct3D 12, on Windows and Xbox.** Vulkan, OpenGL and Direct3D 11 stop being supported backends.

- **One API for both target platforms.** Xbox Series X|S uses D3D12 through the Microsoft GDK. A D3D12-shaped renderer carries over, with platform-specific differences handled in a thin layer.
- **It's what the architecture goals need:** bindless resources (resource binding tier 3, or SM 6.6 `ResourceDescriptorHeap`), async compute queues, explicit barriers and aliasing in the render graph, DXIL/SM6 shaders (wave intrinsics, 16-bit types), VRS, mesh shaders and ray tracing for later, and DLSS/FSR/Reflex without workarounds.
- **One backend to test and optimize** instead of four. The test matrix in `Runtime/CMakeLists.txt` (`detail-`, `forest-` and `gpu-` for d3d11, vk and gl) shrinks to D3D12.
- **Linux and Steam Deck still work** through Proton's D3D12-to-Vulkan layer (vkd3d-proton). They aren't native targets, but players there aren't shut out.

## 17. What it costs, and the risks
- **D3D11 is the backend with the most test history today.** The README says only D3D11 was checked. bgfx's D3D12 backend is less used than its D3D11 one, and AQUA's D3D12 path currently loads DXBC shaders. Expect D3D12 bugs and performance differences to show up that D3D11 hid. That is why D3D11 stays as a *comparison* during phase 1 (not a shipping backend).
- **The driver does less for you.** On D3D11 the driver handles memory residency, resource state tracking and pipeline creation. On D3D12 that is bgfx's job now and AQUA's job later. Pipeline hitches (§5.2) and memory budgets become your problem.
- **Minimum hardware:** a GPU with feature level 12_0 and Windows 10 or later. Set the minimum in the Player settings and show a clear message on older hardware instead of a crash.
- **Tools that expect D3D11 or GL** (the TinyRenderer demo, any `gl`/`vk` code path in Studio or tests) must be removed or moved to D3D12.
- **Consoles.** This decision covers Xbox. **PS5 (AGC) isn't covered by it,** and neither bgfx nor NVRHI has public console backends. AGC needs registration as a PlayStation Partner, an NDA, dev kits and a private repository. What D3D12-only *does* do for PS5 is choose the right shape: AGC is also an explicit, low-level API. A renderer interface designed around D3D12's model (pipeline objects, explicit barriers, descriptor tables or bindless, command lists) maps onto it far better than one designed around D3D11.

## 18. Migration plan
Each phase leaves the engine building and all tests passing, as in Part IV.

### Phase 1: bgfx, locked to D3D12
1. **DXIL shaders** (step 7): `compile.ps1` outputs DXIL for D3D12. Keep DXBC output only while the D3D11 comparison runs.
2. **Default and settings:** in `Runtime/host/graphics_api.hpp`, D3D12 becomes the first and default entry. Old settings files that name another API map to D3D12 (`knownApi` already clamps unknown indexes; make it return the D3D12 index).
3. **Comparison tests:** add a `compare-d3d11` test that renders the `gpu`, `detail` and `forest` scenes on D3D11 and D3D12 and compares pixels within a tolerance. It runs until phase 1 ends.
4. **Pipeline warm-up** (step 6) and **the stats recorder** (step 2), so D3D12 hitches and frame time are visible from the start.
5. **Fix what the comparison finds.** Sources of differences: state and barrier bugs in bgfx's D3D12 backend, precision differences between DXIL and DXBC, and formats that are not supported in the same way.
6. **End of phase 1:** when D3D12 matches D3D11 on every comparison scene, with equal or better p95 on the three routes, remove `vk`, `gl` and then `d3d11` from the CMake test loop, from `graphicsApis`, from the Studio settings and from `compile.ps1` (SPIR-V, GLSL, DXBC). Remove the comparison test last. **This is the point at which AQUA is D3D12 only.**

### Phase 2: an AQUA GPU interface shaped like D3D12, still on bgfx
1. **Define the interface** in `Runtime/include/engine/gpu/`. Keep every bgfx and D3D12 type out of public headers, which also fixes the bgfx leaks in `runtime.hpp`, `input.hpp`, `graph.hpp` and `studio.hpp` found in the first review. Shape:
   - `Device`: creates resources and pipelines, owns frame pacing and the swap chain.
   - `Buffer` and `Texture`: with an explicit description (size, format, usage flags).
   - `Pipeline`: graphics and compute pipeline objects, created ahead of time from a description (matches D3D12 PSOs directly, and AGC later).
   - `CommandList`: records draws, dispatches, copies and barriers. One per worker thread (replaces bgfx encoders).
   - `BindlessTable`: indexes for textures and buffers that shaders read by index.
   - Queues: `Graphics`, `Compute` and `Copy`, even if the first implementation maps all three to one.
2. **Implement it on bgfx.** Some parts map directly (buffers, textures, draws). Others are empty under bgfx (barriers, queues) or emulated (bindless becomes normal binding). That's fine: the goal is that `lighting.cpp` talks only to the interface.
3. **Move `lighting.cpp` to the interface pass by pass**, starting with the split of the file that was already recommended (one file per pass group: shadows, depth, opaque, transparent, water, post). After each pass: identical pixels and the same timing.
4. **`FrameGraph` gets resource states.** Each pass declares how it uses each resource (render target, shader read, UAV, copy). Under bgfx this information is ignored. Under native D3D12 it produces the barriers and the memory aliasing of transient targets.

### Phase 3: native D3D12 implementation
1. **Write the D3D12 implementation** of the phase 2 interface next to the bgfx one, chosen by a setting. NVRHI's D3D12 backend (MIT) is a good reference, or even a base to copy parts from, with the notice kept as `Docs/Borrowed-code.md` requires. Allocation: D3D12 Memory Allocator (AMD, MIT). Shaders: DXC (part of the Windows SDK; redistributable under its own licence).
2. **Compare the two implementations** on the three routes and the pixel tests, just as phase 1 compared APIs.
3. **Remove bgfx** (and bx and bimg where nothing else uses them: bimg decodes images, so find a replacement first, such as stb_image and DirectXTex, MIT) when native D3D12 passes every test with equal or better numbers.
4. **Then the features that were out of reach:** async compute for SSAO, plant culling and light clustering (§3.7); bindless materials; FSR and DLSS through Streamline with no interop workarounds (step 13); Reflex; later, VRS and mesh shaders if profiling justifies them.

### Phase 4: consoles (when partner access exists)
- **Xbox:** the GDK version of D3D12 differs in places (memory, presentation, some APIs). Keep those differences in `Device` and `Swapchain`. With the GDK, Microsoft provides the specifics.
- **PS5:** an AGC implementation of the same interface, in a private repository, with shaders converted from HLSL through Sony's toolchain. Only start with dev kits and SDK access.

## 19. What changes in the rest of this report
| Section | Change under D3D12-only |
|---|---|
| Part II numbers | Historical (D3D11). Measure again on D3D12 |
| §5.2, step 6 (pipeline warm-up) | From "nice to have" to required: on D3D12 the driver no longer hides pipeline creation |
| Step 7 (DXIL) | Required. First step of phase 1 |
| Step 8 (parallel recording) | bgfx encoders in phase 1–2. Native per-thread command lists in phase 3, behind the same `CommandList` interface |
| Step 12–13 (upscaling) | TAAU stays the fallback that works everywhere. FSR and DLSS become realistic in phase 3, without bgfx interop |
| §3.7 (async compute, VRS, bindless) | No longer "not available". Planned for phase 3 |
| Part III (leaving bgfx) | The direction is set: native D3D12. The §10 triggers now decide *when* phase 3 starts, not *whether* |

## 20. Realism for one developer
- **Phase 1 is small to medium.** Much of it is steps that were in Part IV anyway.
- **Phase 2 is the careful, long part,** but it can be done one pass at a time while the game keeps running.
- **Phase 3 is large:** a native D3D12 backend means owning memory, barriers, descriptors and synchronization. Using NVRHI's D3D12 code as a reference or base, and the graphics debugging tools (the D3D12 debug layer, GPU-based validation, PIX), makes it manageable. It should not run at the same time as big gameplay milestones.
- **Phase 4 depends on partners,** not on code. Don't plan engine work around it until access exists.

## References
Licences were checked on the project pages when this was written (January 2027). Check again before adding any dependency.
- bgfx: `bgfx::Encoder`, `bgfx::Stats`, `Init::limits.maxEncoders`. BSD-2. https://github.com/bkaradzic/bgfx
- NVRHI: MIT. https://github.com/NVIDIA-RTX/NVRHI. Donut: MIT. https://github.com/NVIDIA-RTX/Donut
- Streamline: NVIDIA's licence. https://github.com/NVIDIA-RTX/Streamline
- AMD FidelityFX SDK (FSR, CAS): MIT. https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK
- Diligent Engine: Apache 2.0. https://github.com/DiligentGraphics/DiligentEngine
- Jolt Physics (`AddBodiesPrepare`/`AddBodiesFinalize`, job system integration): MIT. https://github.com/jrouwe/JoltPhysics
- meshoptimizer: MIT. https://github.com/zeux/meshoptimizer
- Tracy: BSD-3. https://github.com/wolfpld/tracy. enkiTS: zlib. https://github.com/dougbinks/enkiTS
- PresentMon: MIT. https://github.com/GameTechDev/PresentMon
- D3D12 Memory Allocator: MIT. https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator. DirectXShaderCompiler (DXC): https://github.com/microsoft/DirectXShaderCompiler. DirectXTex: MIT. https://github.com/microsoft/DirectXTex
- Microsoft: porting from D3D11 to D3D12, shader models 5.1 and 6 (DXC). https://learn.microsoft.com/en-us/windows/win32/direct3d12/porting-from-direct3d-11-to-direct3d-12
- Microsoft: `/Zi` and `/OPT` linker options. https://learn.microsoft.com/en-us/cpp/build/reference/opt-optimizations
- The repository's own reports: `Docs/GPU-Performance`, `Docs/Performance-start`, `Docs/Polygon-performance`, `Docs/ForestGPU`, `Docs/Triangle-rendering` (README, Culling, Forest).
