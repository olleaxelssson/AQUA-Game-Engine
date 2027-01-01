# How C++ engines drive the GPU, and what AQUA should take from each
### Research report 6 · Rendering architecture in open-source C++ engines (plus Unreal, from its documentation) · January 2027

**Method.**
- For each open-source engine, I cloned the repository at the revision named below and read the files I link to.
- **Every file link is a permalink to that exact revision,** so it keeps pointing at the code described even after the engine changes. Each engine also has a link to its whole repository.
- Unreal Engine's source is only available under Epic's EULA, behind a GitHub account that has accepted it. It's described from Epic's public documentation, without file links.
- Licences were read from each repository's licence file. **The "copy?" column applies the rule in your `Docs/Borrowed-code.md`:** MIT, zlib, BSD and Apache 2.0 fit, with their notice.

---

## Summary

| Engine | Licence (copy?) | GPU layer | Frame organisation | Take for AQUA |
|---|---|---|---|---|
| **Godot 4** | MIT (yes) | `RenderingDevice` over a thin per-API *driver* (Vulkan, D3D12, Metal) | **Automatic graph of recorded commands**: barriers and reordering derived from resource use, parallel recording into secondary command buffers | Record first, then schedule: the graph builds barriers, AQUA doesn't write them by hand |
| **Filament** (Google) | Apache 2.0 (yes) | `Driver` API as a **command stream** to a render thread, generated from one macro list | **FrameGraph** with pass culling and transient resources. **Froxel** light lists | Pass culling in AQUA's `FrameGraph`. Froxelised lights for forward shading |
| **O3DE Atom** | Apache 2.0 / MIT (yes) | **RHI** (multi-device) + **RPI** (passes, feature processors) | Frame graph of *scopes* with attachment lifetimes. Passes defined as data. **Feature processors** own each rendering feature | Split the monolith into feature processors. Lifetimes for memory aliasing |
| **Wicked Engine** | MIT (yes) | `wiGraphicsDevice`: own thin RHI over D3D12 and Vulkan, **bindless first**, graphics, compute, copy and video queues | GPU-driven: meshlet and occlusion culling, **visibility buffer** resolve and shade in compute. D3D12MA | The closest model to AQUA's D3D12 plan, written and maintained by one person |
| **DiligentCore** | Apache 2.0 (yes) | Full RHI (D3D11, D3D12, Vulkan, Metal, GL, WebGPU) | **Pipeline resource signatures**, explicit or automatic state transitions | Resource signatures as the model for binding groups |
| **NVRHI + Donut** (NVIDIA) | MIT (yes) | NVRHI: RHI with **automatic state tracking**, binding sets, **bindless layouts**, a validation layer | Donut: **draw strategies**, CSM, TAA, G-buffer passes | A base for the native D3D12 backend. Its validation layer as a pattern. AQUA already uses Donut's CSM setup |
| **Lumix** | MIT (yes) | `gpu`: thin API over D3D12 and Vulkan, **bindless handles** | **`DrawStream`**: commands recorded on any thread, played back on the render thread | Cheap parallel recording without a big RHI |
| **Ogre-Next** | MIT (yes) | `RenderSystem` + `VaoManager` (persistent-mapped buffers) | **Hlms**: shaders generated from templates and properties, cached. Compositor. Forward+ | Shader permutations from properties, with a cache: a way to keep AQUA's PSO count under control |
| **The Forge** | Apache 2.0 (yes) | `IGraphics`: C-style RHI. Console backends for licensed developers | **Visibility buffer** with triangle filtering (culling) | Visibility buffer as the reference design, if AQUA ever needs it |
| **Unreal Engine 5** | Epic EULA (**no**) | RHI | **Render Dependency Graph (RDG)**, Nanite, Lumen, VSM | Ideas only, from the documentation |
| **bgfx** (AQUA today) | BSD-2 (yes) | Submission API with sort keys, own render thread | Views, no graph | Report 1–2: keep for now, replace with native D3D12 |

**The three ideas every modern engine shares:**
1. **A graph that knows resource lifetimes,** so barriers, aliasing and pass culling come out automatically.
2. **Bindless resources,** with small per-draw constants.
3. **Recording on many threads, submitting on one.**

AQUA's plan in reports 1–3 already heads this way. The engines below show concrete, readable implementations of each piece.

---

# Part I: Engine by engine

## 1. Godot 4: a driver layer plus an automatic command graph
**Repository:** https://github.com/godotengine/godot (MIT). Revision `b729a56c89`.

**GPU layer.**
- [`servers/rendering/rendering_device_driver.h`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/rendering_device_driver.h) defines `RenderingDeviceDriver`: a thin, explicit interface with methods like `command_pipeline_barrier`, implemented per API. D3D12 is in [`drivers/d3d12/rendering_device_driver_d3d12.cpp`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/drivers/d3d12/rendering_device_driver_d3d12.cpp).
- Above it, [`servers/rendering/rendering_device.h`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/rendering_device.h) is the API the renderer uses.

**The command graph.**
- [`servers/rendering/rendering_device_graph.h`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/rendering_device_graph.h) and [`servers/rendering/rendering_device_graph.cpp`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/rendering_device_graph.cpp): `RenderingDeviceGraph` records commands first, then sorts them into levels from the resources they touch, and emits the barriers.
- A `ResourceTracker` follows each resource, and per-command barrier lists (memory, transition, buffer) are built from that.
- Draw lists can be recorded into **secondary command buffers on worker threads** (`_run_secondary_command_buffer_task`).
- The header also documents a practical finding: buffer barriers gave no significant improvement in their testing, and some drivers had problems with them, so they're behind a switch (`USE_BUFFER_BARRIERS`). That's the kind of lesson worth reading before writing a barrier system.

**Renderer.**
- [`servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.cpp`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/renderer_rd/forward_clustered/render_forward_clustered.cpp) is a clustered forward renderer. Its light and decal clusters are built by [`servers/rendering/renderer_rd/cluster_builder_rd.h`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/renderer_rd/cluster_builder_rd.h) (`ClusterBuilderRD`).
- Pipelines are compiled ahead of time and cached through [`servers/rendering/renderer_rd/pipeline_cache_rd.h`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/renderer_rd/pipeline_cache_rd.h).
- TAA and FSR 2 are in [`servers/rendering/renderer_rd/effects/taa.cpp`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/renderer_rd/effects/taa.cpp) and [`servers/rendering/renderer_rd/effects/fsr2.cpp`](https://github.com/godotengine/godot/blob/b729a56c899680fdc5093270d727c5c8f31479a9/servers/rendering/renderer_rd/effects/fsr2.cpp).

**Take for AQUA:**
- **Record, then schedule.** AQUA's `FrameGraph` already has declared reads and writes. Godot shows a graph that also derives barriers from them, and that reorders work where dependencies allow. That's phase 2–3 of the D3D12 plan (report 2, N3).
- **Clustered forward in a shipping engine.** `ClusterBuilderRD` is a readable reference for report 1, step 14 (clustered lights).
- **A pipeline cache per renderer feature.**

## 2. Filament: a command stream and a frame graph that culls
**Repository:** https://github.com/google/filament (Apache 2.0). Revision `a4914a5070`.

**GPU layer as a command stream.**
- The whole backend API is one macro list: [`filament/backend/include/private/backend/DriverAPI.inc`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/backend/include/private/backend/DriverAPI.inc). Each `DECL_DRIVER_API` entry becomes a method that *encodes* the call into [`filament/backend/include/private/backend/CommandStream.h`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/backend/include/private/backend/CommandStream.h) (a circular buffer: [`filament/backend/include/private/backend/CircularBuffer.h`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/backend/include/private/backend/CircularBuffer.h)).
- The render thread decodes and executes it. `DECL_DRIVER_API_SYNCHRONOUS` marks the few calls that must return a value immediately.
- Enums shared by all backends: [`filament/backend/include/backend/DriverEnums.h`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/backend/include/backend/DriverEnums.h).

**Frame graph.**
- [`filament/src/fg/FrameGraph.h`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/src/fg/FrameGraph.h): passes declare resources, and the graph **culls passes whose outputs nobody reads** (unless a pass is marked as having side effects).
- Resources are created only for their lifetime, and imported resources (like the swap chain) are handled explicitly.
- Passes are added as `addPass<Data>(name, setup, execute)`, where execute receives the resources and the driver API.

**Lights.**
- [`filament/src/Froxelizer.h`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/src/Froxelizer.h) and [`filament/src/Froxelizer.cpp`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/src/Froxelizer.cpp) assign lights to **froxels** (frustum voxels) on the CPU. The result is uploaded as a light list per froxel, which the forward shader reads.
- [`filament/src/ShadowMapManager.cpp`](https://github.com/google/filament/blob/a4914a5070904c74e0aab13a362794c17785d307/filament/src/ShadowMapManager.cpp) manages cascades and spot-light shadows.

**Take for AQUA:**
- **Pass culling.** AQUA's `FrameGraph` could skip passes whose output isn't used, for example when an effect is turned off. Today that's decided by hand with flags like `post.ssao`, and the Polygon report found one case where a setting removed more than it should have (the prepass with AO off).
- **CPU froxels** are a simple first version of clustered lights. No compute needed, and they're good for tens of lights.
- **A backend API as one list.** When AQUA writes its GPU interface (report 2, phase 2), listing every call in one place makes a recording or validation layer easy to add.

## 3. O3DE Atom: RHI, RPI and feature processors
**Repository:** https://github.com/o3de/o3de (Apache 2.0 or MIT). Revision `4644770335`.

**Structure.**
- **RHI** (device layer) and **RPI** (render pipeline interface: passes, views, scenes).
- [`Gems/Atom/RHI/Code/Include/Atom/RHI/FrameGraph.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RHI/Code/Include/Atom/RHI/FrameGraph.h) describes the frame graph as scopes and attachments. Each attachment keeps a linked list of its uses across scopes, which gives its **lifetime** (first and last scope). That's exactly what aliasing needs.
- [`Gems/Atom/RHI/Code/Include/Atom/RHI/FrameScheduler.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RHI/Code/Include/Atom/RHI/FrameScheduler.h) and [`Gems/Atom/RHI/Code/Include/Atom/RHI/FrameGraphCompiler.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RHI/Code/Include/Atom/RHI/FrameGraphCompiler.h) prepare, compile and execute it.

**Feature processors.**
- [`Gems/Atom/RPI/Code/Include/Atom/RPI.Public/FeatureProcessor.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RPI/Code/Include/Atom/RPI.Public/FeatureProcessor.h): each rendering feature (meshes, lights, decals, sky and so on) is a `FeatureProcessor` with `Activate`, `Deactivate` and per-frame simulate and render hooks. It owns its own GPU data and adds draw items to views.
- Passes are in [`Gems/Atom/RPI/Code/Include/Atom/RPI.Public/Pass/Pass.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RPI/Code/Include/Atom/RPI.Public/Pass/Pass.h). Draw items are collected into [`Gems/Atom/RHI/Code/Include/Atom/RHI/DrawList.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RHI/Code/Include/Atom/RHI/DrawList.h).

**Resource groups.** [`Gems/Atom/RHI/Code/Include/Atom/RHI/ShaderResourceGroup.h`](https://github.com/o3de/o3de/blob/4644770335c2b3cabe267ac150a5be50fb2ec887/Gems/Atom/RHI/Code/Include/Atom/RHI/ShaderResourceGroup.h): shader resources are grouped by update frequency (scene, view, material, draw), and compiled synchronously or deferred to a pool.

**Take for AQUA:**
- **Feature processors.** They're the cleanest answer to AQUA's 6,660-line `lighting.cpp`. Split it into features (meshes, plants, terrain, water, sky and air, decals, shadows, post), each owning its data and its passes. This is the split report 2, phase 2 recommends. O3DE shows a shape for it.
- **Attachment lifetimes** in the frame graph for transient memory aliasing (report 2, N4).
- **Grouping by update frequency** (scene, view, material, draw) maps directly onto the D3D12 root layout from report 2 (frame CBV, pass CBV, draw root constants).

## 4. Wicked Engine: one developer, bindless and GPU-driven
**Repository:** https://github.com/turanszkij/WickedEngine (MIT). Revision `67d62580ee`.

**GPU layer.**
- [`WickedEngine/wiGraphicsDevice.h`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/wiGraphicsDevice.h): a thin RHI, **bindless first**. Resources get descriptor indexes (`GetDescriptorIndex`), with a capacity of 500,000 bindless resources and 256 samplers. There are separate **graphics, compute, copy and video-decode queues** (`QUEUE_TYPE`).
- The D3D12 implementation, [`WickedEngine/wiGraphicsDevice_DX12.cpp`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/wiGraphicsDevice_DX12.cpp), uses **D3D12 Memory Allocator** for resources.
- Structures shared by C++ and HLSL: [`WickedEngine/shaders/ShaderInterop.h`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/shaders/ShaderInterop.h) and [`WickedEngine/shaders/ShaderInterop_Renderer.h`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/shaders/ShaderInterop_Renderer.h).

**Renderer.**
- [`WickedEngine/wiRenderer.cpp`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/wiRenderer.cpp) has occlusion culling and meshlet occlusion culling, with a switch for each (`occlusionCulling`, `MESHLET_OCCLUSION_CULLING`).
- It also has a **visibility buffer** path, with compute shaders for analyse, resolve (uniform and divergent variants, with material binning), surface, shade and velocity: [`WickedEngine/shaders/visibility_resolveCS.hlsl`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/shaders/visibility_resolveCS.hlsl), [`WickedEngine/shaders/visibility_shadeCS.hlsl`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/shaders/visibility_shadeCS.hlsl), [`WickedEngine/shaders/visibility_velocityCS.hlsl`](https://github.com/turanszkij/WickedEngine/blob/67d62580eed9dc82784b571eaf6ae1b8995eac12/WickedEngine/shaders/visibility_velocityCS.hlsl).
- Shaders are loaded in parallel on the job system (`wi::jobsystem::Execute` around `LoadShader`).

**Take for AQUA:**
- **Proof that one developer can maintain a bindless D3D12 and Vulkan RHI with separate queues.** It's the most relevant reference for report 2, phase 3.
- **Shared C++/HLSL headers** for constants and structures: one definition, no mismatches.
- **Velocity from the visibility buffer.** Wicked computes motion vectors in a compute pass from the visibility data. That's an alternative to report 1, step 11, if AQUA ever moves to a visibility buffer.
- Its feature set is large. Take the device layer and the patterns, not the whole renderer.

## 5. DiligentCore: resource signatures and state transitions
**Repository:** https://github.com/DiligentGraphics/DiligentCore (Apache 2.0). Revision `ed6fde04bc`.
- [`Graphics/GraphicsEngine/interface/PipelineResourceSignature.h`](https://github.com/DiligentGraphics/DiligentCore/blob/ed6fde04bcc029ef089e8fd7db3d4e5a4ca7bf90/Graphics/GraphicsEngine/interface/PipelineResourceSignature.h): **pipeline resource signatures** describe groups of resources a pipeline uses, with **immutable samplers** compiled into the pipeline (the documentation notes they're more efficient and should be used wherever possible). They map onto D3D12 root signatures and Vulkan descriptor set layouts.
- [`Graphics/GraphicsEngine/interface/DeviceContext.h`](https://github.com/DiligentGraphics/DiligentCore/blob/ed6fde04bcc029ef089e8fd7db3d4e5a4ca7bf90/Graphics/GraphicsEngine/interface/DeviceContext.h) and [`Graphics/GraphicsEngineD3D12/src/DeviceContextD3D12Impl.cpp`](https://github.com/DiligentGraphics/DiligentCore/blob/ed6fde04bcc029ef089e8fd7db3d4e5a4ca7bf90/Graphics/GraphicsEngineD3D12/src/DeviceContextD3D12Impl.cpp): every operation takes a `RESOURCE_STATE_TRANSITION_MODE`: *transition* (the engine does it), *verify* (debug check only) or *none* (the caller did it). `CommitShaderResources` transitions the resources of a binding when asked.

**Take for AQUA:** the **three transition modes** are a good migration path. Start with automatic transitions everywhere. Then move hot paths to explicit barriers from the frame graph, with *verify* in debug builds to catch mistakes.

## 6. NVRHI and Donut: state tracking, validation, draw strategies
**Repositories:** https://github.com/NVIDIA-RTX/NVRHI and https://github.com/NVIDIA-RTX/Donut (MIT). Revisions `648f745142` and `6feeeb6614`.

**NVRHI:**
- [`include/nvrhi/nvrhi.h`](https://github.com/NVIDIA-RTX/NVRHI/blob/648f745142a929a1a61c91799a3be1f6969bbcf8/include/nvrhi/nvrhi.h) defines binding layouts and binding sets, and **bindless layouts** (`BindlessLayoutDesc`, which bridges HLSL `ResourceDescriptorHeap` and `SamplerDescriptorHeap` between D3D12 and Vulkan). It also defines the command list.
- [`src/common/state-tracking.h`](https://github.com/NVIDIA-RTX/NVRHI/blob/648f745142a929a1a61c91799a3be1f6969bbcf8/src/common/state-tracking.h) and [`src/common/state-tracking.cpp`](https://github.com/NVIDIA-RTX/NVRHI/blob/648f745142a929a1a61c91799a3be1f6969bbcf8/src/common/state-tracking.cpp): `CommandListResourceStateTracker` follows texture and buffer states per command list and produces barriers automatically.
- [`src/validation/validation-backend.h`](https://github.com/NVIDIA-RTX/NVRHI/blob/648f745142a929a1a61c91799a3be1f6969bbcf8/src/validation/validation-backend.h): a **validation layer** that wraps any backend and checks API use.
- D3D12 backend: [`src/d3d12/d3d12-backend.h`](https://github.com/NVIDIA-RTX/NVRHI/blob/648f745142a929a1a61c91799a3be1f6969bbcf8/src/d3d12/d3d12-backend.h).

**Donut:**
- [`include/donut/render/DrawStrategy.h`](https://github.com/NVIDIA-RTX/Donut/blob/6feeeb6614e82397e0386b8c205bd6cb86ba67b4/include/donut/render/DrawStrategy.h): **draw strategies** (`PassthroughDrawStrategy`, `InstancedOpaqueDrawStrategy`, `TransparentDrawStrategy`) decide which items a pass draws and in what order, separately from the pass itself.
- [`include/donut/render/CascadedShadowMap.h`](https://github.com/NVIDIA-RTX/Donut/blob/6feeeb6614e82397e0386b8c205bd6cb86ba67b4/include/donut/render/CascadedShadowMap.h): `SetupForPlanarViewStable` is the function AQUA already borrowed for its cascades.
- Also [`include/donut/render/TemporalAntiAliasingPass.h`](https://github.com/NVIDIA-RTX/Donut/blob/6feeeb6614e82397e0386b8c205bd6cb86ba67b4/include/donut/render/TemporalAntiAliasingPass.h) and [`include/donut/render/GBufferFillPass.h`](https://github.com/NVIDIA-RTX/Donut/blob/6feeeb6614e82397e0386b8c205bd6cb86ba67b4/include/donut/render/GBufferFillPass.h).

**Take for AQUA:**
- **Build the D3D12 backend on NVRHI's model,** or on NVRHI itself (MIT). Automatic state tracking makes a working first version fast. Bindless layouts cover report 2, N2.
- **A validation wrapper** around AQUA's own GPU interface, in debug builds.
- **Draw strategies** separate "what to draw" from "how to draw the pass", which would shorten many of `lighting.cpp`'s pass bodies.

## 7. Lumix: a draw stream instead of a big RHI
**Repository:** https://github.com/nem0/LumixEngine (MIT). Revision `b4490031ca`.
- [`src/renderer/gpu/gpu.h`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/gpu/gpu.h): a thin API with **bindless handles** (`BindlessHandle`, `RWBindlessHandle`). D3D12 and Vulkan implementations are in [`src/renderer/gpu/gpu_dx12.cpp`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/gpu/gpu_dx12.cpp) and [`src/renderer/gpu/gpu_vulkan.cpp`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/gpu/gpu_vulkan.cpp).
- [`src/renderer/draw_stream.h`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/draw_stream.h) and [`src/renderer/draw_stream.cpp`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/draw_stream.cpp): a `DrawStream` records commands (create resources, set framebuffer, viewport, draw) into memory on any thread. The render thread plays the streams back in order.
- The frame itself is put together in [`src/renderer/pipeline.cpp`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/pipeline.cpp).
- AQUA already borrowed Lumix's directional blend code (`Docs/Borrowed-code.md`).

**Take for AQUA:**
- **Draw streams are the lightest path to recording on many threads.** They're close to what bgfx encoders give you today (report 1, step 8), and they carry over to a native D3D12 backend, where each stream becomes a command list or is played into one.
- A smaller codebase to learn from than Wicked or O3DE.

## 8. Ogre-Next: shaders from templates (Hlms)
**Repository:** https://github.com/OGRECave/ogre-next (MIT). Revision `eabd215893`.
- [`OgreMain/include/OgreHlms.h`](https://github.com/OGRECave/ogre-next/blob/eabd215893a091d8e5ae5203aea1af4b8f9991a9/OgreMain/include/OgreHlms.h): the **High Level Material System** generates shaders from templates, *properties* and *pieces*, and keeps a cache of the unique shaders it produced (`RenderableCache`: properties plus pieces).
- The PBS implementation, [`Components/Hlms/Pbs/src/OgreHlmsPbs.cpp`](https://github.com/OGRECave/ogre-next/blob/eabd215893a091d8e5ae5203aea1af4b8f9991a9/Components/Hlms/Pbs/src/OgreHlmsPbs.cpp), supports **Forward+** light gathering (`LightGatherForwardPlus`, `OgreForward3D`).
- [`OgreMain/include/Vao/OgreVaoManager.h`](https://github.com/OGRECave/ogre-next/blob/eabd215893a091d8e5ae5203aea1af4b8f9991a9/OgreMain/include/Vao/OgreVaoManager.h) manages **persistently mapped** buffers for dynamic data.
- The compositor (the frame's passes as data) is in [`OgreMain/include/Compositor/OgreCompositorManager2.h`](https://github.com/OGRECave/ogre-next/blob/eabd215893a091d8e5ae5203aea1af4b8f9991a9/OgreMain/include/Compositor/OgreCompositorManager2.h).

**Take for AQUA:**
- **Control shader permutations.** AQUA has many hand-made variants (`fs_lit`, `fs_litcut`, `fs_litfade`, the moving and skinned versions). A property-driven generator with a cache keeps the PSO count visible and limited. That matters on D3D12 (report 2, §3).
- **Persistent mapping** for per-frame data, the same idea as report 2, N5.

## 9. The Forge: the visibility buffer reference
**Repository:** https://github.com/ConfettiFX/The-Forge (Apache 2.0). Revision `8c368427e8`.
- [`Common_3/Graphics/Interfaces/IGraphics.h`](https://github.com/ConfettiFX/The-Forge/blob/8c368427e83831b380bfd75a785f8a9d01d81e03/Common_3/Graphics/Interfaces/IGraphics.h): a C-style RHI with descriptor sets and root signatures. It has entries for PlayStation backends (Orbis, Prospero), which are only available to licensed developers.
- [`Common_3/Renderer/VisibilityBuffer/VisibilityBuffer.cpp`](https://github.com/ConfettiFX/The-Forge/blob/8c368427e83831b380bfd75a785f8a9d01d81e03/Common_3/Renderer/VisibilityBuffer/VisibilityBuffer.cpp): the reusable **visibility buffer** renderer with **triangle filtering** (culling batches of triangles in compute before drawing), settings for the number of views culled in parallel, and batch sizes. Example: [`Examples_3/Visibility_Buffer/src/Visibility_Buffer.cpp`](https://github.com/ConfettiFX/The-Forge/blob/8c368427e83831b380bfd75a785f8a9d01d81e03/Examples_3/Visibility_Buffer/src/Visibility_Buffer.cpp).

**Take for AQUA:** the reference to read *if* profiling ever shows geometry or overdraw of opaque meshes as the limit. So far, AQUA's measurements point at foliage pixels, which a visibility buffer doesn't solve by itself (reports 1 and 5).

## 10. Unreal Engine 5 (documentation only)
Unreal's source is under Epic's EULA, which doesn't fit AQUA's licence rule, so no code and no file links.
- **The Render Dependency Graph (RDG)** records passes with declared resources, then culls, orders, inserts barriers and aliases transient memory. It's the same idea as Filament's and O3DE's graphs, at a larger scale.
- **Nanite, Lumen and Virtual Shadow Maps** sit on top (report 4). **Reading the public documentation for ideas is fine. Don't copy code.**

---

# Part II: What to take, in the order AQUA needs it

| # | Take | From | AQUA step it serves |
|---|---|---|---|
| 1 | Split `lighting.cpp` into **feature processors** that own their data and passes | O3DE (`FeatureProcessor.h`) | Report 2, phase 2 (GPU interface, split by pass) |
| 2 | **Pass culling** in `FrameGraph` | Filament (`FrameGraph.h`) | Fixes hand-kept flags. Report 1, §3.6 |
| 3 | **Recording on many threads** with streams | Lumix (`draw_stream.h`), Godot (secondary command buffers) | Report 1, step 8. Report 2, N7 |
| 4 | **Barriers and lifetimes from the graph** | Godot (`rendering_device_graph`), O3DE (`FrameGraph.h` lifetimes) | Report 2, N3 and N4 |
| 5 | **Automatic state tracking first, explicit later, verified in debug** | NVRHI (`state-tracking`), Diligent (transition modes) | Report 2, phase 3 |
| 6 | **Bindless device layer,** separate queues, D3D12MA | Wicked (`wiGraphicsDevice`), NVRHI (`BindlessLayoutDesc`) | Report 2, N2, N6, N8 |
| 7 | **Validation wrapper** around the GPU interface | NVRHI (`validation-backend.h`) | Debug builds |
| 8 | **Clustered or froxel lights** | Godot (`ClusterBuilderRD`), Filament (`Froxelizer`), Ogre (Forward+) | Report 1, step 14 |
| 9 | **Shader permutations from properties, with a cache** | Ogre-Next (Hlms) | Report 2, §3 (fewer PSOs) |
| 10 | **Shared C++/HLSL headers** | Wicked (`ShaderInterop*.h`) | When moving shaders to HLSL and DXC |
| 11 | **Draw strategies** | Donut (`DrawStrategy.h`) | Shorter pass code |
| 12 | Visibility buffer, only if measured | The Forge, Wicked | — |

**Copying code.** All the open-source engines above are MIT or Apache 2.0, so copying fits your rule.
- **Keep the notices.** Add each one to `Docs/Borrowed-code.md` and to the exported `Licenses.txt`, as you already do for Lumix, Donut, MiniEngine and Filament.
- **Apache 2.0 code** (Filament, O3DE, Diligent, The Forge) also requires keeping its NOTICE text and stating changes.
- **Taking ideas and writing your own code** avoids all of that, and is usually the better choice for large architectural pieces.

---

## Repositories (whole-repo sources)
- Godot: https://github.com/godotengine/godot (MIT)
- Filament: https://github.com/google/filament (Apache 2.0)
- O3DE: https://github.com/o3de/o3de (Apache 2.0 or MIT)
- Wicked Engine: https://github.com/turanszkij/WickedEngine (MIT)
- DiligentCore: https://github.com/DiligentGraphics/DiligentCore (Apache 2.0). The full engine: https://github.com/DiligentGraphics/DiligentEngine
- NVRHI: https://github.com/NVIDIA-RTX/NVRHI (MIT). Donut: https://github.com/NVIDIA-RTX/Donut (MIT)
- Lumix Engine: https://github.com/nem0/LumixEngine (MIT)
- Ogre-Next: https://github.com/OGRECave/ogre-next (MIT)
- The Forge: https://github.com/ConfettiFX/The-Forge (Apache 2.0)
- bgfx: https://github.com/bkaradzic/bgfx (BSD-2)
- Unreal Engine: https://dev.epicgames.com/documentation/en-us/unreal-engine (documentation. Source under Epic's EULA)
