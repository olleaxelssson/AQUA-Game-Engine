# Direct3D 12 optimization for AQUA
### Research report and implementation guide · D3D12 only · January 2027

This report builds on `AQUA-Frame-Optimization.md`. The first report covered techniques that work on any API, such as upscaling, shadow caching, parallel recording and streaming budgets. **This one covers only what is specific to D3D12.** It looks at what the platform offers as of the latest Agility SDK, what bgfx's D3D12 backend does with it (from reading its source), and which changes to make in phase 1 (AQUA on bgfx, locked to D3D12) and in phase 3 (AQUA's own D3D12 backend).

**Sources and verification.**
- D3D12 facts come from Microsoft's DirectX blog, the DirectX-Specs site, and the NVIDIA and AMD developer pages listed in the references.
- The bgfx facts come from `ThirdParty/bgfx/src/renderer_d3d12.cpp` and `dxgi.cpp` at the revision pinned in the repo.
- **All six code listings compile:** the bgfx cache against your bgfx headers, the native D3D12 listings against Microsoft's open-source DirectX-Headers (MIT) with GCC. None of them has run on a GPU, because I have no Windows machine or GPU here. Each comes with an acceptance test to run on yours.

---

## Summary

**Findings you can act on in phase 1, while still on bgfx:**
1. **The PSO disk cache is switched off.** bgfx's D3D12 backend already saves and loads pipeline blobs through `bgfx::CallbackI::cacheReadSize/cacheRead/cacheWrite`. AQUA's callback (`graphicsCallback()` in `Runtime/src/renderer.cpp`) doesn't override them, so every start compiles every pipeline again. This is a small change that removes most repeated first-use hitches (step P2).
2. **Frame latency.** bgfx's default `BGFX_CONFIG_MAX_FRAME_LATENCY` is 3, and AQUA doesn't set `Init::resolution.maxFrameLatency`. bgfx supports the waitable swap chain and `SetMaximumFrameLatency`. Setting it to 2 (or 1 for the lowest input latency) costs one line (step P4).
3. **Filming forces D3D11.** `Player/main.cpp` around line 517 switches the API to D3D11 while filming. Under D3D12-only that path has to move to D3D12 before D3D11 can be removed (step P6).
4. **DXIL is required,** and the DXC flags matter: optimization level, 16-bit types and stripping debug data (step P3).
5. **Ship the Agility SDK** (`D3D12Core.dll` next to the game). Then the D3D12 features you get depend on the driver, not on the Windows version (step P1). bgfx already detects an Agility SDK runtime.

**What bgfx's D3D12 backend can't do (which is why phase 3 exists):**
- one direct queue only (no async compute or copy queue)
- legacy `ResourceBarrier` calls instead of enhanced barriers
- no bindless root signature
- no aliasing of transient targets
- no GPU upload heap

bgfx also turned off its own ExecuteIndirect batching, with the comment "ExecuteIndirect is a net loss on all GPU vendors". That remark is about replacing ordinary draws with indirect ones on the CPU side. It says nothing about GPU-driven culling.

**The D3D12 features worth building phase 3 around:**
- bindless resources through SM 6.6 `ResourceDescriptorHeap`
- enhanced barriers generated from the `FrameGraph`
- placed resources and aliasing of transient render targets (D3D12 Memory Allocator)
- async compute for plant culling, light clustering and SSAO
- a copy queue with DirectStorage for region streaming
- GPU upload heaps (Resizable BAR) for per-frame data
- PSO management with a path to Advanced Shader Delivery

**What to leave alone for now:**
- work graphs and mesh nodes
- DXR 1.2 (shader execution reordering, opacity micromaps)
- mesh shaders
- the SM 6.9/6.10 long-vector and matrix features

These are real technologies, but they target workloads AQUA doesn't have yet. This is the same rule you set for virtual geometry: profiling has to justify them first.

---

# Part I: The D3D12 platform in January 2027

## 1. What's current
| Release | Date | What matters for AQUA |
|---|---|---|
| **Agility SDK 1.621** (retail) | Dec 2026 | Shader Model 6.10 retail. UAVs of depth/stencil textures. Advanced Shader Delivery: device-wide default explicit PSDBs |
| **Agility SDK 1.620** (retail) | Oct 2026 | DirectX Dump Files (GPU crash diagnostics). Fence barriers tier 1. Batched asynchronous command list APIs. Partial graphics programs (for ASD). Extended PIX markers |
| **Agility SDK 1.619** (retail) | Feb 2026 | Shader Model 6.9: long vectors, 16-bit float specials, 16- and 64-bit ops and wave ops now required. DXR 1.2: SER, OMM. Periodic trim notifications. CPU timeline query resolves |
| **Agility SDK 1.722** (preview) | Nov 2026 | GPU-timeline CopyDescriptors (resource binding tier 4). DXR clustered geometry and partitioned TLAS |
| **Advanced Shader Delivery** | Broadly available Oct 2026 | Precompiled shaders delivered with the download. Windows 11 24H2+, RTX, RDNA 1–4, Arc B-series, Snapdragon X2. Microsoft Store and the Xbox PC app now, with Steam and Epic announced |
| **Enhanced barriers** | Retail since Agility 1.608 | Replaces the resource-state model with separate sync, access and layout. Needs driver support (`D3D12_OPTIONS12.EnhancedBarriersSupported`) |
| **GPU upload heaps** | Agility SDK (introduced in 1.710-preview) | CPU writes straight into VRAM. Needs Resizable BAR on discrete GPUs |
| **DirectStorage** with GDeflate | Since 1.1 | Fast NVMe reads with GPU decompression |

## 2. How each part applies to AQUA
| Feature | Problem it solves | Useful for AQUA? | Phase |
|---|---|---|---|
| Agility SDK | Features tied to the OS version | **Yes.** Ship it | 1 |
| PSO caching (blobs, pipeline libraries) | First-use hitches on later starts | **Yes.** Already in bgfx, only needs turning on | 1 |
| Advanced Shader Delivery (SODB) | Shader compilation at first start and first use | **Later.** Only once the game is on a store that supports it | 3+ |
| Waitable swap chain, frame latency | Input latency, pacing | **Yes** | 1 |
| DXIL, SM 6.6+ | Wave ops, 16-bit types, bindless | **Yes.** Required | 1 (compile), 3 (use) |
| Bindless (`ResourceDescriptorHeap`) | CPU cost of binding, GPU-driven draws | **Yes** | 3 |
| Enhanced barriers | Over-synchronization, layout changes | **Yes**, generated from the FrameGraph | 3 |
| Placed resources and aliasing | VRAM for transient targets | **Yes.** Post and shadow targets alias well | 3 |
| Async compute | Idle GPU units during raster passes | **Probably.** Measure | 3 |
| Copy queue and DirectStorage | Streaming bandwidth, hitches | **Yes**, for regions | 3 |
| GPU upload heap | Copies of per-frame constants | **Yes**, with a fallback | 3 |
| ExecuteIndirect | GPU-driven draws | **Yes**, for plants and later objects. Native only | 3 |
| VRS tier 2 | Pixel cost in low-detail regions | **Maybe.** Pixel-bound scenes could gain, but measure | 3+ |
| Mesh shaders, work graphs | Geometry-heavy GPU-driven rendering | **Not yet.** The earlier reports measured 0–3 % from better occlusion | — |
| DXR 1.2, SER, OMM | Ray tracing | **Not yet** | — |
| DX Dump Files, DRED, GBV | Diagnosing device removal | **Yes.** Costs nothing in release builds | 1 |

---

# Part II: What bgfx's D3D12 backend does today

Read from `ThirdParty/bgfx/src/renderer_d3d12.cpp` (12,965 lines) and `dxgi.cpp`:

| Area | bgfx today | Consequence for AQUA |
|---|---|---|
| Queues | One `CreateCommandQueue`, direct only | No async compute, no copy queue. Uploads run on the graphics queue |
| Barriers | 46 call sites of legacy `ResourceBarrier` | Works, but can't express split barriers, layout discards or precise sync scopes |
| PSO creation | Each frame: scans every draw, collects missing PSOs, **creates them in parallel** (`parallelFor`), then reads and writes blobs through `CallbackI` | First-use hitches are real but spread across threads. **Without the callback, there's no cache between starts** |
| Stale blobs | A failed load through `CachedPSO` falls back to a normal creation | A driver update just rebuilds the cache. Safe to turn on |
| Indirect | ExecuteIndirect for `bgfx::IndirectBuffer` (AQUA's plants). Automatic batching turned off | Plant indirect draws work. No general GPU-driven path |
| Uploads | `D3D12_HEAP_TYPE_UPLOAD` staging, then copies | One extra copy compared with GPU upload heaps |
| Swap chain | Flip model, optional tearing, optional waitable object, `SetMaximumFrameLatency` | AQUA can set latency through `Init::resolution.maxFrameLatency` |
| Agility SDK | Reads `D3D12SDKVersion` from `D3D12Core.dll` | Ship the DLL and the exports (P1) |
| Validation | Debug layer, GPU-based validation (`BGFX_DIAGNOSTIC_GPU_VALIDATION`), turned off automatically under PIX and RenderDoc | Use it in debug runs |

**Conclusion.** On bgfx, the D3D12-specific gains available are: the PSO cache, frame latency, DXIL quality, the Agility SDK and diagnostics. Everything else in Part III needs phase 3. Plan phase 3 around those features rather than around an expected lower CPU overhead per draw: that overhead is hard to predict and has to be measured.

---

# Part III: D3D12 techniques in depth

## 3. Pipeline state objects (PSOs)
- **The cost.** The driver compiles DXIL to machine code when the PSO is created. That takes milliseconds per pipeline, and a level can use hundreds of them.
- **Three layers of defence:**
  1. **Fewer PSOs.** Bring permutations down to what's really used. AQUA's shader list (`fs_lit`, `fs_litcut`, `fs_litfade` and the `moving`/`skin` variants, multiplied by the blend, depth and cull states of each view) multiplies fast. Bindless removes the need for separate PSOs whose only difference is which textures are bound.
  2. **Early creation.** Build PSOs at load time, from a list recorded in earlier runs (step 6 in the first report). Natively, create them on worker threads: `CreateGraphicsPipelineState` is thread-safe.
  3. **Caching.** Either cached blobs (bgfx's route) or `ID3D12PipelineLibrary` (one file, natively). After that, **Advanced Shader Delivery**: collect a state-object database (SODB) and upload it to stores that support ASD, which then ship compiled shaders with the game. Partial graphics programs (Agility 1.620) help when many PSOs share parts.
- **The driver's own cache.** Drivers keep their own shader cache too, but it can be cleared on driver updates and has size limits. Don't rely on it.

## 4. Root signatures and bindless
- **One global root signature** for every pipeline. This removes root-signature changes, makes PSOs cheaper to build, and gives every shader the same binding model (listing 3).
- **SM 6.6 direct heap indexing.** `ResourceDescriptorHeap[i]` and `SamplerDescriptorHeap[i]` in HLSL. Materials become an index into a table, and a draw only sets root constants.
- **Root constants** for the indexes of each draw (object, material), **root CBVs** for pass and frame data, and **static samplers** for the common filters.
- **One shader-visible heap for the whole device,** with a free list of slots plus a ring of per-frame slots for transient views. Call `SetDescriptorHeaps` once per command list.
- **`NonUniformResourceIndex`** wherever the index can differ inside a wave, such as material per pixel in a visibility pass or per instance in merged draws. Leaving it out gives wrong results on some GPUs, not just slower ones.

HLSL to go with listing 3 (needs SM 6.6; **not compiled here**, because there is no DXC in the sandbox):
```hlsl
struct DrawConstants { uint object; uint material; uint flags; uint pad; };
ConstantBuffer<DrawConstants> draw : register(b0);
struct Material { uint baseColor; uint normal; uint orm; float roughnessScale; };

float4 main(PSIn i) : SV_Target {
    StructuredBuffer<Material> materials = ResourceDescriptorHeap[frame.materialTable];
    Material m = materials[draw.material];
    Texture2D<float4> base = ResourceDescriptorHeap[NonUniformResourceIndex(m.baseColor)];
    return base.Sample(s_linearWrap, i.uv); // s_linearWrap: static sampler s0
}
```

## 5. Barriers
- **Legacy state model (bgfx today):** each resource has one state, and transitions often synchronize more than necessary.
- **Enhanced barriers** separate *sync* (which pipeline stages wait), *access* (which caches are flushed or invalidated) and *layout* (texture compression and tiling). This gives:
  - **Discarding on first use** (`LAYOUT_UNDEFINED` with `FLAG_DISCARD`). Transient targets skip decompress and clear work.
  - **Precise sync scopes.** A compute pass that reads depth doesn't wait for unrelated pixel work.
  - **Fence barriers** (tier 1 in 1.620) for finer cross-queue synchronization.
- **Rules:**
  - Batch every barrier at a pass boundary into one `Barrier()` call.
  - Never leave resources in a generic read state out of convenience.
  - Only use UAV barriers between dependent dispatches.
  - Have the `FrameGraph` emit all barriers from each pass's declared uses (listing 4), never by hand inside pass code.
- **Buffers need no layout.** Use `D3D12_BUFFER_BARRIER` for sync and access only.

## 6. Memory
- **Use D3D12 Memory Allocator (AMD, MIT)** rather than your own heap management. It gives you placed resources, budget queries and defragmentation.
- **Alias transient targets.** A frame's render targets live only between their first and last pass. Place them at overlapping offsets in one heap, based on the `FrameGraph`'s lifetimes. Bloom chain, SSAO, DOF, motion blur, TAA inputs and the cascades in their different lifetimes typically fit in a fraction of their combined size. On first use after aliasing a target needs a discard barrier or a full clear.
- **Budget and residency.** Check `IDXGIAdapter3::QueryVideoMemoryInfo` each frame, or register for budget notifications. Keep usage below the budget by lowering texture mip levels when streaming in. D3D12 doesn't page memory for you gracefully: going over budget causes severe stalls or device removal.
- **Periodic trim notifications** (1.619): release caches when the OS asks.
- **GPU upload heaps:** the CPU writes per-frame constants and small dynamic buffers straight into VRAM, with no staging copy (listing 5). Fall back to `HEAP_TYPE_UPLOAD` when Resizable BAR is missing. Never *read* from a CPU-mapped VRAM pointer: it's very slow.
- **Committed vs placed:** use committed resources for the big long-lived ones (swap chain, the largest textures) and placed resources (through the allocator) for everything else.

## 7. Command recording and submission
- **Per thread and per frame in flight:** one `ID3D12CommandAllocator` per recording thread and per frame slot, reset only after that slot's fence has passed. Keep command lists in a pool.
- **Record in parallel, submit little:** record lists on workers (one per pass group or chunk of draws), then submit them in *a few* `ExecuteCommandLists` calls per frame, in the FrameGraph's order. Each submission has a fixed cost, so stay in single digits per frame.
- **Root constants over CBV updates** for data that changes per draw. This avoids ring allocation and descriptor writes.
- **Bundles:** skip them. They've rarely paid off on modern drivers, and bindless plus root constants already make recording cheap.
- **ExecuteIndirect:**
  - The right tool for GPU-driven draws, where a compute shader writes the arguments (AQUA's plants already work this way).
  - Use a command signature that includes a root constant (the draw index), so each indirect draw finds its object data.
  - bgfx's "net loss" comment concerns replacing ordinary CPU draws with indirect ones. That's a different use.

## 8. Queues and async compute
- **Three queue types:** direct (graphics), compute, copy. Work on different queues can run at the same time on the GPU. Synchronize with fences (`Signal`/`Wait`) at pass boundaries decided by the FrameGraph (listing 6).
- **Good candidates in AQUA:**
  - **Plant culling (`cs_plants`, `cs_orders`) and light clustering** only need the camera, so they can run alongside the shadow passes. Shadow rendering is raster-heavy and leaves compute units idle.
  - **SSAO and its blur** (`fs_ssao`, `fs_blur`, as compute) run after the depth prepass, alongside the opaque pass.
  - **Volumetrics** (`cs_air`, `cs_airsum`) and the auto-exposure reduction are also candidates.
- **Don't pair two bandwidth-heavy passes.** Overlap only helps when the passes are limited by different units. Verify with PIX timing captures, which show both queues, and keep a switch that puts everything back on the direct queue for comparison.
- **Copy queue:** streaming uploads of textures and meshes, with DirectStorage where possible. The graphics queue waits on a fence only when a region becomes visible.

## 9. Presentation, pacing and latency
- **Flip model** (`FLIP_DISCARD`) plus `ALLOW_TEARING` for variable-refresh displays with VSync off. bgfx supports both.
- **Waitable swap chain:** wait on `GetFrameLatencyWaitableObject()` *before* reading input and simulating. This cuts the time between input and the frame being shown. Set the maximum frame latency to 1–2.
- **Frames in flight:** 2 is normal for D3D12. 3 adds a frame of latency for little throughput gain in a game like this.
- **Reflex and Anti-Lag** later, through Streamline or AMD's SDK, behind the interface from the first report.

## 10. Shader-level D3D12 features
- **Wave intrinsics** (`WaveActiveSum`, `WavePrefixSum`, `WaveActiveBallot`) for reductions and compaction: auto-exposure (`cs_airsum`), plant list compaction (`cs_plants`, which today probably uses atomics for each element) and light-cluster building. Required in SM 6.9.
- **16-bit types** (`-enable-16bit-types`, `float16_t`, `min16float`) for color math and interpolants. They cut register pressure and raise occupancy on AMD and Intel. On NVIDIA, the gain depends on the architecture. Measure per shader.
- **Occupancy:** the register count per shader limits how many waves run at once. Nsight and RGP show it. The expensive shaders here are the forest material (`fs_lit` with impostor sampling) and the prepass. Start with those.
- **DXC flags:** `-O3` (the default), `-Qstrip_debug -Qstrip_reflect` for shipping, with PDBs written separately (`-Fd`) for PIX, `-HV 2021`, `-enable-16bit-types` where used, and `-all-resources-bound` when every declared resource is always bound.

## 11. Streaming I/O
**DirectStorage** reads large chunks from NVMe with little CPU work, and **GDeflate** decompresses on the GPU. For AQUA's `Regions`:
- Pack each region into one cooked file: meshes, textures, collision.
- Read it through DirectStorage into upload memory, then copy to final resources on the copy queue.
- Do the engine-side setup incrementally (step 5 of the first report).

This is worth doing once regions reach tens of MB each. For today's small regions, a job plus the copy queue is enough.

## 12. Diagnostics (not speed, but it keeps phase 3 workable)
- **Debug layer and GPU-based validation** in debug runs. **DRED** (auto-breadcrumbs, page-fault data) always on in development builds. **DX Dump Files** (1.620) in shipped builds, to collect device-removed reports from players.
- **Name every resource and queue** (`SetName`), and add PIX markers per pass. With bgfx, AQUA's view names already become markers in PIX.
- **PIX timing captures** for queue overlap, barrier cost and occupancy. Keep RenderDoc for correctness.

## 13. Minimum hardware
D3D12-only means choosing a minimum. Proposed baseline, checked at start (listing 2):
- **Feature level 12_0**
- **Shader Model 6.6**
- **Resource binding tier 3**
- **Enhanced barriers supported** (driver-dependent, so check the flag)

Everything else (GPU upload heap, VRS, mesh shaders) is optional with a fallback.

**Decide the baseline from data.** Check the Steam Hardware Survey and the driver support tables on the Agility SDK pages, because support for SM 6.6 and enhanced barriers on older GPU generations depends on the vendor and driver. Show a clear message on hardware below the minimum.

**Xbox:** the GDK's D3D12 differs in places (memory, presentation, some extensions). Enhanced barriers come from the Xbox model, so a renderer built around them carries over cleanly. Keep platform differences in `Device` and `Swapchain`.

---

# Part IV: Implementation steps

## Phase 1: on bgfx, locked to D3D12

### P1. Ship the Agility SDK
1. Add the `Microsoft.Direct3D.D3D12` NuGet package (1.621.x) to the build. Copy `D3D12Core.dll` (and `d3d12SDKLayers.dll` for debug builds) into a `D3D12\` folder next to `AQUA.exe` and the Player.
2. Export the version and path from **each executable** (not from a DLL). In `Player/main.cpp` and `Studio/main.cpp`:
```cpp
extern "C" { __declspec(dllexport) extern const unsigned int D3D12SDKVersion = 621; }
extern "C" { __declspec(dllexport) extern const char* D3D12SDKPath = ".\\D3D12\\"; }
```
3. Add the `D3D12\` folder to the export step (`Docs/Export.md`) and to the licence texts that ship with a game.

**Acceptance:** the bgfx trace shows the SDK version it loaded. On a machine without the system Agility runtime, the game still starts with 1.621.

### P2. Turn on the PSO disk cache
Add the class below (it compiles against your bgfx headers) and connect it to the existing callback.

```cpp
// Runtime/src/pipeline_cache.hpp  (Phase 1, bgfx)
// Keeps bgfx's D3D12 pipeline-state blobs on disk, so a second start does not compile PSOs again.
// bgfx calls cacheReadSize/cacheRead before creating a PSO and cacheWrite after (renderer_d3d12.cpp,
// readPipelineCache / finishPipelineState). Both run on the bgfx render thread. A blob from another
// driver is rejected by D3D12; bgfx then creates the PSO without it and writes a new blob.
#pragma once
#include <bgfx/bgfx.h>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <system_error>
namespace engine {
class PipelineCache {
  public:
    // folder: per user, e.g. %LOCALAPPDATA%/AQUA/<game>/pso. version: bump when shaders or bgfx change.
    PipelineCache(std::filesystem::path folder, uint32_t version) : dir(std::move(folder)) {
        dir /= "v" + std::to_string(version);
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
    }
    uint32_t readSize(uint64_t id) {
        std::lock_guard g(lock);
        std::error_code ec;
        const auto size = std::filesystem::file_size(file(id), ec);
        return ec || size > UINT32_MAX ? 0 : uint32_t(size);
    }
    bool read(uint64_t id, void* data, uint32_t size) {
        std::lock_guard g(lock);
        std::ifstream in(file(id), std::ios::binary);
        return in.read(static_cast<char*>(data), size) && in.gcount() == std::streamsize(size);
    }
    void write(uint64_t id, const void* data, uint32_t size) {
        std::lock_guard g(lock);
        const auto to = file(id), part = std::filesystem::path(to) += ".part";
        {
            std::ofstream out(part, std::ios::binary | std::ios::trunc);
            if (!out.write(static_cast<const char*>(data), size))
                return;
        }
        std::error_code ec;
        std::filesystem::rename(part, to, ec); // A crash while writing never leaves half a blob.
    }
    uint64_t hits = 0, misses = 0;

  private:
    std::filesystem::path file(uint64_t id) const {
        char name[17];
        static const char* hex = "0123456789abcdef";
        for (int i = 0; i < 16; i++)
            name[i] = hex[(id >> (60 - 4 * i)) & 15];
        name[16] = 0;
        return dir / name;
    }
    std::filesystem::path dir;
    std::mutex lock;
};
// The three overrides to add to the existing callback in Runtime/src/renderer.cpp (graphicsCallback),
// and to Player's Filming callback, which replaces it while filming.
struct CachingCallback : bgfx::CallbackI {
    PipelineCache* cache = nullptr;
    uint32_t cacheReadSize(uint64_t id) override {
        const uint32_t n = cache ? cache->readSize(id) : 0;
        if (cache) (n ? cache->hits : cache->misses)++;
        return n;
    }
    bool cacheRead(uint64_t id, void* data, uint32_t size) override { return cache && cache->read(id, data, size); }
    void cacheWrite(uint64_t id, const void* data, uint32_t size) override { if (cache) cache->write(id, data, size); }
};
} // namespace engine
```

Connecting it:
- In `graphicsCallback()` (`Runtime/src/renderer.cpp`), add the three overrides to the existing anonymous struct, or derive that struct from `CachingCallback`.
- Do the same in `Player`'s `Filming` callback, which replaces the normal one while filming.
- Create one `PipelineCache` per game, under `%LOCALAPPDATA%` (never inside Program Files), with a version number that changes whenever shaders or the bgfx revision change. The shader hash is already part of bgfx's key, so the version mainly guards against bgfx changes.
- Log `hits` and `misses` at exit.

**Acceptance:**
- **First start:** all misses.
- **Second start:** about 100 % hits, and on the region-crossing route the count of frames above 2× median drops compared with a run with an empty cache.
- **After a driver update:** misses again, no crash, and the cache refills.

### P3. DXIL compile settings
- In `Runtime/shaders/compile.ps1`, add a D3D12 target: `shaderc --platform windows -p s_6_0` (or higher), output to `shaders/dxil/`. First check that the pinned `shaderc` was built with DXC.
- Pass optimization and stripping flags where shaderc forwards them. Keep PDBs for PIX.
- Only when a shader uses SM 6.x features, move to `s_6_6` for that shader.

**Acceptance:** the `gpu-d3d12` test passes, and the image matches the DXBC output within tolerance.

### P4. Frame latency and pacing
```cpp
bgfx::Init init;
init.type = bgfx::RendererType::Direct3D12;
init.resolution.maxFrameLatency = 2;      // bgfx default is 3 (BGFX_CONFIG_MAX_FRAME_LATENCY).
// With VSync off on a VRR display, bgfx presents with ALLOW_TEARING when the swap chain supports it.
```
Measure input-to-photon latency before and after with PresentMon's latency columns, or with NVIDIA FrameView. Then try 1 and keep it if frame time doesn't get worse.

**Acceptance:** same or lower p95 frame time, lower latency in PresentMon.

### P5. Diagnostics in development builds
- Add a `--gpu-debug` switch: `init.debug = true` plus `BGFX_DIAGNOSTIC_GPU_VALIDATION` (bgfx turns it off automatically under PIX and RenderDoc).
- Turn on DRED through `ID3D12DeviceRemovedExtendedDataSettings` before the device is created. bgfx creates the device, so call it from the host before `bgfx::init`: it's a process-wide setting through `D3D12GetDebugInterface`.
- In the `fatal` callback, write the DRED output into the crash report that `log.cpp` already produces.

**Acceptance:** a deliberately bad draw (for example a missing barrier in a test build) produces a readable report instead of a bare "device removed".

### P6. Remove the D3D11-only code paths
- **Filming:** move `Player`'s filming path from D3D11 to D3D12. bgfx supports `BGFX_RESET_CAPTURE` on D3D12. Check the red/blue swap that the comment mentions.
- **Remove `init.type` choices** other than D3D12 from `graphicsApis`, once the comparison tests from Part VI of the first report pass.

**Acceptance:** an exported game films and runs with only D3D12 present.

### P7. A D3D12 baseline with PIX
- Record the three routes from the first report on D3D12 with P1–P4 in place.
- Take one PIX timing capture per route. Note the GPU time per pass, barrier and idle gaps on the single queue, and the PSO creations during the route. These are the *before* numbers for phase 3.

## Phase 3: native D3D12 backend (the building blocks)
The listings below are the core of the D3D12 implementation behind the GPU interface from Part VI of the first report. They use Microsoft's headers and `d3dx12.h`, and they compile.

### N1. Device and feature check
```cpp
// Phase 3 (native): what the device can do, checked once at start. Decides the minimum spec and the paths.
#include <directx/d3d12.h>
#include <string>
struct GpuFeatures {
    D3D_SHADER_MODEL shaderModel = D3D_SHADER_MODEL_6_0;
    D3D12_RESOURCE_BINDING_TIER binding = D3D12_RESOURCE_BINDING_TIER_1;
    bool enhancedBarriers = false, gpuUploadHeap = false, meshShaders = false, vrs2 = false;
    bool wave = false, halfPrecision = false;
    std::string missing; // Empty when the minimum is met.
};
GpuFeatures query(ID3D12Device* device) {
    GpuFeatures f;
    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_6};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &sm, sizeof(sm))))
        f.shaderModel = sm.HighestShaderModel;
    D3D12_FEATURE_DATA_D3D12_OPTIONS o{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &o, sizeof(o))))
        f.binding = o.ResourceBindingTier, f.halfPrecision = (o.MinPrecisionSupport & D3D12_SHADER_MIN_PRECISION_SUPPORT_16_BIT) != 0;
    D3D12_FEATURE_DATA_D3D12_OPTIONS1 o1{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS1, &o1, sizeof(o1))))
        f.wave = o1.WaveOps;
    D3D12_FEATURE_DATA_D3D12_OPTIONS6 o6{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS6, &o6, sizeof(o6))))
        f.vrs2 = o6.VariableShadingRateTier >= D3D12_VARIABLE_SHADING_RATE_TIER_2;
    D3D12_FEATURE_DATA_D3D12_OPTIONS7 o7{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS7, &o7, sizeof(o7))))
        f.meshShaders = o7.MeshShaderTier >= D3D12_MESH_SHADER_TIER_1;
    D3D12_FEATURE_DATA_D3D12_OPTIONS12 o12{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS12, &o12, sizeof(o12))))
        f.enhancedBarriers = o12.EnhancedBarriersSupported;
    D3D12_FEATURE_DATA_D3D12_OPTIONS16 o16{};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS16, &o16, sizeof(o16))))
        f.gpuUploadHeap = o16.GPUUploadHeapSupported; // Needs Resizable BAR on discrete GPUs.
    // AQUA's proposed minimum: SM 6.6 (bindless through ResourceDescriptorHeap), binding tier 3,
    // enhanced barriers. Everything else is optional and has a fallback path.
    if (f.shaderModel < D3D_SHADER_MODEL_6_6) f.missing += "Shader Model 6.6; ";
    if (f.binding < D3D12_RESOURCE_BINDING_TIER_3) f.missing += "Resource binding tier 3; ";
    if (!f.enhancedBarriers) f.missing += "Enhanced barriers (update the graphics driver); ";
    return f;
}
```

### N2. One bindless root signature
```cpp
// Phase 3 (native): one root signature for every graphics and compute pipeline.
// Shaders reach all textures and buffers by index (SM 6.6 ResourceDescriptorHeap / SamplerDescriptorHeap).
#include <directx/d3d12.h>
#include <directx/d3dx12.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
// Root parameters, cheapest first:
//   0: 16 root constants (b0)  - per draw: object index, material index, flags
//   1: root CBV (b1)           - per pass: camera, jitter, time (GPU virtual address, no descriptor)
//   2: root CBV (b2)           - per frame: sun, exposure, settings
ComPtr<ID3D12RootSignature> makeBindlessRootSignature(ID3D12Device* device) {
    CD3DX12_ROOT_PARAMETER1 params[3];
    params[0].InitAsConstants(16, 0);
    params[1].InitAsConstantBufferView(1, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC_WHILE_SET_AT_EXECUTE);
    params[2].InitAsConstantBufferView(2, 0, D3D12_ROOT_DESCRIPTOR_FLAG_DATA_STATIC);
    D3D12_STATIC_SAMPLER_DESC samplers[4]{}; // The common ones are static: no descriptors, no heap lookups.
    const D3D12_FILTER filters[4]{D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_FILTER_ANISOTROPIC,
                                  D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT};
    for (UINT i = 0; i < 4; i++) {
        auto& s = samplers[i];
        s.Filter = filters[i];
        s.AddressU = s.AddressV = s.AddressW = i == 3 ? D3D12_TEXTURE_ADDRESS_MODE_BORDER : D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        s.MaxAnisotropy = 8, s.MaxLOD = D3D12_FLOAT32_MAX, s.ShaderRegister = i;
        s.ComparisonFunc = i == 3 ? D3D12_COMPARISON_FUNC_GREATER_EQUAL : D3D12_COMPARISON_FUNC_NEVER; // Reversed Z.
        s.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_BLACK;
        s.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }
    CD3DX12_VERSIONED_ROOT_SIGNATURE_DESC desc;
    desc.Init_1_1(3, params, 4, samplers,
                  D3D12_ROOT_SIGNATURE_FLAG_CBV_SRV_UAV_HEAP_DIRECTLY_INDEXED | D3D12_ROOT_SIGNATURE_FLAG_SAMPLER_HEAP_DIRECTLY_INDEXED);
    ComPtr<ID3DBlob> blob, errors;
    if (FAILED(D3DX12SerializeVersionedRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1_1, &blob, &errors)))
        return nullptr;
    ComPtr<ID3D12RootSignature> root;
    device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root));
    return root;
}
```

### N3. Barriers from the FrameGraph
Each FrameGraph pass declares a `Use` for each resource. Before the pass, the graph compares each resource's last use with the new one and adds the transition to a `BarrierBatch`, then flushes once.

```cpp
// Phase 3 (native): FrameGraph resource uses -> enhanced barriers, batched per pass.
#include <directx/d3d12.h>
#include <vector>
enum class Use : uint8_t { None, RenderTarget, DepthWrite, DepthRead, ShaderRead, Storage, CopySrc, CopyDst, Present };
struct UseInfo { D3D12_BARRIER_SYNC sync; D3D12_BARRIER_ACCESS access; D3D12_BARRIER_LAYOUT layout; };
constexpr UseInfo info(Use u) {
    switch (u) {
    case Use::RenderTarget: return {D3D12_BARRIER_SYNC_RENDER_TARGET, D3D12_BARRIER_ACCESS_RENDER_TARGET, D3D12_BARRIER_LAYOUT_RENDER_TARGET};
    case Use::DepthWrite:   return {D3D12_BARRIER_SYNC_DEPTH_STENCIL, D3D12_BARRIER_ACCESS_DEPTH_STENCIL_WRITE, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE};
    case Use::DepthRead:    return {D3D12_BARRIER_SYNC_DEPTH_STENCIL | D3D12_BARRIER_SYNC_ALL_SHADING, D3D12_BARRIER_ACCESS_DEPTH_STENCIL_READ | D3D12_BARRIER_ACCESS_SHADER_RESOURCE, D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_READ};
    case Use::ShaderRead:   return {D3D12_BARRIER_SYNC_ALL_SHADING, D3D12_BARRIER_ACCESS_SHADER_RESOURCE, D3D12_BARRIER_LAYOUT_SHADER_RESOURCE};
    case Use::Storage:      return {D3D12_BARRIER_SYNC_ALL_SHADING, D3D12_BARRIER_ACCESS_UNORDERED_ACCESS, D3D12_BARRIER_LAYOUT_UNORDERED_ACCESS};
    case Use::CopySrc:      return {D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COPY_SOURCE, D3D12_BARRIER_LAYOUT_COPY_SOURCE};
    case Use::CopyDst:      return {D3D12_BARRIER_SYNC_COPY, D3D12_BARRIER_ACCESS_COPY_DEST, D3D12_BARRIER_LAYOUT_COPY_DEST};
    case Use::Present:      return {D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_PRESENT};
    default:                return {D3D12_BARRIER_SYNC_NONE, D3D12_BARRIER_ACCESS_NO_ACCESS, D3D12_BARRIER_LAYOUT_UNDEFINED};
    }
}
class BarrierBatch {
  public:
    // before = Use::None for a transient target whose old contents don't matter (aliasing): layout UNDEFINED, discard.
    void texture(ID3D12Resource* r, Use before, Use after, bool discard = false) {
        if (before == after && after != Use::Storage) return; // Storage -> Storage still needs a UAV barrier.
        const UseInfo a = info(before), b = info(after);
        D3D12_TEXTURE_BARRIER t{};
        t.SyncBefore = a.sync, t.SyncAfter = b.sync, t.AccessBefore = a.access, t.AccessAfter = b.access;
        t.LayoutBefore = a.layout, t.LayoutAfter = b.layout, t.pResource = r;
        t.Subresources.IndexOrFirstMipLevel = 0xffffffff; // All subresources.
        t.Flags = discard ? D3D12_TEXTURE_BARRIER_FLAG_DISCARD : D3D12_TEXTURE_BARRIER_FLAG_NONE;
        textures.push_back(t);
    }
    void buffer(ID3D12Resource* r, Use before, Use after) {
        const UseInfo a = info(before), b = info(after);
        buffers.push_back({a.sync, b.sync, a.access, b.access, r, 0, UINT64_MAX});
    }
    void flush(ID3D12GraphicsCommandList7* list) { // One call per pass boundary, not one per resource.
        D3D12_BARRIER_GROUP groups[2];
        UINT n = 0;
        if (!textures.empty()) groups[n++] = {D3D12_BARRIER_TYPE_TEXTURE, UINT32(textures.size()), {}}, groups[n - 1].pTextureBarriers = textures.data();
        if (!buffers.empty()) groups[n++] = {D3D12_BARRIER_TYPE_BUFFER, UINT32(buffers.size()), {}}, groups[n - 1].pBufferBarriers = buffers.data();
        if (n) list->Barrier(n, groups);
        textures.clear(), buffers.clear();
    }

  private:
    std::vector<D3D12_TEXTURE_BARRIER> textures;
    std::vector<D3D12_BUFFER_BARRIER> buffers;
};
```

Extension: **split barriers.** Start the transition right after the last writer (`SyncAfter = NONE`) and finish it before the first reader. The GPU can then do the transition while other work runs. Add this once the basic version passes validation.

### N4. Aliasing transient targets
- The FrameGraph already knows each resource's first and last pass.
- Sort transient textures by size. Greedily place each at the lowest heap offset whose earlier occupants' lifetimes don't overlap. Create them as placed resources through D3D12MA (`CreateAliasingResource`, or your own placement in a heap from `AllocateMemory`).
- First use: `LayoutBefore = UNDEFINED` and `FLAG_DISCARD` in the barrier (listing 4, `discard = true`), or a full clear.
- **Acceptance:** VRAM of transient targets (PIX memory view) down against committed resources, identical images, no GBV errors.

### N5. Per-frame uploads
```cpp
// Phase 3 (native): per-frame constants and small uploads. CPU writes straight into VRAM when the
// GPU upload heap exists (Resizable BAR); otherwise into system memory that the GPU reads over PCIe.
#include <directx/d3d12.h>
#include <wrl/client.h>
#include <cstdint>
using Microsoft::WRL::ComPtr;
class FrameRing {
  public:
    static constexpr uint32_t Frames = 2; // Frames in flight. Matches the swap chain's maximum latency.
    bool init(ID3D12Device* device, uint64_t bytesPerFrame, bool gpuUploadHeap) {
        per = (bytesPerFrame + 255) & ~uint64_t(255);
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = gpuUploadHeap ? D3D12_HEAP_TYPE_GPU_UPLOAD : D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, d.Width = per * Frames, d.Height = 1, d.DepthOrArraySize = 1, d.MipLevels = 1;
        d.SampleDesc.Count = 1, d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer))))
            return false;
        D3D12_RANGE none{0, 0};
        buffer->Map(0, &none, reinterpret_cast<void**>(&cpu)); // Stays mapped. Write only: never read it back.
        gpu = buffer->GetGPUVirtualAddress();
        return true;
    }
    void beginFrame(uint32_t frameIndex) { base = (frameIndex % Frames) * per, used = 0; } // After the fence for that slot.
    struct Slice { void* cpu; D3D12_GPU_VIRTUAL_ADDRESS gpu; };
    Slice alloc(uint64_t bytes, uint64_t align = 256) { // 256: constant buffer alignment.
        used = (used + align - 1) & ~(align - 1);
        if (used + bytes > per) return {nullptr, 0};    // Budget exceeded: the caller falls back or waits.
        Slice s{cpu + base + used, gpu + base + used};
        used += bytes;
        return s;
    }

  private:
    ComPtr<ID3D12Resource> buffer;
    uint8_t* cpu = nullptr;
    D3D12_GPU_VIRTUAL_ADDRESS gpu = 0;
    uint64_t per = 0, base = 0, used = 0;
};
```

### N6. Async compute
```cpp
// Phase 3 (native): a compute pass on the compute queue, overlapping the shadow and depth passes.
// Example: SSAO needs last frame's depth? No - it needs this frame's depth, so it overlaps the
// *opaque* pass instead, and the composite waits for it. Plant culling and light clustering need
// only the camera, so they can start at the top of the frame, overlapping shadows.
#include <directx/d3d12.h>
#include <cstdint>
struct Queues {
    ID3D12CommandQueue* graphics;
    ID3D12CommandQueue* compute;
    ID3D12Fence* computeDone;   // Signalled by the compute queue.
    ID3D12Fence* graphicsReady; // Signalled by the graphics queue.
    uint64_t value = 0;
};
// Order of submission for one frame (each list recorded in parallel beforehand):
//   compute:  [cull plants + cluster lights] --signal A
//   graphics: [shadows]                         (runs at the same time as the compute work)
//   graphics: wait A, [depth prepass] --signal B
//   compute:  wait B, [SSAO + AO blur] --signal C
//   graphics: [opaque without AO-dependent parts], wait C, [composite + transparent + post]
void submitFrame(Queues& q, ID3D12CommandList* cull, ID3D12CommandList* shadows, ID3D12CommandList* depth, ID3D12CommandList* ao,
                 ID3D12CommandList* opaque, ID3D12CommandList* rest) {
    const uint64_t a = ++q.value, b = ++q.value, c = ++q.value;
    q.compute->ExecuteCommandLists(1, &cull);
    q.compute->Signal(q.computeDone, a);
    q.graphics->ExecuteCommandLists(1, &shadows);
    q.graphics->Wait(q.computeDone, a);
    q.graphics->ExecuteCommandLists(1, &depth);
    q.graphics->Signal(q.graphicsReady, b);
    q.compute->Wait(q.graphicsReady, b);
    q.compute->ExecuteCommandLists(1, &ao);
    q.compute->Signal(q.computeDone, c);
    q.graphics->ExecuteCommandLists(1, &opaque);
    q.graphics->Wait(q.computeDone, c);
    q.graphics->ExecuteCommandLists(1, &rest);
}
```

**Acceptance:** PIX shows the compute work overlapping shadows and opaque. Frame GPU time improves against the direct-queue-only switch. Images are identical.

### N7. Recording on several threads
- Per worker and frame slot: a command allocator and an `ID3D12GraphicsCommandList7`.
- Each FrameGraph pass, or chunk of draws within a pass, records on a worker (`inParts`, or the job system with the priorities from the first report).
- The main thread submits the lists in graph order, with the fences from N6.
- Use root constants for the object and material index per draw, so recording a draw is: set constants, set vertex and index buffer views, draw.

### N8. Streaming through the copy queue
- Create a copy queue and fence. Region loads record copies from upload memory, or from DirectStorage requests, into final resources.
- When a region becomes visible (stage `Render` in step 5c of the first report), the graphics queue waits on the copy fence value of that region.
- Buffers and textures created on the copy queue begin in `COMMON` or `UNDEFINED` layout. The first graphics use needs a barrier.
- Budget: keep the bytes per frame from step 5e of the first report, now applied to the copy queue.

### N9. PSOs natively
- Build all PSOs known for a level on workers, behind the loading screen, from the list recorded in earlier runs.
- Store them in one `ID3D12PipelineLibrary` file per game and driver. `StorePipeline` after creation, `LoadGraphicsPipeline` before it. The library serializes to one blob at exit.
- Later: export an SODB for Advanced Shader Delivery when the game ships on a supporting store.

---

# Part V: Ranking

| # | Step | Phase | Targets | Expected effect | Size | Risk |
|---|---|---|---|---|---|---|
| 1 | P2 PSO disk cache | 1 | Hitches on later starts | Most first-use PSO hitches gone after the first run | Small | Low |
| 2 | P1 Agility SDK | 1 | Feature access, consistency | Same runtime on every Windows 10/11 machine | Small | Low |
| 3 | P4 Frame latency 2 (or 1) | 1 | Input latency | One frame less of queued latency | Small | Low |
| 4 | P3 DXIL and flags | 1 | D3D12 correctness, shader speed | Measure | Small | Low |
| 5 | P5 Diagnostics | 1 | Development speed | Readable device-removed reports | Small | None |
| 6 | P6 Filming on D3D12, remove D3D11 | 1 | Ends phase 1 | — | Small | Low |
| 7 | N2 Bindless and N7 parallel recording | 3 | CPU | Recording cost per draw drops. Fewer PSOs | Large | Medium |
| 8 | N3 Enhanced barriers | 3 | GPU sync | Fewer stalls, discarded transient layouts | Medium | Medium (validation) |
| 9 | N4 Aliasing | 3 | VRAM | Lower transient memory | Medium | Medium |
| 10 | N6 Async compute | 3 | GPU | Plant culling, SSAO, volumetrics overlap raster work | Medium | Medium (measure per GPU) |
| 11 | N8 Copy queue (+ DirectStorage later) | 3 | Streaming | Uploads no longer on the graphics queue | Medium | Low |
| 12 | N5 GPU upload heap | 3 | CPU/PCIe | One copy less per frame for constants | Small | Low (has fallback) |
| 13 | N9 Pipeline library, then ASD | 3+ | Hitches | First-start compile shorter. ASD removes it on supporting stores | Medium | Low |
| — | VRS, mesh shaders, work graphs, DXR | — | — | Only if profiling justifies it | — | — |

**For one developer:**
- **Phase 1 (P1–P7)** is a set of small, independent changes. Each is useful on its own, and P2 is the best return of all.
- **Phase 3** is large. N1–N3 plus N7 are the minimum for a working backend. N4–N9 can come one at a time after the native backend matches bgfx. **Don't start async compute or aliasing before the basic backend passes GBV with no errors.**

---

## References
- DirectX Developer Blog: *Announcing Shader Model 6.9 Retail and New D3D12 Improvements* (26 Feb 2026). https://devblogs.microsoft.com/directx/shader-model-6-9-retail-and-more/
- DirectX Developer Blog: *Agility SDK 1.620 Retail and 1.722 Preview* (28 Oct 2026). https://devblogs.microsoft.com/directx/agilitysdk-1-620-retail-and-1-722-preview/
- DirectX 12 Agility SDK downloads, with 1.621 release notes (Dec 2026). https://devblogs.microsoft.com/directx/directx12agility/
- *Advanced Shader Delivery is Available Now Across Hardware* (21 Oct 2026). https://devblogs.microsoft.com/directx/advanced-shader-delivery-is-available-now-across-hardware/
- D3D12 Enhanced Barriers (Microsoft Learn, drivers). https://learn.microsoft.com/en-us/windows-hardware/drivers/display/enhanced-barriers
- D3D12 GPU Upload Heaps spec. https://microsoft.github.io/DirectX-Specs/d3d/D3D12GPUUploadHeaps.html. NVIDIA: *Optimizing DX12 Resource Uploads Using GPU Upload Heaps*. https://developer.nvidia.com/blog/optimizing-dx12-resource-uploads-to-the-gpu-using-gpu-upload-heaps/. AMD GPUOpen: *Effective Use of D3D12_HEAP_TYPE_GPU_UPLOAD*. https://gpuopen.com/learn/using-d3d12-heap-type-gpu-upload/
- D3D12 Shader Cache APIs and ASD specs. https://microsoft.github.io/DirectX-Specs/d3d/ShaderCache.html
- Work graphs spec (background only). https://microsoft.github.io/DirectX-Specs/d3d/WorkGraphs.html
- DirectStorage and GDeflate. https://github.com/microsoft/DirectStorage
- DirectX-Headers (MIT), used to compile the listings. https://github.com/microsoft/DirectX-Headers
- D3D12 Memory Allocator (MIT). https://github.com/GPUOpen-LibrariesAndSDKs/D3D12MemoryAllocator
- DirectXShaderCompiler. https://github.com/microsoft/DirectXShaderCompiler
- bgfx source at the pinned revision: `src/renderer_d3d12.cpp` (PSO requests, cache callback, queue, barriers, indirect), `src/dxgi.cpp` (swap chain, tearing, waitable object, frame latency), `include/bgfx/bgfx.h` (`CallbackI`, `Resolution::maxFrameLatency`).
