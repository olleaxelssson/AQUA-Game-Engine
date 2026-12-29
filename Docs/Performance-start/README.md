# Is "where to start" the right place to start?

29 December 2026. Runtime at `08f20f5`, Release, Windows x64, Core i5-13400F, RTX 3050 OEM, Direct3D 11. The research changed no engine code, asset or setting. Step 3 was done after it.

The advice under test, from the end of the answer about performance techniques:

> Profile an optimized build with Tracy, Superluminal or the Visual Studio profiler, and check whether you are CPU-bound or GPU-bound. If lowering the resolution raises the frame rate, the GPU is the limit, and most CPU tricks won't help. For CPU-bound games, time slicing, a spatial grid and removing per-frame allocations are good first candidates.

## Conclusions

1. **The first half holds. The second half does not fit AQUA today.** Measure first and find the limit first. Do not start with time slicing, a grid or allocations.
2. **The one heavy scene measured, Forest, is limited by the graphics card.** At 1080p a frame took 6.4 ms, of which the CPU needed 1.5 ms to submit.
3. **The simulation is not a bottleneck in any level in the repository.** All 36 levels took 0.16 ms or less per step on average, against a budget of 8.33 ms at 120 steps a second.
4. **Large crowds would change that.** 200 fighters cost 4.4 ms a step, and 400 cost 15 ms, which is more than real time allows.
5. **For crowds, the best first fix was not on the list: stop recomputing positions.** Reading each position once per step made a trial flock of 200 about 14 times faster. A grid on top gave a further 1.5 times.
6. **Allocations should come off the list.** They account for an estimated 1 to 3 % of the CPU work measured.
7. **Use the tools that are already here before adding Tracy.** AQUA has a CPU timeline, GPU time per pass and cost per script. Two gaps limit them (see First steps).

### The order that should replace it

| | Do this | When |
|---|---|---|
| 1 | Choose a level, a resolution and a target frame time | Always |
| 2 | Find the limit from GPU time and the two bgfx wait counters. Use the resolution test as a cross-check | Always |
| 3 | GPU-bound: work on the most expensive pass. In Forest that is trees, in the color and depth passes | Forest now |
| 4 | CPU-bound: read **Timeline** and **Scripts in play**, and fix the largest entry | When a level shows it |
| 5 | Crowds: share positions, then make sight checks cheaper, then even out the slices, then consider a grid | From about 100 fighters or 200 birds |
| 6 | Allocations | Only if a profile names them |

## Each point

### 1. "Profile an optimized build" — holds

**Evidence.** Microsoft says that numbers from Release builds are the most precise, and that a debugger changes timings ([Visual Studio profiling](https://learn.microsoft.com/en-us/visualstudio/profiling/running-profiling-tools-with-or-without-the-debugger)). The build scripts already use Release ([BuildEngine.cmd:5](../../Scripts/BuildEngine.cmd), [BuildStudio.cmd:5](../../Scripts/BuildStudio.cmd)).

**Depends on.** Debug symbols, for a sampling profiler to name engine functions. The build has none: the Release flags are `/O2 /Ob2 /DNDEBUG`, and there are no `.pdb` files in the engine build folders. `/Zi` does not affect optimization ([Microsoft](https://learn.microsoft.com/en-us/cpp/build/reference/z7-zi-zi-debug-information-format)). It does turn on `/DEBUG`, which changes the linker default to `NOREF,NOICF` ([Microsoft](https://learn.microsoft.com/en-us/cpp/build/reference/opt-optimizations)), so set `/OPT:REF` and `/OPT:ICF` again.

**Risk.** A larger build, and symbols that must stay out of exported games.

### 2. "With Tracy, Superluminal or Visual Studio" — too early

**Evidence.** The engine has scoped CPU timing, a timeline of 300 frames and export for Perfetto ([log.hpp:43](../../Runtime/include/engine/log.hpp)). Studio shows GPU passes and the cost of each script type ([developer.inl:2404](../../Studio/developer.inl)). I found no Tracy or Superluminal hooks in the engine's own code, and neither the Visual Studio IDE nor its command-line profiler. Windows' own `wpr` is installed.

**Limits of the built-in tools.**
- Studio calls `profileFrame()` ([main.cpp:3224](../../Studio/main.cpp)). The Player never does, so an exported game has no timeline.
- `Components` and `Physics` are single scopes. They show that a step is slow. **Scripts in play** shows which type. Neither shows which function.
- Studio includes the cost of the editor. Its frame time is not that of the game.

| Option | Good for | Cost |
|---|---|---|
| Built-in tools | Which system, pass or script | None |
| Superluminal | Which function. Samples at 8 kHz ([docs](https://superluminal.eu/docs/documentation.html)) | Symbols, and a separate program |
| Tracy | Live view, sampling and Direct3D 11 zones ([README](https://github.com/wolfpld/tracy)) | A dependency, and marks in the code |
| `wpr` | Waits and other programs | Symbols, and more work to read |

**Recommendation.** Built-in first. Add a sampling profiler when it names a system but not the cause. Prices and overhead of the external tools were not checked.

### 3. "Check CPU-bound or GPU-bound" — holds, with a better method here

**Test.** Medians of 130 frames per row, without VSync, on two threads as in the real host.

| Case | Frame ms | Submit ms | GPU ms | `waitRender` | `waitSubmit` | Limit |
|---|---:|---:|---:|---:|---:|---|
| Forest 1080p | 6.38 | 1.52 | 6.33 | 4.83 | 0.00 | GPU |
| 25,600 boxes 1080p | 6.41 | 6.38 | 1.76 | 0.00 | 5.97 | CPU |
| Forest 1080p, 15 ms of CPU work added | 16.62 | 16.59 | 6.52 | 0.00 | 16.23 | CPU |
| Forest 1080p, render thread asleep | 31.00 | 1.62 | 7.17 | 29.38 | 0.00 | Neither |

**How to read it.**
- GPU time close to frame time, and a high `waitRender`: the graphics card.
- GPU time far below frame time, and a high `waitSubmit`: the CPU, on the app thread.
- A high `waitRender` with low GPU time: something holds the render thread. `waitRender` alone is therefore not proof of a GPU limit.

bgfx already provides both counters ([bgfx.h:1231](../../ThirdParty/bgfx/include/bgfx/bgfx.h)). Since entry 186 of the log, the Performance panel of Studio shows them.

**Risks.**
- VSync hides the answer. The Player has it on unless the setting or a test route turns it off ([main.cpp:540](../../Player/main.cpp)). Intel also advises capturing again without it ([Intel](https://www.intel.com/content/www/us/en/docs/gpa/cookbook/2025-1/identify-basic-gpu-cpu-bound-scenarios.html)).
- GPU times arrive some frames late. Match them with `gpuFrameNum`.
- The limit belongs to a scene, a size and a computer, not to a game.

### 4. "If lower resolution raises the frame rate, the GPU is the limit" — holds, but only in one direction

| Frame ms | 640×360 | 1280×720 | 1920×1080 | 2560×1440 |
|---|---:|---:|---:|---:|
| Forest | 1.9–2.0 | 3.8 | 6.4 | 9.9 |
| 25,600 boxes | 6.5–7.5 | 7.0–7.2 | 6.4–8.2 | 6.4–9.9 |

The test classified both scenes correctly. With 15 ms of added CPU work, Forest took 16.6 ms at both 360p and 1080p, also correct.

**What it cannot tell you.**
- **No change does not prove a CPU limit.** Vertex work, shadow maps of a fixed size and VSync do not follow the resolution either. Unreal's guide gives vertex processing as the likely cause ([Unreal 4.26](https://docs.unrealengine.com/4.26/TestingAndOptimization/PerformanceAndProfiling/GPU), seen only as a search extract).
- **It is not a pure pixel test in AQUA.** Detail is chosen by error in pixels, so a smaller picture also has fewer triangles: 336,260 counted at 1440p and 176,414 at 360p. That count leaves out plants chosen on the GPU.
- **The limit moves.** At 360p, Forest is nearly balanced: 2.0 ms submit and 1.9 ms GPU.
- **Drawn size** can change the resolution by itself ([lighting.cpp:5198](../../Runtime/src/lighting.cpp)). Fix it before the test.

### 5. "Most CPU tricks won't help when GPU-bound" — holds

**Evidence.** An earlier change cut CPU submit in Forest from 1.454 to 1.291 ms, and the frame stayed at 3.77 to 3.79 ms ([Implementation.md](../Triangle-rendering/Implementation.md)). Skipping hidden depth samples on the GPU raised 1080p from 168.6 to 175.5 FPS ([Forest.md](../Triangle-rendering/Forest.md)).

**Exception.** Some CPU work removes GPU work. Culling, detail levels and impostors run partly on the CPU. Impostors take Forest from 15.5 to 6.66 ms on foot ([Distance-detail.md](../Distance-detail.md)). Judge a change by which processor it saves.

**Where the GPU time goes.** On foot at 1080p: color 2.36, depth 1.98 and sun shadows 1.08 of 6.30 ms. Leaving out near trees saves 3.2 ms, and far trees 1.2 ms.

### 6. "Time slicing" — already used, and the main case is uneven

**Already there.** `Senses` looks every 0.1 s ([brain.cpp:515](../../Runtime/src/brain.cpp)). A far `Brain` thinks in one of four steps ([brain.cpp:1151](../../Runtime/src/brain.cpp)). Agents wait 0.2 s between path searches, and sound paths 0.02 s.

**The flaw.** `Senses` spreads objects over six starts that are 1/60 s apart ([brain.cpp:426](../../Runtime/src/brain.cpp)). The game runs 120 steps a second, so about every second step has nothing to do.

| 200 characters, `Senses` only | Mean ms | Median | p95 | Nearly idle steps |
|---|---:|---:|---:|---:|
| 120 steps a second | 2.35 | 0.42 | 4.93 | 54 % |

An even spread would bring the peak close to the mean, about half. That is an inference, not a test. **The total work would stay the same.** At 60 FPS there are two steps per frame, which already hides part of the unevenness.

**Affects.** Reaction time, and the order of random events in recorded plays.

**Alternatives.** Slice by distance or importance, as the far `Brain` does. Unreal has a [Significance Manager](https://dev.epicgames.com/documentation/en-us/unreal-engine/significance-manager-in-unreal-engine) and [tick intervals](https://dev.epicgames.com/documentation/en-us/unreal-engine/actor-ticking-in-unreal-engine) for this. Also spread area effects: 400 auras that fire together had a worst step of 25 ms, and 9 ms when spread. Their mean did not change.

### 7. "A spatial grid" — right problem, wrong first fix

**The problem is real.** Cost grows with the square of the count.

| Mean ms per step | 50 | 100 | 200 | 400 | 800 |
|---|---:|---:|---:|---:|---:|
| Fighters with `Senses` and `Brain` | 0.42 | 1.36 | 4.38 | 15.1 | 59.6 |
| Birds with `FlockingComponent` | 0.15 | 0.60 | 2.28 | 9.12 | 36.0 |

**The first cause is `position()`.** For objects without a dynamic body it builds a whole matrix and walks up the parents on each call ([component.cpp:3585](../../Runtime/src/component.cpp)). A flock asks for each neighbor's position, for each bird ([FlockingComponent.cpp:25](../../GameScripts/FlockingComponent.cpp)).

| Trial flock, median ms | 50 | 200 | 400 | 800 |
|---|---:|---:|---:|---:|
| As shipped | 0.15 | 2.4 | 9.4 | 37.5 |
| Positions read once per step | 0.02 | 0.17 | 0.54 | 1.9 |
| The same, with a grid | 0.02 | 0.11 | 0.24 | 0.51 |

The trial reads all positions at the start of a step. The shipped code sees birds that already moved in that step, so the motion is not identical.

**`Senses` needs something else.** With sight cut from 16 m to 1 m, 200 characters fell from about 2.9 to 0.6 ms. So about 80 % of the cost belongs to pairs within reach, mostly sight rays, and a grid would keep those. It could save at most the other 20 % in this layout. Fewer rays would help more: skip foes that are already known, or limit the rays per look.

**Already there.** Avoidance uses a hash of 4 m cells ([component.cpp:1715](../../Runtime/src/component.cpp)), and Jolt has a broad phase. `Components::around` uses neither and visits every object ([component.cpp:2739](../../Runtime/src/component.cpp)): 0.27 ms per call at 2,000 objects. A box query through Jolt took under 0.001 ms. It is not a drop-in replacement, because `around` also finds objects without a body.

**Trade-off.** A grid must follow what moves, and for few objects it may not be worth it ([Game Programming Patterns](https://gameprogrammingpatterns.com/spatial-partition.html)). At 50 birds it gave nothing.

### 8. "Remove per-frame allocations" — not supported here

| | Allocations | Estimated cost | Share |
|---|---:|---:|---:|
| Simulation step, most cases | 5 | under 0.001 ms | — |
| 200 fighters, per step | 839 | 0.04 ms | 0.8 % |
| Forest at 1080p, per frame on the app thread | 1,063 | 0.05 ms | 3 % of submit |

The estimate uses 44 ns for a small `new` and `delete`, measured in a tight loop on one thread. Real calls can cost more through cache misses and locks. Even at three times the cost it stays a minor item. Worker threads and Jolt's allocator were not counted.

**Contradicting evidence from this project.** Reusing lists made the forest 15 % slower ([DEVELOPMENT_LOG.md:720](../DEVELOPMENT_LOG.md)).

**When it does matter.** Frame spikes from large or many allocations, or a long session with fragmentation. Pools also keep memory that is not in use ([Game Programming Patterns](https://gameprogrammingpatterns.com/object-pool.html)).

## First steps

1. **Set the target. No code.** Choose one level that you will ship, a resolution and a frame time. Forest at 1080p already takes 6.4 ms here, so without a target there may be nothing to fix.
2. **Take a baseline. No code.** Turn VSync off, press **F4** and use **Record 600 frames**. For Forest-like scenes use Canopy, which writes `passes.csv`. Repeat three times. *Done when* you can name the limit and the largest pass or scope.
3. **Show the two wait counters. Done on 29 December 2026.** Forest with full detail reads as GPU, and a level with 25,600 boxes as CPU. Forest with normal detail at 720p is nearly balanced in Studio, because the editor adds CPU work.
4. **Make the Player measurable.** Call `profileFrame()` there, and save the timeline on a command-line option. *Done when* an exported game writes a trace that Perfetto opens.
5. **Add a build with symbols.** A separate folder with `/Zi`, `/OPT:REF` and `/OPT:ICF`. *Done when* a sampling profiler names functions in `component.cpp`, and FPS matches Release.
6. **Then follow the limit.** For Forest: near trees in the color and depth passes, with the image checks from the triangle study.
7. **Only if you plan crowds:** read positions once per step in `FlockingComponent`, and measure at 50, 200 and 400. Then `Senses`.

## What was verified, and what was not

**Measured for this report.** The tables in points 3, 4, 6, 7 and 8, and the 36 levels. One computer, with other light work on it. The box scene varied between runs by up to 55 %, so use it for the direction only.

**Read in the code.** Every linked line, at `08f20f5`.

**From earlier project measurements, not repeated.** The pass times and tree costs of Forest, the culling and submit changes, and the test with reused lists.

**Inferred.** The gain from an even spread, the cost of allocations, and the split of `Senses` into rays and pair checks.

**Not confirmed.**
- The limit in levels other than Forest. Only their simulation was timed, not their drawing.
- Real play. The 36 levels ran for five seconds with a player that stood still, without sound, regions or input. The fighters and birds are synthetic. The largest use of `Senses` found in a level is about ten characters.
- Vulkan, Direct3D 12, OpenGL, other graphics cards and slower processors. A weaker CPU could move the limit.
- The Unreal page refused a direct read. Parts of the Superluminal page were only read as a summary.

## Repeat it

The probes are beside this file: `cpu.cpp` (crowds, searches, allocations), `more.cpp` (flock trial), `real.cpp` (levels, spread of `Senses`) and `res.cpp` (resolution and waits). Their results are in the `.txt` files. Copy the folder outside the repository, create `cpu_o`, `more_o`, `res_o`, `real_o` and `gs_o`, and run `build.cmd cpu`, `more`, `res` or `real`. They link the library in `build/engine`, so run `Scripts/BuildEngine.cmd` first. Run one at a time.
