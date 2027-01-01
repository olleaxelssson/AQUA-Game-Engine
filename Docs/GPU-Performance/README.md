# Reducing GPU frame time in a C++ engine

**AQUA Engine · Renderer research and engineering guide · Source snapshot dc17a13**

For an engineer responsible for the next millisecond. The examples use AQUA, C++20 and bgfx on Windows. The scheduling and measurement principles also apply to native Direct3D 12, Vulkan and Metal. Backend-specific advice is identified where it matters.

[Interactive edition with timing calculator](index.html) · [C++ timing helper](timing.hpp) · [Test program](timing_test.cpp) · [Capture sheet](measurements.csv)

## 1. Decisions for AQUA

**Start with the Forest depth and material passes.** Then measure the price of water, fog and full-resolution copies on a route where those features are visible. Keep a separate close-up benchmark for fractured architecture. The cheapest change that helps all three routes is better measurement. The best rendering change will probably differ by route.

Three results from this repository explain that order.

* **Forest at 4K.** In an earlier D3D11 test, depth and material shading together occupied about three quarters of measured GPU time. Optimizing plant selection on the CPU had little opportunity to change the high-resolution result. The first experiment should count expensive fragments and texture fetches per visible leaf. [Forest profile](../Triangle-rendering/Forest.md) · [Implementation history](../Triangle-rendering/Implementation.md)
* **A box with twelve edge projectors.** Batching saved 11 draws, about 37% of measured CPU submission time and less than 1% of measured GPU time. Draw count predicts some CPU work. It does a poor job of predicting fragment cost. [Batching experiment](../DecalBatch/index.html)
* **Five damaged steps.** The physically displaced version increased GPU time by about 0.282 ms and added 18 draws. It changed geometry, draw grouping, shadow work, surface coverage and the decal path together. Treat the result as a cost for the package. A separate experiment must isolate each cause. [Fracture comparison](../Fracture/index.html)

**What is new in this report.** A synthesis of 48 external references, an audit of current code paths, calculations from stored measurements, a timing helper, a capture schema and a ranked experiment plan. All AQUA device timings below are historical. No fresh rendering speedup is claimed. The most recent code and the older Forest benchmark belong to different revisions. Repeat the baseline before accepting any target.

### What to do with one day, one week or one month

| Time available | Deliverable | Decision it enables |
|---|---|---|
| One day | Capture a moving route at three fixed scales, with a second run for per-view profiling. Record GPU frame IDs and output images. | Is the limiting work tied to screen area, geometry, fixed passes or an idle queue? |
| One week | Isolate depth, vegetation material, shadows and copies. Implement one reversible change in the dominant pass. | Which optimization survives an uninstrumented comparison and image checks? |
| One month | Add regression routes, asset budgets, automated comparisons and two hardware classes. Prototype one architectural change only if traces support it. | Whether the savings justify ongoing backend and content complexity. |

### Frame budgets

| Target | Total interval | GPU target with an illustrative 10% reserve |
|---|---:|---:|
| 30 FPS | 33.333 ms | 30.000 ms |
| 60 FPS | 16.667 ms | 15.000 ms |
| 90 FPS | 11.111 ms | 10.000 ms |
| 120 FPS | 8.333 ms | 7.500 ms |
| 144 FPS | 6.944 ms | 6.250 ms |
| 165 FPS | 6.061 ms | 5.455 ms |
| 240 FPS | 4.167 ms | 3.750 ms |

The reserve is a planning choice. Replace it with observed variability and delivery requirements. A 15 ms median can still miss a 60 Hz presentation deadline often. For competitive play, a short queue and predictable delivery may matter more than a higher throughput number. Record end-to-end latency separately when that is the goal.

## 2. What C++ can change

A loop that calls a graphics API usually records work that runs later. Its local duration includes validation, state management, allocation and perhaps backpressure. Once commands reach the GPU, the work includes setup, vertex processing, primitive assembly, rasterization, fragment or compute execution, texture and memory traffic, blending and synchronization. C++ controls the amount, order and representation of almost all of that work. [5](https://developer.nvidia.com/blog/advanced-api-performance-cpus/) [14](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/timing) [17](https://devblogs.microsoft.com/pix/gpu-captures/) [41](https://github.com/bkaradzic/bgfx/blob/master/docs/internals.rst)

Consider a frame that takes the CPU 6 ms to prepare and the GPU 12 ms to render. With good overlap, stable queues and no display cap, completion intervals can approach 12 ms. Making submission 2 ms faster might reduce waiting or energy with no measurable throughput change. Removing a 2 ms GPU dependency may bring the interval toward 10 ms. A CPU readback that forces the following frame to wait can destroy that overlap. The simple maximum of CPU and GPU durations is a useful first estimate, never a substitute for the timeline.

| C++ change | First thing likely to move | When GPU time could improve |
|---|---|---|
| Faster math, SIMD or fewer allocations in object traversal | CPU preparation | Previously intermittent submissions left the device starved, or the new code also rejects work |
| Sort a visible list by pipeline and then coarse depth | State transitions and visibility order | Early depth testing can eliminate expensive fragments without excessive state churn |
| Build tighter bounds for animated clusters | Submitted primitives | The rejected clusters were previously rasterized or shaded |
| Replace many draws with one instanced draw | Recording and setup | Enough tiny draws were limiting front-end throughput, or grouping improves locality |
| Reduce a render target's dimensions | Samples, bytes and dispatch count | The dependent stages were limited by pixel work or bandwidth |
| Move culling to a compute shader | CPU list preparation and GPU compute | Saved raster and CPU starvation time exceeds compute and synchronization costs |
| Cache a pipeline | First-use latency | A compilation stall had been leaving the device idle |
| Pack a vertex stream | Fetch traffic | Vertex input was limiting and unpacking stays cheap |

### The three clocks

1. **CPU time** measures a scope on a CPU thread. Capture preparation, render submission, the time spent waiting for the renderer and present separately. Use a monotonic clock.
2. **GPU time** is elapsed device time between properly placed observations. It can include pipeline dependencies and contention. It is not a sum of the durations of individual shader invocations.
3. **Delivery time** measures frame completions or presentations. A timer around a loop can capture queue throttling. A displayed-frame measurement requires an appropriate presentation trace. Hidden-window rendering does not measure scanout.

If a frame cap dominates, keep a second uncapped diagnostic run. Do not silently remove pacing from the product configuration. Distinguish the question “Can we render it faster?” from “Does the player see a more stable frame?” PIX separates timing captures from GPU replay analysis, and its documentation describes how queue overlap can differ in replay. [15](https://devblogs.microsoft.com/pix/timing-captures-new/) [17](https://devblogs.microsoft.com/pix/gpu-captures/)

### Estimate the upside before writing the patch

For a serial, exposed pass costing P ms in a T ms frame, speeding it up by a factor S saves at most P × (1 − 1/S) ms under unchanged surrounding work. If only a fraction E is exposed, use E × P × (1 − 1/S) as a planning estimate. Determine E from a timeline or controlled ablation. If the change alters occupancy, traffic or concurrent queues, remeasure the entire frame.

* A 4 ms pass sped up by 25% in throughput takes 3.2 ms. The saving is 0.8 ms, not 1 ms.
* Halving a 0.3 ms pass saves 0.15 ms at full exposure. A 5% time reduction in a 5 ms pass saves 0.25 ms.
* The historical 17.42 ms Forest mean at 4K needed approximately 0.753 ms to reach a 16.667 ms **average**. A 12.3% cut to the 6.15 ms depth pass could cover that gap under perfect exposure. Its 18.15 ms p95 needed 1.483 ms. An average pass saving does not guarantee a tail result.

Use the calculator in the interactive edition to vary these assumptions. Costs from different runs can support a rough feasibility calculation. They cannot reconstruct a single precise timeline.

## 3. Measurement you can trust

### Build a reproducible route

Use Release builds with symbols for investigation, the production shader optimization level and a pinned scene revision. Save the commit, GPU model, driver, API, power mode, shader hashes, quality preset, internal and output resolutions, dynamic scale, VSync, frame cap, temporal mode and window state. Record whether the scene is warm, streaming, or compiling new materials. Camera transforms, animation time, wind, sun and procedural seeds should be reproducible. Fixed-step benchmark sequences are especially helpful when the optimization changes how quickly the application advances. [12](https://gpuopen.com/learn/unreal-engine-performance-guide/)

Use four workloads rather than one average scene.

| Route | Include | Record next to time |
|---|---|---|
| Forest | Camera through grass, tree line, clearing, return | Selected instances per LOD, shadow casters, depth and material GPU times |
| Water and weather | Riverbank, reflective lake, ocean horizon, storm transition | Water coverage, reflection draws, copy bytes, fog dimensions, history resets |
| Built environment | Dense wall, doorway reveal, exposed plaza | Visible clusters, false rejections, geometry and material distribution |
| Damage close-up | Fractured pier, stairs, retreat to distance | Mesh triangles, views per mesh, projected decal pixels, silhouette error |

Warmup ends when the relevant resources, clocks and histories settle. A fixed frame count alone cannot guarantee this. Keep a separate cold-start test. Excluding compilation from a steady-state average is legitimate when it remains visible in a hitch report.

### A repeatable A/B protocol

1. Lock rendering scale. AQUA can use approximately 1.0, 0.77, 0.67, 0.5 or an adaptive fraction in [lighting.cpp](../../Runtime/src/lighting.cpp) near the pacing code. A controller that raises quality after an optimization can hide the time saving.
2. Record an A/A test. Run the same executable twice with the same route. Its spread is an estimate of test noise, including any sensitivity to task ordering.
3. Alternate variants in A–B–B–A blocks, reversing the starting variant in another block. Use the same camera samples in each. Where a single executable can switch implementations, explicitly invalidate incompatible histories and rewarm both.
4. Save frame samples, per-view samples and settings. Mark missing timing data. Keep captures and PNG readback outside the timed interval. Drain delayed queries through later frames and attribute them to the work that produced them.
5. For each block compute matched differences. Report the median difference, the range or an interval over independent blocks, and tail behavior. When there are too few blocks for a reliable interval, show the raw block values.
6. Rerun without detailed instrumentation. An improvement that vanishes when counters are turned off needs investigation. Confirm on a second class of device before making a cross-platform default.
7. Use a separate capture for correctness. Inspect shadows, depth, normals, specular response, transparency, temporal trails and motion. Archive rejected trials as well as successful ones.

**Statistical traps.** Adjacent frames are correlated. Treating every frame in a 300-frame pan as an independent trial can give a misleadingly narrow confidence interval. Resample whole runs or route segments when estimating uncertainty. A p99 from 180 frames is controlled by roughly the two slowest frames. Do not publish that as a robust hitch characterization. To compute throughput, divide completed frames by total elapsed time. The arithmetic mean of instantaneous reciprocal frame times overweights fast frames.

### Timing in this checkout

AQUA already has useful instrumentation. [Studio/developer.inl](../../Studio/developer.inl) toggles the bgfx profiler for performance and timeline views and shows timing per view. [Studio/frames.inl](../../Studio/frames.inl) builds a pass timeline. [The vendored header](../../ThirdParty/bgfx/include/bgfx/bgfx.h) defines timer frequency, GPU frame numbers, per-view types and call counts. [The D3D11 backend](../../ThirdParty/bgfx/src/renderer_d3d11.cpp) supplies the completed query's frame number. Use the pinned types ahead of any upstream example. [41](https://github.com/bkaradzic/bgfx/blob/master/docs/internals.rst) [42](https://bkaradzic.github.io/bgfx/bgfx.html)

One valuable improvement would be to log the GPU frame identifier alongside the submission frame, route sample and active variant. The current [EdgeBench](../EdgeDecals/bench.cpp) reads the most recent stats after advancing the frame. A long steady block mitigates attribution errors but does not prove a one-to-one mapping. Query results can lag, repeat or arrive with gaps. Record a histogram of result lag and the number of unique valid IDs per block. Verify the backend's numbering convention with a distinctive periodic workload before joining records.

The companion [timing.hpp](timing.hpp) shows the validation and summary logic. This is how to feed it from a bgfx application after a frame advance, using one collector per renderer session.

```cpp
// Example integration. Copy fields now because the library owns the stats.
if (const bgfx::Stats* s = bgfx::getStats()) {
    auto t = aqua_research::duration_ms(
        s->gpuTimeBegin, s->gpuTimeEnd, s->gpuTimerFreq);
    if (t && frameLog.accept(s->gpuFrameNum, *t)) {
        // Look up the measured frame's route and variant in a bounded history.
        // Skip warmup, stale and unknown IDs. Record misses explicitly.
    }
}
```

Per-view rows need their own key, such as (session, GPU frame, view number, stats type, occurrence). A view can include distinct compute and graphics work. Keep names for human interpretation. Avoid summing overlapping time spans, especially across queues. A span from the first observed start to the last observed end includes idle gaps. Native D3D12 timestamp queries use queue-specific frequency, and alignment to CPU time needs calibration. Subtract integer ticks before converting to milliseconds. [14](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/timing) [17](https://devblogs.microsoft.com/pix/gpu-captures/)

### Pick the right tool

| Question | Tool and first action | Interpretation |
|---|---|---|
| Where does wall time go on Windows? | PIX timing capture on a supported configuration, with CPU and GPU events [15](https://devblogs.microsoft.com/pix/timing-captures-new/) | Look for starvation, present waits, worker imbalance and cold work |
| Which D3D12 event wrote this target? | PIX GPU capture, inspect resources, pipeline and event history [17](https://devblogs.microsoft.com/pix/gpu-captures/) | Replay reveals correctness and cost candidates. Verify real queue interaction separately |
| Which NVIDIA unit is limiting this region? | Nsight Graphics GPU Trace on a supported API [35](https://docs.nvidia.com/nsight-graphics/UserGuide/gpu-trace-overview.html) | Select a coherent range and compare throughput, activity and idle intervals |
| Which shader instructions are implicated? | Nsight Shader Profiler [34](https://docs.nvidia.com/nsight-graphics/UserGuide/shader-profiler.html) | Sampling identifies places to investigate. The stalled consumer can be downstream of the expensive load |
| Why are AMD waves waiting? | Radeon GPU Profiler and cache counters on supported hardware [13](https://gpuopen.com/rgp/) [36](https://gpuopen.com/learn/rgp1-10/) | Compare barriers, wave residency and traffic with the same scene on either side of the change |
| Which AQUA pass should I inspect first? | Studio timeline, then a targeted external capture | Compare a moving and static camera. Confirm capture overhead in a normal build |

Do not assume a profiler supports every backend that AQUA supports. If a hardware trace requires D3D12 or Vulkan while the target ships on D3D11, use the other backend to generate hypotheses, then verify the effect on the shipping backend.


## 4. Diagnose the bottleneck by changing one thing

The fastest way to waste a week is to optimize the largest number on a dashboard without establishing whether it limits execution. NVIDIA's peak-throughput method suggests starting with the busiest subsystem and narrowing down from there. AMD's occupancy discussion explains why a residency counter by itself is insufficient. Use the vendor terms appropriate to the device and cross-check each interpretation with a controlled change. [6](https://developer.nvidia.com/blog/the-peak-performance-analysis-method-for-optimizing-any-gpu-workload/) [8](https://gpuopen.com/learn/occupancy-explained/) [35](https://docs.nvidia.com/nsight-graphics/UserGuide/gpu-trace-overview.html) [36](https://gpuopen.com/learn/rgp1-10/)

| Observation | Cheap diagnostic | Evidence that strengthens it | Trap |
|---|---|---|---|
| GPU is idle between submissions | Keep the command stream, replace scene preparation with a recorded visible list | Queue gaps disappear and completion intervals fall | A frozen list can hide streaming and animation work |
| Time strongly tracks render area | Run 100%, 77%, 67% and 50% linear scale at fixed camera | Material, post or fill-heavy views scale with pixels | Internal scale may also change LOD or effect resolution |
| Time weakly tracks render area | Reduce far geometry while freezing shading and draw order | Primitive, vertex or front-end counters fall with time | Fixed-size shadow maps and froxels also ignore render scale |
| Heavy fragment pass | Replace the expensive BRDF with constant output, retaining depth, mask and blend | Large pass reduction with similar coverage | A compiler can eliminate textures and varyings. This is a joint upper bound |
| Memory traffic high | Narrow one target or force a coarser texture mip temporarily | External bytes and pass time both fall | A cache hit ratio alone says little about delivered bytes |
| Many tiny triangles | Compare a screen-error LOD at equal screen coverage | Fewer primitives and helper lanes with faster rasterization | A distant card may increase alpha overdraw |
| High shader register use | Shorten live ranges or split a rare feature path | Lower spills or higher useful wave activity plus lower time | Extra variants can introduce compilation and state costs |
| Thin occupancy and low utilization | Increase available work per dispatch, check group geometry | Fewer idle compute units or shorter dispatch tails | More groups can add redundant reads |
| Stalls around a resource transition | Inspect producer, consumer, access and layout | More overlap without validation errors and with identical output | Removing synchronization can produce intermittent corruption |
| Periodic spikes | Correlate timestamps with allocations, compiles, readbacks and residency | Spikes repeat at asset or pipeline boundaries | A lower steady median does not fix a streaming hitch |

### Resolution scaling as a quantitative probe

For one view, fit the local model **T(s) ≈ F + P × s²**, where s is the linear internal scale, F is approximately fixed cost and P is the full-size area-sensitive component. Given two scales a and b, P = (T(a) − T(b)) / (a² − b²), and F = T(a) − P × a². Use extra points to test the fit. Negative estimates, large residuals or a knee usually mean the assumptions broke down.

Worked hypothetical example. A frame costs 12.0 ms at 100% and 7.5 ms at 50%. The implied split is 6 ms fixed and 6 ms area-sensitive. At 77% it predicts 9.56 ms. Even if shading became free the frame would still require about 6 ms. If the measured result is 11.5 ms, audit which passes actually resized, whether mesh selection changed, and whether a pass became limited by something else.

AQUA's historical Forest table gives a useful cross-check. Optimized depth at 1080p was 1.92 ms and at 2160p it was 6.15 ms. Taking 2160p as 100% gives F ≈ 0.51 ms and P ≈ 5.64 ms. This predicts 3.02 ms at 1440p versus the measured 3.17 ms. Material shading gives F ≈ 0.18 and P ≈ 6.28, predicting 2.97 versus 2.98 ms. These are **fits across output sizes**. Changing internal scale with a fixed output can leave more full-resolution work. The similar sun times across sizes suggest a different lever for that pass. [Forest data](../Triangle-rendering/Forest.md)

### How to reason about counters

* **Busy but slow.** High shader activity can mean useful work, wasted work or a saturated subunit. If a simpler material barely changes the time while fewer fragments help, inspect blending and memory traffic before changing arithmetic.
* **Low occupancy.** A resident wave can switch in while another waits. More resident waves help only when the machine has useful work to issue. A kernel with high instruction-level parallelism may perform well at modest occupancy. Check allocations, group size, shared memory and work distribution. [8](https://gpuopen.com/learn/occupancy-explained/)
* **High cache hit rate.** A shader making 100 redundant cached accesses can still saturate a texture path. Track requests, hit rate, transferred bytes and latency together. Reduce unnecessary requests before celebrating a percentage. [36](https://gpuopen.com/learn/rgp1-10/)
* **High stall sample count on one line.** The instruction may consume a result issued many instructions earlier. Inspect dependencies and surrounding disassembly. Moving a fetch earlier may expose more independent work, but also keeps its result live longer. [1](https://developer.nvidia.com/blog/advanced-api-performance-shaders/) [34](https://docs.nvidia.com/nsight-graphics/UserGuide/shader-profiler.html)
* **Low utilization everywhere.** Search for barriers, tiny dispatches, work starvation, transfer waits, thin geometry, serial work within a group or the tail of a large unbalanced dispatch. Compare against a larger batch. [6](https://developer.nvidia.com/blog/the-peak-performance-analysis-method-for-optimizing-any-gpu-workload/) [11](https://gpuopen.com/learn/concurrent-execution-asynchronous-queues/)

## 5. C++ submission architecture

### Start with visibility, then choose a draw order

A useful CPU representation separates frequently scanned data from expensive object state. For instance, bounds, visibility flags and mesh IDs can live in compact arrays, while asset names, editor metadata and large component maps stay outside the hot loop. Build a small packet only for visible objects. Use frame-local scratch storage with a known lifetime. Cache immutable material identities when assets change. A hash can accelerate comparison but a collision cannot establish compatibility.

For opaque work, start with pass, pipeline, material and mesh as keys. Compare two alternatives. One puts a small number of front-to-back depth bins first. The other puts pipeline and material first. In a high-overdraw city scene depth grouping may eliminate a great deal of later shading. In an effective depth-prepass scene the material-first order may be better. Separate cutout and blended buckets. Keep transparent ordering and decal composition rules explicit. [3](https://developer.nvidia.com/gpugems/gpugems/part-v-performance-and-practicalities/chapter-29-efficient-occlusion-culling) [5](https://developer.nvidia.com/blog/advanced-api-performance-cpus/) [30](https://docs.godotengine.org/en/stable/tutorials/performance/optimizing_3d_performance.html) [31](https://docs.unity3d.com/2018.3/Documentation/Manual/OptimizingGraphicsPerformance.html) [41](https://github.com/bkaradzic/bgfx/blob/master/docs/internals.rst)

```cpp
// Pseudocode. Packet fields are stable IDs, not pointers into moving containers.
for (auto id : visibleIds) {
    auto p = makePacket(id, view);
    if (p.requiresOrder) ordered.push_back(p);
    else opaque.push_back(p);
}
std::ranges::sort(opaque, {}, [](const Packet& p) {
    return std::tuple{p.pass, p.depthBin, p.pipeline, p.material, p.mesh};
});
for (auto run : adjacentCompatibleRuns(opaque)) {
    submitWithCapacityFallback(run);
}
submitInRequiredOrder(ordered);
```

Check whether the middleware subsequently sorts the view. A carefully constructed CPU order is only meaningful if the backend preserves the relevant ordering constraint. In AQUA the depth and decal paths already request sequential view ordering in [lighting.cpp](../../Runtime/src/lighting.cpp). A single global sort of every decal by material can change the final color.

### Instancing, merging and indirect arguments

**Instancing** works well when mesh topology and pipeline state match. Restrict changes to compact instance records such as transform, tint, wind phase or seed. Avoid storing an entire material table per instance. Maintain one scalar fallback when transient space runs out. Track bytes requested versus granted, fallback draws and the distribution of run lengths. AQUA's edge path already carries twenty floats per instance with a run cap of 1,024. At that cap the payload is 80 KiB before any allocator overhead. Compare this with the per-frame transient budget and the competing uses of that space.

**Static merging** trades per-object control for larger draws. Merge by spatial cell, material and update frequency. A single merged building that becomes visible through one window can force the entire building to draw. Preserve separate visibility bounds or partitions and check shadow and reflection views. Destructible or individually animated elements need separate treatment. [30](https://docs.godotengine.org/en/stable/tutorials/performance/optimizing_3d_performance.html) [31](https://docs.unity3d.com/2018.3/Documentation/Manual/OptimizingGraphicsPerformance.html)

**Indirect drawing** becomes interesting when GPU-produced visibility would otherwise travel back to the CPU, or when the cost of issuing individual draws is measurable. A practical path is visibility flags → per-bin counts → prefix offsets → compact visible indices → indirect arguments → graphics consumer. D3D12 and Vulkan expose different command contracts. The backend must support the argument layout, count behavior, resource states and capabilities used. [18](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/indirect-drawing) [22](https://docs.vulkan.org/samples/latest/samples/performance/multi_draw_indirect/README.html) [23](https://docs.vulkan.org/spec/latest/chapters/cmdbuffers.html)

Keep a direct-draw path as a reference. Validate zero visible instances, an exactly full list, overflow, the last partial group and a camera cut. Bounds-check writes even when a capacity estimate is generous. Record overflow counts asynchronously. If the output saturates, draw an uncullable conservative bucket or expand capacity on a later frame. Missing objects are a correctness failure.

**AQUA already does GPU selection.** Inspect the selection code around `pickOnCard`, [cs_plants.sc](../../Runtime/shaders/cs_plants.sc) and [cs_orders.sc](../../Runtime/shaders/cs_orders.sc) before proposing a second system. The [implementation study](../Triangle-rendering/Implementation.md) cut one experiment from 241,280 to 17,216 compute invocations, a reduction of nearly 93%. The GPU median moved only from 3.799 to 3.788 ms, and a synthetic comparison changed pixels. The next question is how much of this dispatch lies on the critical path and how much is spent in its consumers.

### Multithreaded recording

Build independent work lists per view or large spatial partition. Give each worker its own scratch storage and encoder. Finish recording before advancing the frame. Use immutable render snapshots or a stable read phase to avoid a mutex around every object. Partition by expected work, since a terrain tile is rarely equivalent to an empty prop. Merge order-dependent work deterministically. Compare one, two and four workers with the same draw stream. [5](https://developer.nvidia.com/blog/advanced-api-performance-cpus/) [23](https://docs.vulkan.org/spec/latest/chapters/cmdbuffers.html) [41](https://github.com/bkaradzic/bgfx/blob/master/docs/internals.rst)

The CPU may gain while the GPU stays flat. An excessively fine partition can reduce batch size, fragment descriptor pools and increase the number of submitted command buffers. A time profile should show both worker completion and the point at which the GPU can actually start the work. On Vulkan, obey the command pool's external synchronization rules. A pool per recording worker per active frame is a common design. On bgfx, work with its encoder model and limits.

### Small constants and persistent resources

Sort update frequency into per-frame, per-view, per-material and per-instance data. Rewriting long-lived texture bindings for each object wastes CPU cycles and descriptor capacity. Test persistent material bindings and a suballocated dynamic buffer for frequently changing values. Keep a staging ring with retirement tied to completion rather than a guessed number of elapsed frames. Distinguish application object lifetime from the lifetime of the bytes referenced by an in-flight command. [2](https://developer.nvidia.com/blog/?p=71317) [21](https://docs.vulkan.org/samples/latest/samples/performance/constant_data/README.html) [25](https://docs.vulkan.org/spec/latest/chapters/descriptorsets.html) [28](https://docs.vulkan.org/samples/latest/samples/performance/descriptor_management/README.html)

A useful ring allocation protocol is to align the head to the backend's required alignment, check wrap and live ranges, allocate, write, flush when required, record the draw and retire the range with the completion value of the last consumer. On exhaustion use a bounded spill page or wait for the oldest conflicting range. Never overwrite an in-flight range. Raw CPU addresses handed to a deferred API must remain valid for that API's documented lifetime. Prefer a copying upload when lifetime is unclear. Measure bytes copied before introducing a complicated lifetime scheme.

### Pipeline compilation and stutter

Trace the first time a material, render-target combination, skin path or shadow variant appears. Collect observed combinations with stable identifiers. Prewarm the common combinations on a loading screen or controlled background schedule. A pipeline key has to include the relevant shader variant, attachment formats, sample count, vertex layout, depth, blend and raster state. Dynamic state can reduce the key space where supported. [4](https://developer.nvidia.com/blog/?p=14696) [7](https://gpuopen.com/learn/rdna-performance-guide/) [20](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_cache/README.html) [24](https://docs.vulkan.org/guide/latest/pipeline_cache.html)

Separate source or bytecode caching from driver pipeline caching. A bundled shader binary does not guarantee a ready driver pipeline. Include device, driver and compatibility information in persistent cache validation. Corrupt or incompatible data must be recoverable by rebuilding. Track cold-start time, cache hit rate, peak memory and the longest first-use delay alongside steady-state measurements. In a bgfx application, inspect which pieces the selected backend owns before building a duplicate cache.

## 6. Geometry, visibility and level of detail

### A rejection hierarchy for an open world

1. **Streaming cells and distance.** Reject unloaded or out-of-range groups before accessing expensive asset state. Keep hysteresis so camera motion near a threshold does not cause repeated loads.
2. **Frustum tests.** Classify a group once and pass down a reduced set of active planes. Include animation, billboarding and displacement in conservative bounds. Recompute the appropriate bounds for each shadow or reflected camera.
3. **Terrain horizon.** Use terrain as an occluder when the lower bound on terrain coverage is conservative. A candidate's highest potentially visible point must remain below the trusted horizon across its whole angular extent. Holes, bridges and partial coverage invalidate a naive horizon rule.
4. **Occlusion.** Cull groups with high potential savings before considering individual props. Avoid waiting on a query just issued. Use delayed results conservatively, with visible-by-default behavior after invalidation. [3](https://developer.nvidia.com/gpugems/gpugems/part-v-performance-and-practicalities/chapter-29-efficient-occlusion-culling)
5. **LOD and material selection.** Choose the coarsest representation that meets a projected-error target. Avoid constructing a detailed draw packet for an object that will be represented by an impostor.

The repository already includes [horizon culling](../../Runtime/src/horizon.hpp) and [earlier culling trials](../Triangle-rendering/Culling.md). A wall experiment avoided about 97% of submitted color triangles in one case. A Forest route reported no hidden objects from that mechanism. The same algorithm has very different value in those two scenes. Log tested groups, rejected groups, saved projected area, cost of the tests and net pass time.

### Conservative hierarchical depth testing

If a depth pyramid is justified, define the depth convention first. In ordinary depth where smaller is nearer, a coarse cell for proving complete occlusion generally needs the **farthest** covered depth, obtained with a maximum reduction. A clear far-depth pixel should break the proof. Under reversed depth the corresponding conservative reduction is a minimum. Test the object's nearest possible depth against every relevant covered cell, in the same convention, with a bias favoring visibility.

Project a conservative rectangle, handling near-plane crossings and off-screen clipping. Prefer a fallback visible result when the bound is unreliable. Select a mip covering a small number of cells, then sample the entire footprint at that level. Sampling the rectangle center alone cannot prove that the corners are hidden. Jitter, camera movement, foliage holes and moving occluders require special care. For previous-frame data, consider a second phase that retests candidates against current depth. Test teleport, rapid yaw, disappearing walls and thin fences. The GPU Gems query treatment explains the latency problem that motivates such approaches. The exact pyramid rules here are an engineering proposal. [3](https://developer.nvidia.com/gpugems/gpugems/part-v-performance-and-practicalities/chapter-29-efficient-occlusion-culling)

### Design LOD around pixels

For a perspective view with vertical field of view θ and internal height H, the focal length in pixels is H / (2 tan(θ/2)). A small object-space deviation e in world units at positive view depth z projects to roughly e × focalPixels / z pixels. Use a conservative near depth for large bounds and account for nonuniform scale. Under orthographic projection use world units per pixel instead. Use separate error measures for shadows where the meaningful unit may be a shadow texel.

For a 60° vertical field of view at 1080p, focalPixels ≈ 935. A 20 mm deviation projects to 1.87 pixels at 10 m, about 0.94 at 20 m and 0.47 at 40 m. This gives a first estimate for switching from displaced stone to a normal-only approximation. Measure the actual maximum silhouette deviation between meshes. The largest interior recess may never touch the outline, while a small missing stair lip can stay conspicuous against a bright sky.

```cpp
// Illustrative thresholds. Keep the prior representation in the dead band.
float errorPixels = objectErrorMetres * focalPixels / nearestSafeDepth;
bool detailed = wasDetailed ? errorPixels > 0.65f : errorPixels > 1.15f;
```

Dithered transitions can draw both representations and cause temporal noise. A short hysteretic switch may be cheaper and cleaner for small details. Check velocity output and history rejection when correspondence changes. Track LOD residency and how many objects occupy the transition band.

### Vertex cost, tiny triangles and meshlets

A triangle count does not describe the cost of triangles. A GPU can transform shared vertices efficiently and still spend substantial effort setting up primitives smaller than the shading footprint. Pixel shaders commonly execute in groups that support derivatives, so very small or thin triangles can produce substantial helper work. Investigate with mesh LODs, primitive counts, screen-space area histograms, fragment counters and shader timing together. [7](https://gpuopen.com/learn/rdna-performance-guide/) [9](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-optimization_and_best_practices/) [10](https://gpuopen.com/learn/problem_increasing_triangle_density/)

For static meshes, test indices for genuinely identical vertices, cache-friendly index order, vertex fetch order and compact attribute encodings. Preserve discontinuities at UV seams, tangent handedness, material boundaries and hard normals. Quantize positions relative to a stable local bound and measure maximum world and projected error. Shared boundaries between chunks need compatible quantization. Keep full precision for computations where error accumulates or camera-relative differences are small.

AQUA's [skin experiment](../Triangle-rendering/Implementation.md) reduced upload bytes for a walker and substantially reduced vertex invocations in a crowd, yet the GPU tail regressed. Capture the skinning shader, index fetch behavior, pass repetition and latency distribution before reviving that branch. Reducing one counter is only useful if it serves the target.

A meshlet path is a larger architectural option. Partition for spatial locality, normal-cone coherence and vertex reuse. Measure cone rejection after accounting for mirrored transforms, double-sided surfaces and deformation. Group size, maximum exported vertices and primitives, and device limits interact. [9](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-optimization_and_best_practices/) covers AMD-specific choices. [10](https://gpuopen.com/learn/problem_increasing_triangle_density/) discusses a dense geometry format with its own tradeoffs. Neither implies a portable default for AQUA. Retain the indexed path and require a capability-gated prototype to outperform it on representative scenes.


## 7. Reduce pixel work before tuning individual instructions

### Depth, alpha testing and vegetation

The prepass is a bet. Its cost includes geometry submission, vertex work, depth traffic and any alpha or displacement evaluations. Its return is the material work it prevents and the value of a reusable depth buffer for later passes. The return is largest when expensive pixels lie behind other surfaces. It can go negative for simple shaders, sparse scenes, or foliage that needs similar coverage evaluation twice. [7](https://gpuopen.com/learn/rdna-performance-guide/) [30](https://docs.godotengine.org/en/stable/tutorials/performance/optimizing_3d_performance.html) [31](https://docs.unity3d.com/2018.3/Documentation/Manual/OptimizingGraphicsPerformance.html)

Run a four-way diagnostic. Keep the scene fixed and compare the normal prepass, opaque-only prepass, a prepass for large occluders, and a valid alternative that generates all required depth without a separate prepass. If effects require depth before the material pass, a no-prepass experiment has to supply it another way or clearly label disabled effects. Measure the sum of affected passes **and** total GPU time. Inspect cutout holes, grass movement, displaced surfaces, sky pixels and alpha-tested shadows.

AQUA's [impostor sampler](../../Runtime/shaders/impostor_sample.sh) illustrates why a depth pass can be expensive. It can evaluate multiple views, use coverage, consult encoded displacement, adjust coordinates and combine view contributions. A transparent pixel in one view is not proof that the final multi-view blend is empty. The [Forest implementation notes](../Triangle-rendering/Forest.md) describe existing fetch reductions. Do not double-count these as unimplemented wins.

**Next tests in order**

1. Capture projected area and fragment invocations for impostors, near foliage and opaque terrain separately. Overlay every billboard rectangle over a coverage mask. Empty card corners suggest an asset or geometry problem.
2. Build tighter cards or a low-vertex hull for the worst atlases. Hold density, view distance and cutoff fixed. Measure additional vertices against avoided samples. Watch wind and multi-view atlas coverage.
3. Produce a depth-only alpha mip chain or compact coverage representation offline. Validate alpha-test coverage and depth displacement at every LOD. Reject thin-branch disappearance, distant darkening or shadow leakage.
4. Compare a cheaper distant representation only beyond a measured footprint threshold. Use hysteresis, stable seeds and a reference route that crosses transitions repeatedly.
5. For grass, separately vary density, blade width, cluster size and animation distance. Matching average green coverage can hide more overlapping fragments, so inspect it alongside actual GPU time.

### Shader engineering

Read the generated shader for each target backend. A source change that looks cheaper may produce identical instructions, or increase register pressure enough to reduce latency hiding. Vulkan SPIR-V, D3D bytecode and OpenGL driver compilation can make different decisions. Inspect [lit.sh](../../Runtime/shaders/lit.sh) alongside the exact variant that the capture reports. [1](https://developer.nvidia.com/blog/advanced-api-performance-shaders/) [7](https://gpuopen.com/learn/rdna-performance-guide/) [8](https://gpuopen.com/learn/occupancy-explained/) [34](https://docs.nvidia.com/nsight-graphics/UserGuide/shader-profiler.html)

| Candidate | Why it can help | Counterexample and verification |
|---|---|---|
| Move invariant work into C++ | Avoid equivalent computation per vertex or pixel | Extra uniforms, buffer reads or more variants can cost more. Compare generated instructions and bytes |
| Move a smooth term to vertices | Fewer evaluations on large triangles | Interpolation bends nonlinear lighting. Check small highlights and large terrain triangles |
| Skip a coherent expensive branch | Lanes in the same execution group can avoid work | A fragmented mask can run both paths. Compare coherent and noisy test inputs |
| Specialize the common material | Dead texture and lighting code can disappear | Too many combinations increase cache pressure and first-use hitches |
| Shorten live ranges | Reduces peak temporary state or spills | Recomputing values may increase arithmetic or loads |
| Use lower precision selectively | Can reduce bandwidth or improve packed arithmetic on supporting hardware | Some compilers promote it. Check banding, overflow, depth, normals and temporal stability |
| Replace a calculation with a lookup | Useful for expensive, smooth functions over a bounded domain | Fetch latency and filtering error can dominate. Measure at realistic cache pressure |
| Share one texture sample across consumers | Saves requests and may improve locality | Different UVs, LODs, filtering or color spaces make sharing incorrect |

**Three dangerous substitutions.** Replacing a short conditional with a mix can evaluate both expensive inputs. Replacing a square root with a squared threshold only preserves ordering in the correct domain, and squaring can overflow. Replacing implicit texture derivatives with a hardcoded mip may remove shimmering in one still image while causing it during motion. Do the algebra, inspect the compiler output and test animated routes.

**A practical shader audit.** Select one hot fragment event. Count live texture sources, sample types, dependent coordinates, light list length, derivative operations, discard paths and render targets. Build diagnostic variants that bypass one category while preserving the others as far as the compiler permits. Capture generated code for each. If a normal-map bypass also eliminates tangent reconstruction and a specular branch, label the result as a combined saving. The smallest source diff is rarely a perfectly isolated experiment.

### Texture data and cache behavior

AQUA's [channel packer](../../Runtime/include/engine/channelpack.hpp) can produce an RGBA mask texture. Its material model uses red for occlusion, green for roughness and blue for metallic. Packing helps most when the shader also samples those channels together. In [lit.sh](../../Runtime/shaders/lit.sh), look for the path that reads occlusion and surface separately. The two paths can use different gradients or material controls. Assigning the same PNG to two slots does not guarantee one texture instruction.

**Experiment.** At material preparation time, mark a fast path only if texture identity, linear interpretation, coordinates, gradients, sampler state and LOD behavior agree. Sample once and route the mask channels through the same downstream factors. Keep the two-fetch route for different scales or separate files. Compare shader assembly and a material grid under moving grazing light. If the unified sample forces an unnecessarily high-resolution AO mip, measure cache impact as well as instruction count. [1](https://developer.nvidia.com/blog/advanced-api-performance-shaders/) [2](https://developer.nvidia.com/blog/?p=71317)

A full uncompressed 4,096² RGBA8 base image is 64 MiB. A complete square mip chain is approximately 85.33 MiB, from the geometric series 1 + 1/4 + 1/16 + …. A hypothetical 8-bit-per-texel block format would take about 21.33 MiB for that chain before alignment and small-block rounding. PNG size on disk cannot tell you the GPU format. Inspect uploaded resources. Choose texture formats by signal, quality and backend support. Normal vectors, cutouts, scalar masks, color and HDR radiance have different failure modes.

Prefer offline mips for static assets. Preserve appropriate color space during filtering, normalize normal data as required by the shading model, and verify alpha coverage for cutouts. Budget anisotropic filtering where oblique surfaces show clear benefit. Track resident bytes and upload spikes separately. Streaming a perfect mip too late is still a visible defect.

## 8. Bandwidth, render targets and the frame graph

### Byte accounting

For a single-sample uncompressed texture, logical bytes ≈ width × height × bytes per texel. Multiply by layers, samples or mip factors only when applicable. A full-size copy touches a source and a destination. The table counts logical traffic, not measured DRAM transactions.

| Target or operation | 1920 × 1080 | 2560 × 1440 | 3840 × 2160 |
|---|---:|---:|---:|
| One 4-byte target, e.g. R32F | 7.91 MiB | 14.06 MiB | 31.64 MiB |
| One 8-byte RGBA16F target | 15.82 MiB | 28.13 MiB | 63.28 MiB |
| One RGBA16F read plus one write | 31.64 MiB | 56.25 MiB | 126.56 MiB |
| Two such operations per frame at 60 Hz | 3.71 GiB/s | 6.59 GiB/s | 14.83 GiB/s |

A full-resolution 4K HDR read and write counts about 132.7 MB in decimal units. At a hypothetical sustained 250 GB/s, moving every logical byte across that interface would take roughly 0.53 ms if this were the sole bottleneck. This is a scale estimate. Hardware compression, tile retention, caching, extra samples, read-modify-write and overlap can move actual traffic and time dramatically in either direction. A bandwidth figure is evidence only when the measurement scope and units match. [29](https://docs.vulkan.org/samples/latest/samples/performance/layout_transitions/README.html) [36](https://gpuopen.com/learn/rgp1-10/) [47](https://developer.apple.com/videos/play/wwdc2020/10632/) [48](https://developer.apple.com/documentation/metal/setting-load-and-store-actions/)

### Build a resource ledger

AQUA already has a [frame graph interface](../../Runtime/include/engine/graph.hpp) and [compiler](../../Runtime/src/graph.cpp). It prunes unneeded work and reuses matching transient slots after the last use. Extend reporting before replacing the graph. For every resource, export its dimensions, format, logical size, creator, first writer, last consumer, lifetime interval, slot, import/export status, clear behavior and planned reads. Separate logical resources from physical allocations.

* **Peak live bytes** is the sum of simultaneously required storage, respecting which logical resources share backing memory. It matters for residency.
* **Traffic** comes from actual access patterns, including reads, writes, resolves and copies. Two images that use one allocation at different times can still incur both passes' traffic.
* **Dependencies** determine when work can execute. A tighter memory plan may prevent useful overlap or need an aliasing transition. Compare the critical path and peak memory together.
* **Persistent history** spans frames. A graph compiler must know that the consumer may live in a subsequent frame, a different view, or a readback. A missing dependency can make a graph look faster by deleting necessary work.

A minimal reporting strategy is to add a diagnostic visitor after graph compilation that walks executable passes, enumerates reads and writes and groups resources by physical slot. Resolve imported textures and external allocations separately. The three persistent fog volumes in the lighting system are an example of memory that can be absent from a transient-only report.

### A targeted copy audit for AQUA

In [lighting.cpp](../../Runtime/src/lighting.cpp), locate the depth copy, **Scene copy**, **Behind the glass**, **Keep picture**, the bloom chain and the final LDR passes. Capture one example of a scene that creates each copy and another where it should disappear. Keep a drawing of which version of the scene each consumer needs.

| Candidate | Change to test | Correctness condition |
|---|---|---|
| Depth copy | Reuse an existing compatible sampled depth representation | Same depth convention, clear value, sample count, layout and legal simultaneous access |
| Water and glass backgrounds | Share a snapshot where both sample exactly the same scene stage | Glass that depends on water or fog must receive the later version |
| Temporal history | Rotate ownership of two compatible retained images | No consumer still needs the old image, and exposure, jitter, resize and camera cut handling remain correct |
| Post effects | Combine pointwise color operations into a pass already reading the right signal | Respect HDR versus display-referred order and neighborhood filtering |
| Bloom or shaft intermediates | Reduce size or precision selectively | No unacceptable halo, banding, fireflies or temporal instability |
| Editor selection | Skip mask and outline when empty | Runtime/editor camera state and picking behavior still match |

Reading and writing the same image within a pass is not automatically legal. A copy can be a correctness boundary. If the backend lacks a supported feedback mechanism, keep distinct resources or reorder the algorithm with a proven equivalent dependency. [19](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12) [26](https://docs.vulkan.org/spec/latest/chapters/renderpass.html) [27](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_barriers/README.html)

### Load, store and layout

When every relevant pixel is overwritten, preserving its old value can be unnecessary. When a result is never read again, storing it can be wasteful. Partial viewports, masked writes, alpha blending, depth comparisons and editor overlays invalidate simplistic assumptions. Choose clear versus discard versus load from actual dataflow. On tile-based devices, unnecessary system-memory trips can dominate. Apple explains how attachment actions and render-pass organization interact with tile memory. Khronos documents a layout-transition example where retaining known layouts matters on the tested GPU. Do not generalize its exact savings to a desktop RTX device. [26](https://docs.vulkan.org/spec/latest/chapters/renderpass.html) [29](https://docs.vulkan.org/samples/latest/samples/performance/layout_transitions/README.html) [47](https://developer.apple.com/videos/play/wwdc2020/10632/) [48](https://developer.apple.com/documentation/metal/setting-load-and-store-actions/)

Use an explicit resource-state tracker in a native backend. Track relevant subresources, stage and access scopes, queue ownership and layout or state. Vulkan execution dependencies and memory visibility serve different purposes. D3D12 transition, UAV and aliasing barriers also address different hazards. Record the dependency you need, then choose the narrowest correct mechanism. A broad all-work barrier can serialize independent work. Removing the barrier without supplying the needed visibility is a race. [19](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12) [27](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_barriers/README.html)

## 9. Lighting, shadows and atmospheric perspective

### Local lights

For many lights, brute-force shading scales roughly with shaded samples times tested lights. A clustered system introduces a build cost plus per-sample lookup and iteration over a shorter list. Grouping by screen region and depth helps when unrelated surfaces project onto the same tile. Normal-aware rejection can remove additional impossible contributions, with special handling for two-sided shading, normal maps and translucent surfaces. The foundational clustered shading paper covers the grouping strategy. [37](https://diglib.eg.org/items/6342d4d6-5220-4376-a5c6-a153058f4a3c)

Instrument the current implementation first. Collect mean, p95 and maximum light counts per occupied cluster, a histogram of lights touching many bins, list memory, overflow frequency and shader time. A few enormous lights can dominate every cluster. Try a short global list for these and local lists for the rest. Use an explicit policy for overflow. Clipping the list without a fallback causes flickering lights when the camera moves.

**Break-even example.** Suppose a list build and lookup together consume 0.45 ms, and the previous light evaluation pass takes 1.8 ms. The candidate must eliminate more than a quarter of that original work just to break even if all costs are exposed. A scene with two local lights may deserve a simpler path. Compare against a dense interior, a sparse exterior and mixed transparent geometry.

### Cascaded shadows

AQUA labels sun cascade views, lamp shadows, rain cover and light through glass. Split cost into caster enumeration on the CPU, shadow map rasterization on the GPU and filtering in receivers. One optimization rarely improves all three. The split-frustum literature motivates allocating detail according to the viewer's needs, while filtering techniques address sampling artifacts. [43](https://developer.nvidia.com/gpugems/gpugems/part-ii-lighting-and-shadows/chapter-11-shadow-map-antialiasing) [44](https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-10-parallel-split-shadow-maps-programmable-gpus)

1. Record each cascade's caster counts, rendered area, update frequency, atlas region and CPU/GPU timings. Separate compute work sharing the first sun view.
2. Tighten caster bounds against the receiver region extruded toward the light. A caster outside the camera frustum can still shadow a visible receiver.
3. Evaluate shadow-specific LODs. A simpler solid proxy can destroy leaf gaps or bridge openings. Inspect shadows in motion under low sun.
4. Reuse static regions only while the light transform, snapped projection, contributing geometry and relevant material state remain valid. Include wind, skinning, time of day, destruction, streaming, changed alpha masks and atlas relocation.
5. Evaluate filter footprint and sample placement. Coarser filtering may flicker on thin shadows. Reduce samples only where history or lower spatial frequency can conceal the error.
6. Recheck volumetric lighting and reflections. A shadow map is frequently consumed by more than the main opaque material pass.

A useful dashboard shows cached, redrawn and invalidated cascades per frame, the top invalidation reasons and total shadow cost including maintenance. A fixed camera benchmark that reuses everything should never be the sole basis for a moving open-world decision.

### Froxel fog and light beams

AQUA's `fillAir` allocates two light history volumes and an integrated volume in RGBA16F. The dimensions are 80L × 45L × 32L for quality level L. The following numbers come from the source, assuming eight bytes per cell, one mip and no driver padding. They exclude other atmospheric resources.

| L | Dimensions | Cells | One volume | Three volumes |
|---|---|---:|---:|---:|
| 1 | 80 × 45 × 32 | 115,200 | 0.88 MiB | 2.64 MiB |
| 2 | 160 × 90 × 64 | 921,600 | 7.03 MiB | 21.09 MiB |
| 3 | 240 × 135 × 96 | 3,110,400 | 23.73 MiB | 71.19 MiB |

Moving from level 2 to 3 multiplies the number of cells by 3.375. This is not a prediction of GPU milliseconds. Look at [cs_air.sc](../../Runtime/shaders/cs_air.sc), [cs_airsum.sc](../../Runtime/shaders/cs_airsum.sc) and the separate screen composite. Light injection works over a volume. Integration uses 8 × 8 XY groups and loops through depth. Higher Z resolution increases the sequential work within a column. The final composite also depends on the output dimensions. For related production designs see the Frostbite volumetric lighting and Horizon cloud presentations. [38](https://advances.realtimerendering.com/s2015/index.html)

**First experiment.** Hold XY at 240 × 135 and compare 64 and 96 slices with the same physical depth interval and corrected mapping. A 64-slice choice reduces logical cell count by one third and the three volumes to about 47.46 MiB. Then hold 96 slices and reduce XY to 160 × 90. That produces about 31.64 MiB for all three. Time injection, accumulation and composite separately. Check thin beams and depth edges before concluding that either option is worthwhile.

**Second experiment.** Count light and shadow evaluations per cell. Skip cells only when the entire contributing interval is provably negligible. An empty screen pixel does not imply an empty volume between the eye and the surface. For early termination, bound the remaining radiance contribution, including intense light sources. Avoid an aggressive transmittance cutoff that deletes bright headlights in dense fog.

**Third experiment.** Reproject a validated history and stagger expensive samples. Record rejection reasons for off-screen coordinates, invalid depth, changed density, moving lights, shadow invalidation and camera cuts. Reduce history weight during disocclusion and fast exposure changes. Check a camera crossing a doorway, moving headlights, sunrise, lightning, an abrupt cut and a static view. A temporal algorithm that only works on still captures is unsuitable here.


## 10. Water, reflections, particles and transparency

### Water is several workloads

AQUA can render a mirrored water view, create an HDR scene copy and run water shading in addition to the opaque scene. The CPU may also update waves, contacts and foam. Place markers around each stage. A water-disabled comparison may remove a reflection camera, change visibility, eliminate a copy and alter temporal behavior simultaneously. It measures the upper bound for a feature package. To choose a patch, isolate each component in turn.

| Probe | Keep fixed | Compare |
|---|---|---|
| Reflection view | Main camera, water surface and sampling | Full versus half linear dimensions, refresh policy, object exclusions |
| Wave simulation | Mesh and material | Hold the simulation output constant while repeating draws |
| Water geometry | Optical model and simulation data | Projected tessellation error, horizon extent, vertex count |
| Optical shading | Water coverage | Refraction, transmittance, planar fetches and screen-space rays independently |
| Shoreline effects | Coast shape and camera | Wetness update area, active foam tiles and spray overdraw |
| Scene copy | Exact visible input stage | Existing full copy versus reuse or a legal smaller snapshot |

Use the physical scale of the waves to divide work. Geometry must carry waves that visibly change silhouettes. Subpixel ripples are usually better represented in filtered shading. This separation is a useful lesson from GPU Gems' water chapter. In an FFT implementation, profile spectrum evolution, each transform dimension, transposes, normal generation, foam and upload independently before changing grid size. A two-dimensional transform on an N × N grid has work proportional to N² log N for typical FFT methods. Halving N from 512 to 256 gives a nominal work ratio of about 0.222, ignoring implementation details and other stages. That is not a forecast of the whole ocean cost. [46](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-1-effective-water-simulation-physical-models)

Reduce high-frequency reflections only where the material and projection permit it. A rough surface can tolerate reduced spatial detail, while a calm lake reflecting a treeline exposes instability immediately. Reusing an old reflection needs a camera and scene validity test. Record reflection age, distance to shore, camera rotation and sun changes. Update immediately after a teleport or large visibility change. Preserve a stable fallback for off-screen or newly revealed regions.

Stochastic screen-space reflections are worth studying for a separate experiment. Classify reflective tiles, limit work using roughness and confidence, traverse a suitable depth hierarchy, then reconstruct or filter where needed. Count ray steps and rejected hits, classify failed rays and inspect missing off-screen information. A faster ray phase that adds a more expensive denoiser may be a loss. The AMD reference is an example of a complete approach with specific feature requirements. It is not a drop-in replacement for every bgfx backend. [45](https://gpuopen.com/fidelityfx-sssr/)

### Particles, spray, glass and overdraw

The most useful size metric for spray is often the sum of covered pixels across layers. A few large soft sprites near the camera can be worse than thousands of distant points. Record coverage, overlapping layers, fragment cost and blend traffic. Use a coverage heatmap and a separate pass where all sprites output a constant but retain the same raster area.

* Trim empty space from sprite cards where it saves enough texture work. Keep bounds stable under animation.
* Fade tiny or fully obscured particles with an energy-aware policy. Reducing the number without adjusting opacity can unexpectedly change brightness.
* Test half-resolution rendering for low-frequency smoke or distant spray. Compare depth-aware composite cost with the fill saved. Keep thin splashes and hard silhouettes on a higher-resolution path.
* For sorted transparency, group carefully within regions where the compositing error is acceptable. Weighted blended order-independent transparency is an approximate alternative with bounded storage, extra target writes and a resolve. It is a poor automatic choice for refractive glass or layers whose exact colors matter. [33](https://jcgt.org/published/0002/02/09/)
* Avoid stacking multiple full-scene copies for nearby transparent effects unless their inputs differ. Inspect the graph before and after each change.

## 11. Edge decals and displaced damage

This is a good test of how optimization choices change with viewing distance. The [projector shader](../../Runtime/shaders/lit.sh) reconstructs the receiver position from depth, checks local bounds and applies edge shading. The [stone profile](../Spall/index.html) adds fine-scale relief to damaged surfaces. It evaluates a procedural field at a starting point, at a shifted point, and at neighboring locations to derive a slope. A large number of noise evaluations can survive even for areas with little final color contribution. Inspect generated code and shader samples before assigning individual instruction costs.

### Separate four effects

| Cost | Diagnostic | Candidate |
|---|---|---|
| Projector coverage | Render a coverage count per pixel and correlate it with projected rectangle area | Tighter placement, conservative screen scissor, distance cutoff, rejection of entirely invisible strips |
| Procedural fracture field | Retain depth reconstruction and masking, replace the field with a sampled reference | Prebaked tileable height and slope atlas with per-instance phase, scale and orientation |
| Real fracture mesh | Draw the displaced mesh with a simple material and no detail strips | Asset-side simplification, coarser fracture LOD, shadow-specific proxy, indexed geometry where beneficial |
| Lost mesh sharing | Draw multiple objects with a common baked variant and compare to unique seeds | Cache a small set of structural variants and vary fine material detail per instance |

The existing [fracture generator](../../Runtime/include/engine/fracture.hpp) recursively splits near strips, displaces the mesh and rebuilds shading information. The operation runs at bake time. Optimizing its C++ noise or allocation loops improves editor responsiveness. Reducing its output complexity or increasing output reuse can improve runtime GPU performance. Record those two goals separately.

### An evidence-driven damage pipeline

**Near the camera.** Preserve real chips where the negative space and silhouette are visible. Keep surface relief where it adds measurable shading detail. Profile whether the displaced surface is being shaded twice for the same effect. If a fracture already contributes a deep slope, the additional virtual normal can exaggerate darkness or shimmer.

**Mid-distance.** Choose a simplified damaged mesh using silhouette error. Preserve important boundaries and UV seams. Use a lower-frequency normal and cavity representation. Test the cost of retaining the high-frequency parallax branch. If neighboring strip pixels reconstruct almost identical parallax, reduce its contribution gradually.

**Far away.** Return to the undamaged mesh when projected silhouette error and shadow error fit the selected threshold. Preserve broad color and roughness variation in an ordinary material or baked mask. A single tiny visible patch can otherwise keep a whole projector draw alive. Material changes can break instancing, so put variation in the existing instance payload where compatible.

**Asset cache design.** Key a structural variant by source mesh content, bake algorithm version, relevant metric scale or deformation, strip transforms and dimensions, damage, depth, seed and all inputs that affect generated attributes. Translation alone should not multiply the cache when geometry is object-relative. Mirroring and shear need explicit policy. A cache entry with identical positions but different baked vertex colors may require a separate appearance stream. Check the collision asset separately. The current editor bake does not author new colliders.

### Why these particular experiments matter

From [the stored runs](../Fracture/runs.txt), the pier went from 24 to 3,960 reported color triangles including the floor. GPU time rose from about 1.203 to 1.272 ms. The stairs went from 72 to 30,890 and from about 1.100 to 1.381 ms. Almost all the original frame cost remains when the damage geometry disappears. Dividing total milliseconds by total triangles would therefore give a nonsensical marginal triangle price. Even the delta combines extra views, changed draw count, different normals and altered coverage. Some runs overlapped Studio compilation.

The earlier [12-triangle relief comparison](../EdgeRelief/index.html) showed a small difference between shader-only and real bevels in a single-object test. The next useful stress scene is a street of repeated damaged assets at 1, 16, 64 and 256 visible copies. Cross two axes: one shared structural mesh versus unique seeds, and detailed versus simplified shading. Also run a constant-total-screen-area test. This distinguishes geometry scaling from pixel scaling. Keep the same camera path, sun and visible-object list across each pair.

## 12. Post-processing and reconstruction

### Bloom

AQUA creates a chain of half-dimension RGBA16F targets and downsamples then upsamples. [fs_down.sc](../../Runtime/shaders/fs_down.sc) uses a four-sample filter. The sum of pixel counts of a complete downsample chain starting at half linear resolution approaches one third of full resolution. This says nothing by itself about the read cost of multiple taps, the upsample reconstruction, or synchronization between levels.

Test the first threshold/filter stage, intermediate reductions and reconstruction independently. A single-pass downsampler such as AMD SPD can generate several mip levels in one compute dispatch using a specialized distribution of work. Compare it with the existing sequence, including the cost of unordered access, synchronization, edge handling and the remaining reconstruction. Verify odd sizes, 1-pixel dimensions, bright subpixel emitters and HDR outliers. The reference's supported formats and shader requirements must match the chosen backend. [39](https://gpuopen.com/fidelityfx-spd/)

### Dynamic resolution, temporal reconstruction and VRS

These techniques reduce different costs.

| Technique | Can reduce | Can remain expensive |
|---|---|---|
| Internal resolution scaling | Raster samples, many pixel shaders, some targets | Shadow maps, fixed-size simulation, command submission, final upscale |
| Temporal reconstruction | Base shading resolution for a given perceived detail | Motion vectors, history management, disocclusion and reconstruction |
| Variable-rate shading | Fragment shader invocations where coarse shading is legal | Geometry, some raster and memory operations, compute workloads, rate-map generation |
| Half-resolution individual effects | Work and storage for the selected pass | Depth-aware upsample, thin features and edge treatment |

A scale of 0.77 covers approximately 59.3% of full-size pixels. A scale of 0.67 covers 44.9%. Neither implies a proportional change in frame time. Fixed workloads, upsampling and changed LOD choices limit the gain. Always log actual internal dimensions, including rounding and any minimum sizes.

A stable controller needs delayed timing awareness, bounded steps, a dead band and a policy for invalid samples. Treat camera cuts, resize and shader compilation deliberately. Repeatedly adjusting resolution in response to stale samples can oscillate. If GPU time barely responds at two neighboring scales, hold the resolution and investigate a fixed workload. AQUA already includes an adaptive scale selection path. First compare its response with fixed settings. [lighting.cpp](../../Runtime/src/lighting.cpp)

For temporal reconstruction inspect motion vectors on foliage, water, sky, transparent materials, skinned characters and displaced meshes. Check whether jitter is represented consistently, whether history uses previous valid dimensions and whether exposure is handled in the same space. Identify surfaces with unreliable motion and adjust confidence locally. Use clips, not just stills, to reveal trails, boiling and detail loss.

VRS can be useful on broad, slowly changing, expensive material regions. Query the actual supported rates and tier. Keep thin silhouettes, rapidly changing specular detail, foliage masks, text and high-contrast UI at a safe rate. Include the cost of generating and transitioning a rate image. Review shader operations that assume per-pixel evaluation or derivatives. A rate of 2 × 2 is not a promise of four times the frame rate. [16](https://learn.microsoft.com/en-gb/windows/win32/direct3d12/vrs) [40](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/variable-shading/)

## 13. Compute, synchronization and backend choices

### Compute group design

A dispatch with 64 threads per group can have very different spatial behavior at 64 × 1, 8 × 8 and 4 × 4 × 4. Match the shape to the memory layout and neighborhood. For a row-major texture, adjacent X coordinates are often a good starting point. For volume work, include the cost of loading neighboring slices. Test group shapes on both target architectures. Compare registers, shared memory, active waves, cache counters, bandwidth and elapsed time. [1](https://developer.nvidia.com/blog/advanced-api-performance-shaders/) [8](https://gpuopen.com/learn/occupancy-explained/) [9](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-optimization_and_best_practices/)

For a radius-one stencil, an 8 × 8 output tile with a full one-pixel apron needs 100 source positions for 64 outputs. A 16 × 16 tile needs 324 for 256. Larger groups improve the geometric reuse ratio but can allocate more shared memory, restrict residency and create a longer tail. Hardware texture caches may already supply most reuse. Benchmark the simple implementation first.

Group synchronization must be reached by every participating lane according to the shading language's rules. Threads outside an odd-sized image should use masked loads and stores when other lanes still require a shared barrier. Avoid a divergent return before such a barrier. A workgroup barrier is not a device-wide synchronization primitive. Algorithms requiring global completion need a correct inter-dispatch dependency or a proven specialized protocol.

**Compaction.** A global atomic per survivor is a useful baseline. If contention is measured, try counting per wave or group, reserving one range and scattering with local prefix offsets. A parallel append can reorder results. Preserve draw order for blended work and reproducible seeds. A stable prefix scan costs more operations and storage, which may be appropriate for correctness. Compare sparse and dense inputs and test overflow. [1](https://developer.nvidia.com/blog/advanced-api-performance-shaders/) [22](https://docs.vulkan.org/samples/latest/samples/performance/multi_draw_indirect/README.html)

### Asynchronous compute

The goal is to shorten the exposed critical path. A second queue is only a way to express independent work. Graphics and compute can contend for shader cores, memory, caches and power. Two bandwidth-limited tasks may finish more slowly together. Measure graphic and compute durations in isolation and concurrently, then compare actual frame completion. [11](https://gpuopen.com/learn/concurrent-execution-asynchronous-queues/) [15](https://devblogs.microsoft.com/pix/timing-captures-new/) [17](https://devblogs.microsoft.com/pix/gpu-captures/)

Example with hypothetical durations: an independent 2 ms compute task and 5 ms graphics task cost 7 ms if serialized. Ideal overlap would take 5 ms. If contention stretches them to 3.2 and 6.4 ms, and a final wait adds 0.4 ms, the result is 6.8 ms. A more complex schedule has bought just 0.2 ms. If the graphics pass needs the compute result after its first millisecond, even that estimate can be optimistic.

In AQUA start with a dependency diagram. Current fog lighting consumes lights and shadows. Its integrated result feeds compositing. Plant selection must complete before its indirect consumers. If a task has no independent interval, expressing it on another queue cannot create one. Native queue manipulation behind bgfx can violate its resource tracking. Confirm the selected backend exposes the required scheduling mechanism or treat the proposal as backend work.

### API-specific pitfalls

| Backend | Investigate | Avoid |
|---|---|---|
| D3D11 | Driver submission, resource hazards, blocking maps, query availability and update strategy | Synchronous query polling in a loop and assuming D3D12 scheduling controls exist |
| D3D12 | Queue timing, transition and UAV barriers, descriptor lifetime, PSO preparation, indirect arguments [14](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/timing) [18](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/indirect-drawing) [19](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12) | Using a fence on every draw or writing descriptors still consumed by another frame |
| Vulkan | Pool ownership, pipeline cache, descriptor churn, known layouts and narrow dependencies [20](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_cache/README.html) [23](https://docs.vulkan.org/spec/latest/chapters/cmdbuffers.html) [24](https://docs.vulkan.org/guide/latest/pipeline_cache.html) [25](https://docs.vulkan.org/spec/latest/chapters/descriptorsets.html) [27](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_barriers/README.html) [28](https://docs.vulkan.org/samples/latest/samples/performance/descriptor_management/README.html) [29](https://docs.vulkan.org/samples/latest/samples/performance/layout_transitions/README.html) | Treating a command buffer boundary as a memory dependency |
| OpenGL through bgfx | Driver-specific shader compilation, implicit synchronization, transfer and readback behavior | Assuming the same shader source produces identical machine code and timing |
| Metal or tile-based target | Attachment lifetimes, memoryless opportunities, pass boundaries, tile traffic [47](https://developer.apple.com/videos/play/wwdc2020/10632/) [48](https://developer.apple.com/documentation/metal/setting-load-and-store-actions/) | Preserving transient data across passes that never consume it |

## 14. Architectural alternatives and when to stop

A full renderer rewrite is justified only by a measured structural limit. Compare an incremental path with the alternative using identical scenes, lighting quality, motion and hardware.

**Forward with clustered light lists.** A reasonable candidate when light evaluation dominates and many lights cover limited regions. Retains flexibility for material-specific shading. Cost depends on list lengths and shading overdraw. Measure lists, not just light count. [37](https://diglib.eg.org/items/6342d4d6-5220-4376-a5c6-a153058f4a3c)

**Deferred shading.** Can avoid repeated expensive shading of hidden surfaces and simplify access to surface attributes. Large G-buffers introduce attachment traffic and complex material, MSAA and transparency decisions. First estimate bytes at target resolutions, including reads by lighting and post effects. A renderer with an already effective prepass may gain less than expected.

**Visibility buffer.** Store a compact reference to visible primitives and reconstruct material inputs later. The JCGT work is a valuable starting point for the trade between visibility storage and deferred attribute access. A credible prototype must solve material coherence, derivatives, deformed geometry, alpha masks, primitive identity and vertex fetching. Measure reconstruction and material evaluation together. Do not compare only the visibility pass against a complete forward frame. [32](https://jcgt.org/published/0002/02/04/paper.pdf)

**Geometry virtualization.** Dense geometry compression, meshlet selection and streaming can address larger asset sets. They introduce metadata, residency, decompression, selection and fallback requirements. The fracture test alone cannot justify that engineering cost. First try an offline simplified LOD and measured reuse of damaged variants. [9](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-optimization_and_best_practices/) [10](https://gpuopen.com/learn/problem_increasing_triangle_density/)

**Stop conditions.** Stop a line of work when its upper bound is beneath measurement noise, the resource it targets is not limiting, the quality trade is unacceptable, or an optimization only transfers the cost to a more critical stage. Record rejected trials with their settings. AQUA's previous negative results are some of its most useful evidence.

## 15. Ranked implementation and validation plan

The order below is a recommendation under uncertainty. It prioritizes measurement quality, the historical Forest profile and low-risk changes in active paths. It does not assign invented millisecond savings.

| Priority | Experiment | Primary metric | Reject or revise if |
|---|---|---|---|
| 0 | Match delayed GPU IDs to route frames and label every important view | Valid unique samples, low profiler overhead | IDs cannot be mapped reliably or timing changes the ranking |
| 1 | Fixed-scale route matrix plus A/A noise floor | End-to-end GPU p50 and frame p95 | Runs disagree owing to streaming, pacing or scene drift |
| 2 | Tighter forest cards and coverage-only depth data | Depth and material time combined | New holes, unstable view blends or shadow changes appear |
| 3 | Audit ORM sampling and common material variants | Texture requests and material time | Gradients differ or pipeline hitches offset the gain |
| 4 | Independent fog XY and Z controls in a diagnostic build | Injection, integration and composite GPU time | Banding, leaking light or temporal trails exceed reference |
| 5 | Water reflection and full-size copy audit | Reflection and copy time, actual memory traffic | Background ordering or disocclusions break |
| 6 | Shadow caster LOD and invalidation audit | Cascade and receiver time | Low sun, wind, animated casters or streaming cause stale shadows |
| 7 | Fractured asset reuse and projected-error LOD | Draws, shadow work, full GPU time | Repetition is obvious or outlines pop |
| 8 | GPU-driven selection or improved compaction for a measured dense case | Full pass chain and CPU idle gaps | Savings disappear in ordinary scenes or ordering changes |
| 9 | Conditional SPD, VRS, async compute or meshlet prototypes | End-to-end GPU and delivered frame distributions | Backend reach is too narrow or simpler changes provide the same benefit |

### Suggested regression gates

* Keep the same render path, scene, camera, scale and animation schedule across the A/B pair unless the changed item is the experiment.
* Decide in advance how much image difference is acceptable. For a behavior-preserving packet refactor, start with exact or near-exact output. For LOD or temporal changes, compare a reference clip and inspect transition frames, depth and shadow masks separately.
* Require a consistent gain across repeated blocks that is larger than A/A drift. For example, a team might choose the larger of 0.10 ms and twice its measured block-to-block variation for a complex architectural change. This is an example policy. A tiny low-risk fix or a hitch reduction deserves different criteria.
* Report peak memory, shader and pipeline counts, upload bytes and bake time for changes that trade one budget for another.
* Preserve fallback and rollback paths until affected backends pass. Repeat representative tests with the profiler disabled. Keep a negative-results log.
* Tag every chart as new measurement, historical measurement, derived calculation or hypothesis. Keep the raw samples with the build manifest.

### First three pull requests I would prepare

**1. Timing data quality.** Add a capture exporter next to the existing Studio timing code, a bounded submission-to-route map, a clear warmup flag, view type and frame-ID columns, plus counters for invalid and missing samples. Keep file I/O outside the timed interval. Start with the [capture sheet](measurements.csv). The [C++ helper](timing.hpp) is a standalone starting point with synthetic tests. It has not been wired into the engine.

**2. One Forest intervention.** Add a debug overlay showing card area, projected opaque coverage and selected atlas paths. Select the most expensive atlas group, change its geometry or coverage representation and rerun the documented route. Compare texture reads and GPU time at 1080p and 4K. If the current capture refutes the old ranking, follow the current capture.

**3. One non-Forest intervention.** For the heaviest secondary route, test either independent froxel dimensions, legal snapshot reuse, or fracture LOD. Pick the one with the largest measured exposed cost. Submit one isolated optimization with a screenshot pair, a short motion clip or frame sequence, a manifest and paired block results.

## 16. Evidence and reproducibility

### AQUA evidence index

| Evidence | What it establishes | What it cannot establish |
|---|---|---|
| [Triangle study](../Triangle-rendering/README.md) and [reproduction guide](../Triangle-rendering/Reproduce.md) | Historical workload structure and test setup | Current device behavior on an arbitrary build |
| [Forest](../Triangle-rendering/Forest.md) | Resolution sensitivity and earlier pass breakdown | How much a new shader will save |
| [Vegetation](../Triangle-rendering/Vegetation.md) | A material pass improvement with inconsistent whole-frame results at one configuration | A universal benefit for every backend |
| [Culling](../Triangle-rendering/Culling.md) | Scene-dependent benefits and visibility checks | Guaranteed gains in an open landscape |
| [Trial history](../Triangle-rendering/Implementation.md) | Counter reductions that sometimes failed the full test | A reason to reject the technique in every future workload |
| [Batching runs](../DecalBatch/runs.txt) | Submission and GPU costs for twelve strips | Scaling to a city of decals |
| [Shader relief](../EdgeRelief/runs.txt) and [real bevels](../Bevel/runs.txt) | Different representations at controlled camera distances | Relative performance for arbitrary assets |
| [Stone profile](../Spall/index.html) and [displacement](../Fracture/index.html) | The practical cost of a combined visual change | Isolated costs of each shader or mesh operation |

### Using the companion files

The timing tests use synthetic timestamp values and the actual bgfx stats type. From the repository root in an x64 Visual Studio developer shell, create a scratch directory and run the following. Build without NDEBUG so assertions execute.

```powershell
New-Item -ItemType Directory -Force build/gpuresearch
cl /nologo /std:c++20 /EHsc /O2 /IThirdParty\bgfx\include /IThirdParty\bx\include /Fobuild\gpuresearch\test.obj /Febuild\gpuresearch\test.exe Docs\GPU-Performance\timing_test.cpp
./build/gpuresearch/test.exe
```

The example stores one measurement per frame ID for one bounded run. Reserve enough space before the run or replace the map with preallocated storage if allocation jitter matters. Process per-view rows separately. The CSV is a header-only schema. Use empty fields for unavailable metrics, never substitute zero for missing time. Keep a separate manifest for the route, build flags, display mode and test procedure.

### Research boundaries

This is a technical synthesis of selected vendor documentation, API specifications, papers, engine guides and local measurements. It is not a systematic review of every published technique. Older GPU Gems and engine-manual examples are used for durable concepts and historical algorithms. Their hardware-specific performance claims are not treated as contemporary forecasts. The external references below are linked at the point of use by number. Check device capabilities, pinned library versions and actual compiled shaders before adopting any recommendation.

## 17. Annotated external references

1. [NVIDIA — Advanced API Performance, Shaders](https://developer.nvidia.com/blog/advanced-api-performance-shaders/) — Check memory access patterns, uniformity, occupancy tradeoffs and group organization against shader samples.

2. [NVIDIA — Advanced API Performance, Descriptors](https://developer.nvidia.com/blog/?p=71317) — Use to review descriptor indexing, binding density and resource management on NVIDIA hardware.

3. [NVIDIA GPU Gems — Efficient Occlusion Culling](https://developer.nvidia.com/gpugems/gpugems/part-v-performance-and-practicalities/chapter-29-efficient-occlusion-culling) — Historical treatment of visibility queries, CPU stalls and latency hiding. Apply its scheduling lessons to modern conservative tests.

4. [NVIDIA — Vulkan Dos and Don’ts](https://developer.nvidia.com/blog/?p=14696) — Practical advice on pipeline creation, memory allocation, synchronization and debug labels.

5. [NVIDIA — Advanced API Performance, CPUs](https://developer.nvidia.com/blog/advanced-api-performance-cpus/) — Connects CPU-side API choices to queue utilization and pipeline preparation.

6. [NVIDIA — Peak-Performance-Percentage Analysis Method](https://developer.nvidia.com/blog/the-peak-performance-analysis-method-for-optimizing-any-gpu-workload/) — A method for locating throughput limits and distinguishing active-cycle utilization from total elapsed time.

7. [AMD GPUOpen — RDNA Performance Guide](https://gpuopen.com/learn/rdna-performance-guide/) — Architecture-specific guidance for pipeline management and GPU workload design. Revalidate on other vendors.

8. [AMD GPUOpen — Occupancy Explained](https://gpuopen.com/learn/occupancy-explained/) — Explains resident waves, latency hiding and the limits of occupancy as a goal.

9. [AMD GPUOpen — Mesh Shader Optimization and Best Practices](https://gpuopen.com/learn/mesh_shaders/mesh_shaders-optimization_and_best_practices/) — Guidance on mesh shader group size, output limits and work distribution.

10. [AMD GPUOpen — Solving the Dense Geometry Problem](https://gpuopen.com/learn/problem_increasing_triangle_density/) — A study of dense geometry representation, quantization and precision choices.

11. [AMD GPUOpen — Leveraging Asynchronous Queues for Concurrent Execution](https://gpuopen.com/learn/concurrent-execution-asynchronous-queues/) — Useful for identifying independent queue work and understanding contention.

12. [AMD GPUOpen — Unreal Engine Performance Guide](https://gpuopen.com/learn/unreal-engine-performance-guide/) — Transferable guidance on repeatable benchmarking, fixed steps and isolating GPU limits.

13. [AMD GPUOpen — Radeon GPU Profiler](https://gpuopen.com/rgp/) — Reference for supported profiling workflows, event analysis and wave occupancy.

14. [Microsoft Learn — D3D12 Timing](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/timing) — Primary reference for per-queue timestamp frequency and CPU/GPU clock calibration.

15. [Microsoft PIX — Timing Captures](https://devblogs.microsoft.com/pix/timing-captures-new/) — Use when the interaction of queues, CPU threads, present and time is the question.

16. [Microsoft Learn — Variable-Rate Shading](https://learn.microsoft.com/en-gb/windows/win32/direct3d12/vrs) — Feature tiers, shading-rate sources, combiners and per-draw or regional controls.

17. [Microsoft PIX — GPU Captures](https://devblogs.microsoft.com/pix/gpu-captures/) — Explains event inspection, timing interpretation and how replay differs from concurrent execution.

18. [Microsoft Learn — Indirect Drawing](https://learn.microsoft.com/en-us/windows/desktop/direct3d12/indirect-drawing) — Defines the D3D12 command signature and the contents of argument buffers.

19. [Microsoft Learn — D3D12 Resource Barriers](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12) — Primary reference for transition, aliasing and UAV synchronization requirements.

20. [Khronos Vulkan Samples — Pipeline Management](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_cache/README.html) — A reproducible example of pipeline preparation and reuse.

21. [Khronos Vulkan Samples — Constant Data](https://docs.vulkan.org/samples/latest/samples/performance/constant_data/README.html) — Compares ways to deliver per-draw information. Retest the alternatives on target devices.

22. [Khronos Vulkan Samples — GPU Rendering and Multi-Draw Indirect](https://docs.vulkan.org/samples/latest/samples/performance/multi_draw_indirect/README.html) — Illustrates GPU-side draw generation and indirect submission.

23. [Khronos Vulkan Specification — Command Buffers](https://docs.vulkan.org/spec/latest/chapters/cmdbuffers.html) — Normative recording, lifecycle and synchronization rules for native Vulkan implementations.

24. [Khronos Vulkan Guide — Pipeline Cache](https://docs.vulkan.org/guide/latest/pipeline_cache.html) — Explains the role of reusable pipeline cache objects alongside application-level caches.

25. [Khronos Vulkan Specification — Descriptor Sets](https://docs.vulkan.org/spec/latest/chapters/descriptorsets.html) — Normative descriptor layout, binding, update and lifetime details.

26. [Khronos Vulkan Specification — Render Pass](https://docs.vulkan.org/spec/latest/chapters/renderpass.html) — Attachment use and rendering scope rules that constrain copy removal and pass fusion.

27. [Khronos Vulkan Samples — Using Pipeline Barriers Efficiently](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_barriers/README.html) — Demonstrates why the placement and scope of dependencies matter for overlap.

28. [Khronos Vulkan Samples — Descriptor and Buffer Management](https://docs.vulkan.org/samples/latest/samples/performance/descriptor_management/README.html) — A worked example of descriptor reuse and buffer suballocation.

29. [Khronos Vulkan Samples — Layout Transitions](https://docs.vulkan.org/samples/latest/samples/performance/layout_transitions/README.html) — Case study on known layouts and the bandwidth implications of transitions on tile hardware.

30. [Godot documentation — Optimizing 3D Performance](https://docs.godotengine.org/en/stable/tutorials/performance/optimizing_3d_performance.html) — Engine-level guidance on visibility, scene organization and content costs.

31. [Unity 2018.3 manual — Optimizing Graphics Performance](https://docs.unity3d.com/2018.3/Documentation/Manual/OptimizingGraphicsPerformance.html) — Historical guide to bottleneck experiments, especially resolution and geometry tests. Ignore old device-specific budgets.

32. [Burns and Hunt — The Visibility Buffer, JCGT](https://jcgt.org/published/0002/02/04/paper.pdf) — Research alternative to storing a full material G-buffer. Read alongside the cost of attribute reconstruction.

33. [McGuire and Bavoil — Weighted Blended Order-Independent Transparency, JCGT](https://jcgt.org/published/0002/02/09/) — Bounded-memory approximate transparency for effects where exact layer composition is unnecessary.

34. [NVIDIA Nsight Graphics — Shader Profiler](https://docs.nvidia.com/nsight-graphics/UserGuide/shader-profiler.html) — Explains sampled shader analysis for shader-limited work.

35. [NVIDIA Nsight Graphics — GPU Trace Overview](https://docs.nvidia.com/nsight-graphics/UserGuide/gpu-trace-overview.html) — Describes GPU unit metrics, trace collection and range selection.

36. [AMD GPUOpen — RGP Cache Counters](https://gpuopen.com/learn/rgp1-10/) — Explains the cache metrics introduced in RGP 1.10. Match counter availability to the actual GPU.

37. [Olsson, Billeter and Assarsson — Clustered Deferred and Forward Shading](https://diglib.eg.org/items/6342d4d6-5220-4376-a5c6-a153058f4a3c) — Primary paper on grouping visible samples to reduce light evaluations.

38. [Advances in Real-Time Rendering, SIGGRAPH 2015 — Course materials](https://advances.realtimerendering.com/s2015/index.html) — Production examples include Hillaire on volumetric lighting in Frostbite and Schneider on Horizon clouds.

39. [AMD FidelityFX — Single Pass Downsampler](https://gpuopen.com/fidelityfx-spd/) — Reference design for generating multiple mip levels in a compute pass.

40. [AMD FidelityFX SDK — Variable Shading](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/variable-shading/) — Example of a content-adaptive shading rate algorithm. Include the classification pass in any budget.

41. [bgfx — Internals](https://github.com/bkaradzic/bgfx/blob/master/docs/internals.rst) — Upstream notes on the render thread, encoder ownership and sorting. Confirm behavior against the vendored revision.

42. [bgfx — API Reference](https://bkaradzic.github.io/bgfx/bgfx.html) — Public interface for stats, resource creation, frame advance and draw submission.

43. [NVIDIA GPU Gems — Shadow Map Antialiasing](https://developer.nvidia.com/gpugems/gpugems/part-ii-lighting-and-shadows/chapter-11-shadow-map-antialiasing) — Explains filtering, sample placement and edge quality tradeoffs.

44. [NVIDIA GPU Gems 3 — Parallel-Split Shadow Maps on Programmable GPUs](https://developer.nvidia.com/gpugems/gpugems3/part-ii-light-and-shadows/chapter-10-parallel-split-shadow-maps-programmable-gpus) — Background for cascade placement and allocating shadow detail by depth.

45. [AMD FidelityFX — Stochastic Screen Space Reflections](https://gpuopen.com/fidelityfx-sssr/) — A reference for ray classification, depth traversal, reconstruction and backend requirements.

46. [NVIDIA GPU Gems — Effective Water Simulation from Physical Models](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-1-effective-water-simulation-physical-models) — Describes splitting large-scale geometric waves from fine surface detail.

47. [Apple WWDC20 — Optimize Metal Performance for Apple Silicon Macs](https://developer.apple.com/videos/play/wwdc2020/10632/) — Examines tile-oriented rendering, pass organization and parallel encoding.

48. [Apple Metal — Setting Load and Store Actions](https://developer.apple.com/documentation/metal/setting-load-and-store-actions/) — Primary guidance on the preservation or disposal of attachment contents.
