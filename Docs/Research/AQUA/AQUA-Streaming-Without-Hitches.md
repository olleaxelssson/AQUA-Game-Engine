# Streaming without hitches in AQUA
### Research report 3 · World streaming for the first milestone and for open worlds · January 2027

**The question.** The milestone says: *a second area streams in without a visible hitch.* This report looks at what AQUA does today when a region loads and unloads, line by line, and where single long frames can come from. It then covers how shipped engines solve the same problem, and gives an ordered plan with code and acceptance tests. It also covers what open-world streaming needs beyond the milestone: cells, stand-ins, memory budgets and large coordinates.

**Sources and verification.**
- I read `Runtime/src/world.cpp` (all of it), `Lighting::request` and `Lighting::poll` in `lighting.cpp`, `Physics::add` in `physics.cpp`, `Components::add` in `component.cpp`, and the calls in `Player/main.cpp`, all at `58d10a4`.
- External sources: Jolt's architecture documentation, Epic's World Partition documentation and streaming hitch guides, and the Insomniac GDC talks. Links are at the end.
- **I haven't measured anything.** Where this report says "likely long", that's a judgement from reading the code. Step 1 of the plan exists to turn those judgements into numbers.
- The code in Part IV is written against the code at `58d10a4`, but it isn't compiled: it changes internal classes I can't build here. Treat it as a detailed guide, not a finished patch.

---

## Summary
1. **Loading is already on a worker, and that's the right base.** The region's level file, its physics shapes and its sound clips are all prepared in a job (`load()` in `world.cpp`). Mesh and texture decoding also run on jobs (`Lighting::request`).
2. **Everything after loading happens in one frame on the main thread:**
   - moving objects into slots
   - creating physics bodies one by one with `CreateAndAddBody`
   - creating every component (which runs game script constructors)
   - adding sounds
   - a `Lighting::request` that walks *every object in the level*

   That's where the hitch most likely comes from, and its cost grows with region size.
3. **GPU uploads have no per-frame budget.** `Lighting::poll` uploads *all* meshes whose jobs finished in one frame, and creates every new texture in that frame. Only texture *resizes* are limited to one per frame. A region with many assets finishes its jobs at about the same time, so the uploads land in the same frame, on the main thread and then on bgfx's render thread.
4. **Unloading is also done in one frame:** removing components, emptying slots and releasing imports. Unloading hitches are as visible as loading ones.
5. **Shipped engines solve this the same way:**
   - Split entry into stages.
   - Give each stage a time budget per frame, and hide new content until the region is complete.
   - Add physics bodies in batches prepared on workers. Jolt has an API for exactly this.
   - Budget uploads in bytes per frame.
   - Start loading early enough (the distance comes from speed and load time) that the "must finish now" fallback never runs.
6. **For open worlds, later:** a cell grid generated from the level, instead of hand-placed regions; merged stand-ins (HLOD) for distant cells; a memory budget that decides what loads; and a coordinate system that holds up far from the origin. None of these is needed for the milestone.

---

# Part I: What happens today

## 1. The timeline of a region
From `Regions::update` (`world.cpp`), called once per frame from the Player's play loop (`regions->update(body->feet())`, line ~1956, with `wait = false`):

| # | Where | What | Thread | Cost grows with |
|---|---|---|---|---|
| 1 | `update` | Player within `distance`: start `load(file, at)` as a job | main (fast) | — |
| 2 | `load()` | Read the level file, move roots by the region's offset, **`Physics::shapes`** (build collision shapes), **`loadSounds`** (decode clips) | **worker** | file size, shapes, sounds |
| 3 | `update` | Each frame: is the job ready? At most one region enters per frame | main (fast) | — |
| 4 | `enter()` | Give out slots, move objects in, remap references | **main** | objects |
| 5 | `enter()` | If progress was saved: match rows, rebuild | **main** | objects |
| 6 | `Physics::add` | For each object: copy it, fill `BodyCreationSettings`, **`CreateAndAddBody`**, register sensors and listeners | **main** | bodies |
| 7 | `placeBodies` | Put saved poses back | **main** | bodies |
| 8 | `Components::add` | For each component: check, fill fields, **`type.make(full)`**, which runs script constructors | **main** | components, and whatever the scripts do |
| 9 | `Sounds::add` | Register sound sources (clips were decoded in 2) | **main** | sounds |
| 10 | `Physics::ground` | Ground extent of the region | **main** | bodies |
| 11 | `hold()` | Walk *all* dynamic objects of the world, hold or release them | **main** | **whole world** |
| 12 | Player | `update` returned true, so **`gpu->request(level, jobs)`** | **main** | **whole world** |
| 13 | `Lighting::request` | `level.validate()`; walk **every object** to collect meshes, images and terrain maps; start jobs for new ones; prune caches | main, jobs for decoding | **whole world** |
| 14 | `Lighting::poll` (later frames) | **Upload every finished mesh**; create every new texture (`createTexture2D` with `makeRef`, so no copy, but bgfx uploads it at the next `frame()`) | main, then bgfx render thread | bytes finishing together |
| 15 | bgfx `frame()` | Copies to the GPU | render thread | bytes |

**Steps 4 to 13 happen in the same frame.** Step 14 happens a few frames later, whenever the jobs finish, and often in one frame for all of them.

The existing safety path is sound: when the player is already within half the load distance and the job isn't ready (`late`), `update` waits, so nobody falls through the world. `waits()` counts these. **In a well-tuned game this count stays at 0.**

## 2. Unloading
`leave()` runs when the player is more than 1.25 × `distance` away:
- Collect the pose and row of every object.
- `Components::remove` (script destructors).
- `empty()`, which also removes the sounds.
- `releaseImports()`.

The next `Lighting::request` prunes meshes and textures the level no longer uses and destroys their GPU resources.

All of this is in one frame too. Destroying many GPU resources is cheap on the main thread, but bgfx does the real release on its render thread. On D3D12, resources must also wait until the GPU has stopped using them, which bgfx handles.

## 3. Where the cost most likely is
Ordered by how likely each is to be the biggest, **to be confirmed by step S1**:

| Rank | Suspect | Why |
|---|---|---|
| 1 | **Steps 12–13: `Lighting::request` over the whole world** | Cost grows with the *whole* level, not the region. It validates the level and walks every object and component. It grows as the world grows |
| 2 | **Step 8: components and scripts** | Whatever the scripts do in their constructors. No budget, no limit |
| 3 | **Step 6: bodies one at a time** | `CreateAndAddBody` locks and inserts into the broad phase for each body. Jolt's own guidance for many bodies is to prepare them in a batch (§5) |
| 4 | **Step 14: uploads with no budget** | A whole region's meshes and textures can land in one frame. Shows as a long main-thread `Upload assets` scope, then a long render-thread frame |
| 5 | Steps 4–5, 11 | Small per object, but 11 walks the whole world |

---

# Part II: How shipped engines do it

## 4. The common pattern
The same four ideas show up in every engine that streams without hitches:

1. **Stages.** Loading a cell is a pipeline: I/O → decode and build → register with each system (physics, scripts, audio, rendering) → make visible. Only the registration stages need the main thread.
2. **A time budget per frame for the main-thread stages.** Unreal's streaming registers components in batches (the batch size setting defaults to 10 components) and checks the time between batches. Epic's hitch guides point out the catch: **the budget is checked between batches, so a batch that starts with 1 ms left can overrun it.** Keep batches small and predictable, and put costly single items (a script that builds a big table) into their own stage.
3. **Hidden until complete.** Half-registered content must not be drawn, simulated or heard. It becomes visible in one step at the end. That's the only step that has to be atomic.
4. **Start early.** The load distance is chosen so that the pipeline finishes before the player can see the content, even at the fastest movement speed. The "wait now" fallback exists, but its counter should stay at 0.

## 5. Physics: batched body insertion (Jolt)
Jolt's architecture documentation describes the intended pattern for adding many bodies at once:
- **`BodyInterface::CreateBody`** creates a body without adding it to the simulation. It can run on any thread.
- **`BodyInterface::AddBodiesPrepare`** builds the broad-phase structure for a batch of bodies. It doesn't affect the simulation and **can run on a background thread**.
- **`BodyInterface::AddBodiesFinalize`** atomically adds all prepared bodies to the simulation. This is the only part that needs to happen between simulation steps, and it's fast.
- **`AddBodiesAbort`** undoes a prepare, for regions whose load was cancelled.

Jolt's documentation also notes that adding many bodies one at a time degrades the broad phase until `OptimizeBroadPhase` runs, and that batched insertion avoids that. Don't call `OptimizeBroadPhase` at runtime to fix this: it's expensive.

AQUA already builds the shapes on the worker (`Physics::shapes` in `load()`). Body creation and the broad-phase preparation can move there too.

## 6. Rendering: upload budgets and hidden GPU work
- **Upload budget.** Limit bytes per frame (meshes plus textures), not item counts. One 4K BC7 texture is about 22 MB with mips, one mesh might be 100 KB.
- **Lowest mips first.** Create textures with their smallest mips first and stream in the larger ones over later frames. AQUA already has the beginnings of this: `most` halves the largest size when many textures come at once, and `pickSizes` makes near ones larger. With a budget, this becomes the normal path.
- **Pipelines.** A new region can bring new shader and state combinations. On D3D12 each needs a PSO (report 2, P2 and §3). Warm up the PSOs a region will use during its load.
- **Shadows.** A new region changes the casters in the sun cascades. With the static shadow cache from report 1 (step 10), only the cascades that overlap the region are marked dirty.

## 7. Open worlds: beyond the milestone
- **Grid cells instead of hand-placed regions.** Unreal's World Partition divides the world into a grid at cook time. It places each actor in a cell by its bounds, and loads the cells within range of each *streaming source* (the player, the camera, a cutscene). Designers work in one big level, and the tools produce the cells. AQUA's `Region` components are the hand-made version of this. An automatic grid is a cooking step that writes region files.
- **Stand-ins for distant cells (HLOD).** When a cell isn't loaded, a merged, simplified stand-in is drawn in its place: one mesh, one material atlas, built offline. World Partition builds these per HLOD layer. AQUA already draws a stand-in for unloaded regions (`shows()` sets `loaded` for `Lighting`). An offline build step with meshoptimizer's simplifier (already bundled) and texture baking would turn it into real HLOD.
- **Data layers.** The same place in different states (day/night, before/after a story event) as layers that load separately.
- **A memory budget decides loading, not just distance.** Insomniac described streaming Manhattan in *Marvel's Spider-Man* under a tight memory budget with fast traversal. Streaming is driven by speed and direction, and by what fits, not by a fixed radius.
- **Large coordinates.** Single-precision floats lose millimetre precision a few kilometres from the origin: physics jitter, skinning wobble, shadow acne. There are two fixes, usually combined:
  - **Camera-relative rendering:** positions are stored in double precision (or as cell plus offset), and the GPU receives everything relative to the camera.
  - **Physics in double precision:** Jolt's `JPH_DOUBLE_PRECISION` build switch. It has a measurable performance cost, so measure before switching.

---

# Part III: The plan
Every step keeps the engine building and the existing tests passing, including `Scripts/TestRegions.ps1`. Each step ends with an acceptance test on the region-crossing route (report 1, step 3).

| Step | What | Fixes suspect | Needs |
|---|---|---|---|
| S1 | Measure: timing scopes in every stage, a hitch counter, a test route | All | Report 1 steps 1–3 |
| S2 | Make `Lighting::request` incremental | 1 | S1 |
| S3 | Upload budget in `Lighting::poll` | 4 | S1 |
| S4 | Batched physics bodies, prepared on the worker | 3 | S1 |
| S5 | Staged entry with a time budget, hidden until complete | 2, 5 | S2–S4 |
| S6 | Staged unloading | unload | S5 |
| S7 | Load distance from speed and load time | fallback waits | S5 |
| S8 | PSO warm-up per region (D3D12) | pipelines | Report 2, P2 |
| S9 | Regression test: hitch count and `waits()` on the route | — | S1 |
| later | Cooked region files, grid cells, HLOD, memory budget, large coordinates | open world | S1–S9 |

---

# Part IV: Implementation

## S1. Measure every stage
Add profiling scopes inside `enter()`, around each call:
```cpp
// world.cpp, Regions::Data::enter
void enter(Region& r) {
    ENGINE_PROFILE("Region enter");
    auto fresh = [&] { ENGINE_PROFILE("Region: job result"); return r.job.get(); }();
    { ENGINE_PROFILE("Region: slots"); /* existing slot and move code */ }
    { ENGINE_PROFILE("Region: physics"); physics.add(r.slots, level, &fresh.shapes); placeBodies(/* as now */); }
    { ENGINE_PROFILE("Region: components"); parts.add(r.slots, level, r.memory ? &*r.memory : nullptr); }
    { ENGINE_PROFILE("Region: sounds"); sounds.add(r.slots, level, fresh.clips); }
    { ENGINE_PROFILE("Region: ground"); r.ground = physics.ground(r.slots); }
    // ...
}
```
Also:
- Add scopes around `hold()`, the Player's `gpu->request` after `update`, and `Lighting::poll` (which already has the scope `"Upload assets"`).
- Log bytes uploaded per frame in `poll`.
- In the frame-stats CSV (report 1, step 2), add one column per stage.

**The route:** walk into the second area at normal speed, then run, then turn around at the boundary (load, unload, load again).

**Acceptance:** a table of the longest frame and the cost of each stage, on the test level. This table decides the order of S2–S4: fix the biggest first.

## S2. Make `Lighting::request` incremental
**Today:** the Player calls `gpu->request(level, jobs)` whenever `update` returns true. `request` validates the whole level, walks every object to rebuild the sets of wanted meshes and images, starts jobs for new ones and prunes everything else. The work grows with the size of the world, and it runs once for each region change.

**Change:** add two entry points that only look at the objects that changed, and keep `request` for level starts and editor changes.
```cpp
// studio.hpp, class Lighting
// A region or copies joined: start loading what these objects need. Nothing is pruned.
void add(const Level& level, std::span<const size_t> objects, Jobs& jobs);
// These objects left. What no other object uses is released after the next frame.
void remove(const Level& level, std::span<const size_t> objects);
```
Implementation outline (lighting.cpp):
- **Reference counts.** Keep a count per mesh key and per image key: `std::unordered_map<std::string, uint32_t> meshUsers, imageUsers`. `request` rebuilds them from scratch (it already visits every object). `add` and `remove` adjust them for the given objects only.
- **Split the collection.** Move the per-object part of `request` into a function, `collect(const Object&, std::set<std::string>& meshes, std::set<std::string>& images)`, used by all three entry points. Today that part covers the model, the `details`, particle and screen files, and the `@` material keys.
- **`add`** calls `collect` for each new object, increases the counts, and starts jobs for keys that aren't loaded and have no job, exactly like the current loops. It also keeps `wantedMeshes` and `wantedImages` up to date (`poll` uses them to skip uploads the level no longer needs).
- **`remove`** decreases the counts and puts keys that reach 0 on a **release list**, freed one frame later in `poll`. This keeps a region that turns back in the same frame from freeing and reloading everything.
- **Skip `level.validate()`** in the incremental path. Validate the region file once, in the `load()` job.
- **Terrain maps and impostors** follow the same rule: add for new terrain, release when unused.

In `Regions`, return *which* objects changed, not just `true`. For example, `update` fills `std::vector<size_t> added, removed`. The Player then calls `gpu->add` and `gpu->remove` with those lists. Copies made by scripts (`makeCopies`) go through the same path.

**Acceptance:**
- The Player no longer calls `request` on region changes; `add` and `remove` take time proportional to the region.
- `TestRegions.ps1` passes.
- A world with ten loaded regions enters an eleventh in the same time as a world with one.

## S3. Upload budget in `Lighting::poll`
**Today:** `poll` uploads every finished mesh in the frame, and creates every new texture. Only texture resizes are limited to one per frame.

**Change:** one byte budget per frame, shared by meshes and textures, with the first upload of each frame always allowed so that very large items still get through.
```cpp
// lighting.cpp, Lighting::poll (sketch: keeps the existing structure)
size_t Lighting::poll() {
    ENGINE_PROFILE("Upload assets");
    auto& d = *data;
    size_t spent = 0;
    const size_t budget = d.uploadBudget; // Bytes per frame. Setting; start at 16 MB.
    auto room = [&](size_t bytes) { return spent == 0 || spent + bytes <= budget; };
    // Meshes: stop when the budget is used. The rest stay in meshJobs and come next frame.
    for (auto it = d.meshJobs.begin(); it != d.meshJobs.end();) {
        if (!ready(it->second)) { ++it; continue; }
        // The size of a DetailedMesh is only known after get(): keep finished results in a queue.
        d.finishedMeshes.emplace_back(it->first, it->second.get()); // (with the existing try/catch)
        it = d.meshJobs.erase(it);
    }
    while (!d.finishedMeshes.empty() && room(bytesOf(d.finishedMeshes.front().second))) {
        auto [key, mesh] = std::move(d.finishedMeshes.front());
        d.finishedMeshes.pop_front();
        spent += bytesOf(mesh);
        if (d.wantedMeshes.contains(key)) d.upload(key, std::move(mesh));
    }
    // Textures: the same, with the byte size of the image (img.pixels.size()).
    // ...
    d.stats.uploaded = spent; // For the frame-stats CSV.
    // ...
}
```
Notes:
- **Priority:** sort the queue by distance to the player (nearest first). The things a region needs first (ground, nearby walls) then arrive first.
- **Textures:** today's size halving (`most`) already makes many new textures start small. With a budget, always start at a small mip size and let the existing size-picking code (`pickSizes`) grow the near ones one step per frame, within the budget.
- **Hidden until complete (S5)** must include "all meshes of the region uploaded", otherwise objects pop in one at a time. As an alternative, let the stand-in stay visible until they are.

**Acceptance:** no frame uploads more than the budget plus one item. The longest render-thread frame (bgfx `Stats`) on the route goes down.

## S4. Batched physics bodies, prepared on the worker
**Today:** `Physics::add` creates and adds each body with `CreateAndAddBody` on the main thread.

**Change:** split `Physics::add` into a part that can run in the `load()` job and a short part for the main thread.
```cpp
// studio.hpp, class Physics
struct Prepared {                 // Made on a worker, owned until finish() or abort().
    std::vector<JPH::BodyID> ids; // In the order of the region's objects; invalid for Body::None.
    void* state = nullptr;        // JPH::BodyInterface::AddState
    std::vector<uint8_t> activate;
};
// Worker. Creates bodies and builds their broad-phase nodes. Touches no object slot of the running level.
Prepared prepare(const Level& region, const Shapes& shapes);
// Main thread, between steps. Puts the bodies in the simulation and gives them their slots.
void finish(Prepared& p, const std::vector<size_t>& at, const Level& level);
void abort(Prepared& p);          // The player turned around before the region entered.
```
```cpp
// physics.cpp (sketch)
Physics::Prepared Physics::prepare(const Level& region, const Shapes& shapes) {
    auto& bi = data->system.GetBodyInterface(); // The locking interface: safe from a worker.
    Prepared p;
    p.ids.resize(region.objects.size());
    std::vector<JPH::BodyID> batch;
    for (size_t n = 0; n < region.objects.size(); n++) {
        const auto& o = region.objects[n];
        if (o.body == Body::None) continue;
        JPH::BodyCreationSettings s = settingsFor(o, shapes, n);   // The existing code in add(), moved into a function.
        if (JPH::Body* b = bi.CreateBody(s)) {
            p.ids[n] = b->GetID();
            batch.push_back(b->GetID());
            p.activate.push_back(o.body == Body::Dynamic || o.role == GameRole::Sweeper);
        } else
            throw std::runtime_error("Cannot create body"); // The job fails; enter() reports it as today.
    }
    p.state = bi.AddBodiesPrepare(batch.data(), int(batch.size()));
    return p;
}
void Physics::finish(Prepared& p, const std::vector<size_t>& at, const Level& level) {
    auto& bi = data->system.GetBodyInterface();
    std::vector<JPH::BodyID> batch;
    for (auto& id : p.ids) if (!id.IsInvalid()) batch.push_back(id);
    // Jolt adds all bodies of the batch with one activation mode. Add them inactive, then activate
    // the moving ones, which are few.
    bi.AddBodiesFinalize(batch.data(), int(batch.size()), p.state, JPH::EActivation::DontActivate);
    size_t k = 0;
    for (size_t n = 0; n < p.ids.size(); n++) {
        if (p.ids[n].IsInvalid()) continue;
        if (p.activate[k++]) bi.ActivateBody(p.ids[n]);
        registerBody(at[n], p.ids[n], level);   // The rest of today's loop: ids, sensors, listener maps, joints.
    }
    p.state = nullptr;
}
void Physics::abort(Prepared& p) {
    auto& bi = data->system.GetBodyInterface();
    std::vector<JPH::BodyID> batch;
    for (auto& id : p.ids) if (!id.IsInvalid()) batch.push_back(id);
    if (p.state) bi.AddBodiesAbort(batch.data(), int(batch.size()), p.state);
    bi.DestroyBodies(batch.data(), int(batch.size()));
    p = {};
}
```
Things to check in `Physics::add` before moving code:
- **Collision groups for joints** (`GroupFilterTable`) use the region's local indexes, so they can be built on the worker.
- **Layers, sensors and the "one way" and driven sets** are lookups by slot. They belong in `finish`.
- **The `Plane` settings** read the running level's `plane`, which is fixed for the level, so pass it to `prepare`.
- **User data.** If anything stores the slot index in a body's user data, set it in `finish`. Slots are only known on the main thread.
- **`load()` calls `prepare`** after `Physics::shapes`, and returns `Prepared` in `Loaded`.
- **If the region turns back** (the branch in `update` that resets `r.job`), wait for the job and call `abort`.

**Acceptance:** same poses and collisions as before in `TestRegions.ps1`; the "Region: physics" scope drops to a small, nearly constant cost.

## S5. Staged entry with a time budget
**Today:** `enter()` does steps 4–11 in one call.

**Change:** a small state machine per entering region, advanced each frame until a time budget is spent. Objects stay hidden and asleep until the last stage.
```cpp
// world.cpp, Regions::Data (sketch)
enum class Stage : uint8_t { Slots, Bodies, Components, Sounds, Assets, Show, Done };
struct Entering {
    Region* r;
    Loaded fresh;         // The job's result, taken once.
    Stage stage = Stage::Slots;
    size_t next = 0;      // Position inside a stage that works in slices.
};
std::optional<Entering> entering; // One region at a time, as today.

// Returns true when the region is complete.
bool advance(Entering& e, std::chrono::microseconds budget) {
    using clock = std::chrono::steady_clock;
    const auto until = clock::now() + budget;
    auto left = [&] { return clock::now() < until; };
    do {
        switch (e.stage) {
        case Stage::Slots:      // Today's slot and move code: cheap per object, all at once.
            takeSlots(e);
            hide(e.r->slots, true); // Components::Memory{.hidden}, as makeCopies does for copies.
            e.stage = Stage::Bodies;
            break;
        case Stage::Bodies:     // S4: finalize is short, so all at once.
            physics.finish(e.fresh.prepared, e.r->slots, level);
            placeBodies(physics, level, e.r->slots, e.r->poses, fresh(e));
            e.stage = Stage::Components;
            break;
        case Stage::Components: { // Sliced: 16 objects per slice, then check the time.
            const size_t end = std::min(e.next + 16, e.r->slots.size());
            parts.add(slice(e.r->slots, e.next, end), level, memoryFor(e, e.next, end));
            if ((e.next = end) == e.r->slots.size()) e.stage = Stage::Sounds, e.next = 0;
            break;
        }
        case Stage::Sounds:
            sounds.add(e.r->slots, level, e.fresh.clips);
            e.stage = Stage::Assets;
            break;
        case Stage::Assets:     // Wait, without work, until Lighting has uploaded what the region needs.
            if (!lighting.ready(e.r->slots)) return false;
            e.stage = Stage::Show;
            break;
        case Stage::Show:       // The only step that must be atomic: everything appears together.
            e.r->ground = physics.ground(e.r->slots);
            hide(e.r->slots, false);
            shows(*e.r, true);
            e.stage = Stage::Done;
            break;
        case Stage::Done:
            return true;
        }
    } while (left());
    return e.stage == Stage::Done;
}
```
Details that matter:
- **Components in slices.** `Components::add` currently takes all objects at once and checks that the source and running levels have the same size. Calling it with slices needs a look at how it numbers parts (`first = d.parts.size()`) and at what `Memory` holds per object. Split `Memory` per slice, or add a `Components::add` that takes a range. If a single script constructor is expensive, it will show up in S1's numbers. Then move that work to the script's first `update`, not the constructor.
- **Hidden means hidden to every system:** not drawn (Lighting), not simulated (bodies inactive, scripts not updated: `Components::hidden` already exists), and not heard.
- **The "late" path stays.** When the player is close enough to fall through, finish all stages now (budget = unlimited). It's counted in `waits()` as today.
- **The budget** is a project setting: 1.5 ms per frame at 60 FPS is a reasonable start. Record the time actually spent per frame, to check that batches don't overrun (the issue Epic's guide describes).
- **`hold()`** runs once at `Show`, as today. Its whole-world walk is cheap enough for the milestone, and it can be limited to objects near the region's ground box later.

**Acceptance:** on the route, **no frame over 2× the median**, the stage costs per frame stay under the budget plus one slice, and `waits()` = 0. Poses, components and saved progress behave exactly as in `TestRegions.ps1`.

## S6. Staged unloading
Mirror S5:
1. **Hide** (one frame): hide everything, stop the sounds, deactivate the bodies.
2. **Remember** (sliced): poses and rows.
3. **Remove components** (sliced): `Components::remove` for a slice at a time, collecting the returned `Memory`.
4. **Remove bodies** (one batch): `RemoveBodies` then `DestroyBodies` for the whole region.
5. **Empty slots:** today's `empty()`.
6. **Release assets:** `Lighting::remove` from S2, with releases deferred one frame.
7. **`releaseImports`.**

If the player turns back during unloading, finish the unload first and then load again. This is simpler and safe. An "undo" path is an optimization for later.

**Acceptance:** turning around at the boundary repeatedly gives no frame over 2× the median, and no growth in memory or object count after ten round trips.

## S7. Load distance from speed and load time
The distance in the `Region` component is set by hand. Calculate it instead, or at least check it:

  **load distance ≥ visible edge + top speed × (p99 load time + stage time) + margin**

- **Visible edge:** how far into the region the player can see on arrival. In dense levels with corners this is small. In open terrain it's the draw distance, or the stand-in takes over.
- **p99 load time:** from S1's measurements of the `load()` job, on the *slowest supported disk*, not on your NVMe drive.
- **Stage time:** frames needed for S5 at the budget, multiplied by the frame time.
- **Top speed:** running, a vehicle, falling. Vehicles change the answer completely, so include them when they exist.

Add a log line when `late` is hit, with the speed and distance, so levels that need a larger distance are found by playtesting.

**Acceptance:** `waits()` = 0 on the route, including at running speed, with a simulated slow disk (for example a test build that adds a delay to `load()`).

## S8. PSO warm-up per region (D3D12)
With the PSO disk cache from report 2 (P2), later runs are covered. **The first run** still builds PSOs when a region's materials are first drawn.
- In the `load()` job, collect the shader and state combinations the region uses. Record them per region file, as in report 1 step 6.
- In stage `Assets` of S5, draw them once into a 1×1 hidden target, so bgfx builds the PSOs behind the stand-in.

**Acceptance:** with an empty PSO cache, the first crossing has the same hitch count as the second.

## S9. Regression test
Add a test program (`EXCLUDE_FROM_ALL`, like the existing benches), or an extension of `TestRegions.ps1`, that plays the route (recorded input, `PlayRecord` already exists) and fails when:
- the number of frames over 2× the median is above 0
- `waits()` is above 0
- memory after ten round trips is more than a small margin above memory after one

---

# Part V: After the milestone (open-world groundwork)

| Topic | What to build | When |
|---|---|---|
| **Cooked region files** | One binary file per region: objects, collision shapes in Jolt's binary form (`Shape::SaveBinaryState`), meshes and textures in GPU format (BC7 already exists). Load becomes one read plus light fix-ups. Then DirectStorage (report 2, §11) | When `load()` time on a slow disk limits S7 |
| **Grid cells** | A cooking step that splits a large level into cells by object bounds, writing region files, instead of hand-placed `Region` components. Streaming sources: player, camera, cutscene cameras | When levels get too big to split by hand |
| **HLOD stand-ins** | Offline: merge each cell's meshes, simplify with meshoptimizer (already bundled), bake textures into an atlas. Drawn when the cell isn't loaded, replacing today's stand-in | When distant areas must be visible |
| **Memory budget** | Load by priority (distance, direction of movement, speed) until a memory budget is reached. Textures first drop mips, then cells drop to HLOD | With more content than fits in memory |
| **Large coordinates** | Camera-relative rendering (positions in double or cell plus offset, matrices relative to the camera on the CPU). Then measure Jolt with `JPH_DOUBLE_PRECISION`, or keep the physics origin near the player and shift it | Before any area extends beyond a few km from the origin |
| **Data layers** | The same place in several states (story, time of day), loaded as layers | When the story needs it |

**For one person:** S1–S9 are the right scope for the milestone, and each can be tested on its own. Of Part V, cooked files and camera-relative rendering bring the most value for the effort. Grid cells and HLOD are tool projects in their own right. Start them when the levels require them, not earlier.

---

## References
- AQUA at `58d10a4`: `Runtime/src/world.cpp` (`load`, `Regions::Data::enter/leave/hold`, `Regions::update`), `Runtime/src/lighting.cpp` (`Lighting::request` ~3915, `Lighting::poll` ~4148), `Runtime/src/physics.cpp` (`Physics::add` ~692), `Runtime/src/component.cpp` (`Components::add` ~2138), `Player/main.cpp` (`regions->update` ~1004, 1187, 1279, 1956).
- Jolt Physics: *Architecture of Jolt Physics*, sections on bodies (`AddBodiesPrepare`, `AddBodiesFinalize`, `AddBodiesAbort`), the broad phase, and `JPH_DOUBLE_PRECISION`. https://jrouwe.github.io/JoltPhysics/ and https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md
- Epic Games: *World Partition in Unreal Engine* (5.9). https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine
- Epic Games: *World Partition – Hierarchical Level of Detail*. https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition---hierarchical-level-of-detail-in-unreal-engine
- Epic Games community: *Level Streaming Hitching Guide*. https://dev.epicgames.com/community/learning/tutorials/qpll/unreal-engine-level-streaming-hitching-guide. *World Partition Streaming Hitches: What Happens When a Cell Loads*. https://dev.epicgames.com/community/learning/tutorials/xdDqE/unreal-engine-world-partition-streaming-hitches-in-unreal-what-happens-when-a-cell-loads-and-how-to-fix-them. *Level Streaming Deep Dive*. https://dev.epicgames.com/community/learning/knowledge-base/qB5K/unreal-engine-level-streaming-deep-dive
- Insomniac Games, GDC 2019: *Marvel's Spider-Man: A Technical Postmortem* (Elan Ruskin) and *Procedurally Crafting Manhattan for Marvel's Spider-Man* (David Santiago). https://www.youtube.com/watch?v=4aw9uyj9MAE
- Reports 1 and 2 in this folder: `AQUA-Frame-Optimization.md` (steps 1–6, 10), `AQUA-D3D12-Optimization.md` (P2, §11).
