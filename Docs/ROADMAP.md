# AQUA Engine roadmap

[AQUA](../README.md) stands for **Axelsson Quantum Unified Architecture**.

**Done** means automated tests cover the feature. **Built** means it compiles and some behavior still needs verification. **Partial** means part of the feature works. **Planned** means work has yet to start. **Blocked** means a decision or dependency is missing.

The games are in Engine-My-Games, beside the engine: Highland, Slipline, Emberline and others. Studio (Studio/) is the editor. Neither defines engine architecture. Engine::Runtime must build and run without either.

## The next 15 big steps

Chosen 2026-12-27, after log entry 159. [ROADMAP-NEXT.md](ROADMAP-NEXT.md) and [ROADMAP-15.md](ROADMAP-15.md) have the 30 steps before these, and all of them are built. These are the large open entries of the lists below, in the order of this document. Each entry was compared with the code first.

| # | Step | Done when | Status |
|---|---|---|---|
| 1 | An own window and input layer, without the example host of bgfx | AQUA and exported games start without `example-common`, all editor scripts pass, and closing the window with unsaved work keeps it open until the person answers | Done |
| 2 | An index of what uses what, and a cache of imported files | A second start reads neither the levels nor the models again. A changed, moved or damaged file is read again. Times before and after are in the log | Done |
| 3 | Shapes of faces on the graphics card | A mesh with active shapes looks the same as on the CPU, on four graphics APIs, and costs less CPU time | Done |
| 4 | No light through thin walls | A room with thin walls beside a bright one stays dark, on four graphics APIs | Done |
| 5 | Clouds with depth in mirrors and monitors | A mirror shows the same clouds as the sky | Done |
| 6 | The picture of colored glass in its light | A window with a picture throws that picture on the floor | Done |
| 7 | More things that hide others | Detailed meshes hide things, hidden things outside the sun's reach throw no shadow, and a camera outside a terrain works. No picture changes | Done |
| 8 | Marks on the settings of Scene, Lighting and Rendering | They have the same marks and menu as the settings of objects | Done |
| 9 | Projects with settings, templates and a way to remove them | A project keeps own settings, a person can make a template, and the hub can move a project to the Recycle Bin | Done |
| 10 | Ropes around corners that move | A rope follows a corner that moves, and comes loose again | Done |
| 11 | Jumping and climbing as a choice of a character | A character with a brain jumps a gap and climbs a ledge to reach its goal | Done |
| 12 | Components in time trials | Components, sounds and scripts run in a time trial, in AQUA and in the exported game | Done |
| 13 | Network play over IPv6, with regions around each player | Two players on `::1` play together, and each has the ground under them loaded when they are far apart | Done |
| 14 | Plants chosen on the graphics card | The same picture as today, on the APIs that can do it, with less CPU time | Done |
| 15 | Reflection for scripts and the editor | A script names its variables once. The Inspector shows and changes them while the game plays, and they survive a reload | Done |

Not in this list: splitting the engine into libraries, because its condition (a second program that needs only a part) is not met. A signature for exports needs a certificate that only Olle can buy. A test on two computers and with a real controller needs that equipment. `CellWindow` is only an engine helper, and `Regions` loads in the background.

## Overall plan

All six milestones are built. The next work comes from the open items in the lists below.

The order below is a recommendation. The numbered sections that follow track implementation status by system.

| Order | Milestone | Completion check |
|---|---|---|
| 1 | Shared scene and components (done, `Scripts/TestParents.ps1`) | Studio and Player resolve the same hierarchy and component data. Reparent, duplicate, delete, undo and reload preserve references. Existing levels and prefabs still load. |
| 2 | Reliable asset updates (done, `Scripts/TestAssets.ps1`) | Change a texture used by a material and a prefab. The open scene and Content previews refresh, unrelated imports remain cached, and a project restart preserves the result. Test drag-and-drop and missing files. |
| 3 | Animated characters (done, `Scripts/TestCharacter.ps1`) | Import a skinned GLB with idle and walk clips. Blend between them from a C++ component, preview a clip on the timeline and play it in a Windows export. Check the bind pose against the existing CPU animation code. |
| 4 | Playable multi-level projects (done, `Scripts/TestLevels.ps1`, but not yet tried on a computer without Studio) | Start in the configured level, rebind an input, trigger a scene change and keep the intended player state. Repeat in an exported build on a machine without Studio. |
| 5 | Larger worlds (done, `Scripts/TestRegions.ps1`) | Stream regions while the player moves. Unload a modified region and return to it. Verify saved changes, collision and memory use, and measure frame times at region boundaries. |
| 6 | Lighting, weather and sound (done, `Scripts/TestWeather.ps1`) | Run a day-to-night transition with local shadows and spatial sound. Verify the same scene in Studio and Player, and compare GPU costs on Direct3D 11, Vulkan and OpenGL. |

### Work that can proceed alongside these milestones

- **Architecture.** Split runtime libraries when a second consumer needs a smaller dependency set.
- **Gameplay tools.** Start with typed component fields and shared Inspector metadata. Preserve unknown components when saving. Keep the existing C++ rebuild path available while testing live reload.
- **Rendering.** Track the 300 FPS target for 10,000 trees separately with [Canopy](../../Engine-My-Games/Canopy/README.md). Compare the same camera path, resolution, renderer and quality settings.
- **Distribution.** Keep folder export working as project settings, packed assets and signing are added. Check exports with [TestExport](../Scripts/TestExport.ps1).

### How to verify progress

Use the [runtime tests](../Scripts/BuildEngine.cmd) for engine changes. Check editor workflows with [TestStudio](../Scripts/TestStudio.ps1), [TestTabs](../Scripts/TestTabs.ps1) and [TestRecovery](../Scripts/TestRecovery.ps1). For a milestone that crosses systems, run its completion check in both Studio and the exported game. Record results in the [development log](DEVELOPMENT_LOG.md).

## 15 steps, chosen and done 2026-12-26 (log entry 145)

Compared with Godot 4.6 and 4.7, Unity 6.3 and 6.4, Unreal Engine 5.7 and 5.8, the game accessibility guidelines and the open points below. Network play was the largest gap.

| # | Step | Why | Status |
|---|---|---|---|
| 1 | Network link: packets that can get lost, over UDP | All three engines have it | Done |
| 2 | Play together over a network: one computer has the game, the others join | The same | Done |
| 3 | Own moves at once, smooth moves of the rest, and a test with delay and loss | [Gaffer on Games](https://gafferongames.com/post/state_synchronization/) | Done |
| 4 | Host and Join in exported games and in AQUA | Without it nobody can use 1 to 3 | Done |
| 5 | Area lights | New in [Godot 4.7](https://godotengine.org/releases/4.7/) | Done |
| 6 | Colored light of lamps through glass | Open point | Done |
| 7 | Scatter: places things by rules, on any ground | The PCG tools of [Unreal 5.7](https://www.unrealengine.com/en-US/news/unreal-engine-5-7-is-now-available) | Done |
| 8 | Cameras that go over into each other and follow things | Cinemachine in Unity | Done |
| 9 | Movies: a cutscene or play as an MP4 file | Movie tools of Unreal | Done |
| 10 | Help for players: size and background of subtitles, press in place of hold, less shaking | [Accessibility guidelines](https://gameaccessibilityguidelines.com/basic/) | Done |
| 11 | Fields of scripts with a color, an object or words | Open point: fields hold numbers only | Done |
| 12 | Characters with bones and clips in Save as GLB | Open point | Done |
| 13 | Recorded play with menus and regions | Open point | Done |
| 14 | Less time for objects that nobody sees and that do not move | Open point | Done |
| 15 | Light that bounces outdoors | Open point | Done |

## 1. Engine architecture

| Item | Status | Notes |
|---|---|---|
| Structured logging with levels, file output and an in-memory history | Done | `engine/log.hpp`. Studio writes Studio.log in its working folder and shows the history in its console. |
| Assertions and error reporting | Done | `ENGINE_ASSERT` logs the expression and location and throws `engine::AssertionError`. |
| CPU profiling scopes | Done | `ENGINE_PROFILE("name")` records per-frame timings. Studio shows them. |
| Shared transform decomposition | Done | `engine::decompose` turns a matrix into position, Euler rotation and scale. The glTF importer and the Studio gizmo use it. |
| Modules: Core, Graphics, Physics, Assets, Scene, Audio, Input, Editor | Partial | Source is split by file. All of it is still in one static library. Split into libraries when a second consumer needs only part of it. |
| One scene model | Done | Studio and Player use `Level`. Editing, motion preview and physics evaluate the hierarchy with `placeObjects`. Physics and components share the [running objects](Components.md#object-state-during-play). `reparentObjects`, `appendObjects` and `mapReferences` update references. Programs that create their own entities, including Highland, still use `Scene`. |
| Remove the editor dependency on the bgfx example host | Done | `Runtime/host/window.hpp` has the window, keys, mouse and controllers, and `Runtime/host/ui.hpp` draws Dear ImGui. Windows only, so no library was needed. |

## 2. Asset pipeline

| Item | Status | Notes |
|---|---|---|
| Meshes made in code | Done | `Lighting::setMesh` adds or replaces a mesh under an `@name` key. Slipline builds its roads, cars and scenery with it. |
| Textures made in code, changing meshes | Done | `Lighting::setImage` (with mipmaps) and `Lighting::updateMesh` for characters that the CPU bends. |
| OBJ import | Done | Unchanged. OBJ data is not converted from right-handed to left-handed space, so OBJ models appear mirrored on Z. Fixing it changes existing levels. |
| glTF 2.0 and GLB import | Done | cgltf 1.15 from bgfx/3rdparty. Meshes, primitives, node hierarchy, TRS and matrix transforms, base color, metallic-roughness, normal, occlusion and emissive textures, embedded and external images. |
| Shared parse during a load batch | Done | One parse per glTF file per `Lighting::prepare`. |
| Non-blocking loading | Done | `Lighting::request` starts jobs and returns. `poll` uploads finished results each frame. Objects without an uploaded mesh are skipped (`Stats::loading`). Missing textures use 1×1 stand-ins. Failures are logged and listed by `failures()`. `prepare` remains as a blocking wrapper. Studio uses request and poll. |
| Persistent asset IDs, dependency tracking, cache | Done | Stable IDs: each referenced file has a `<file>.meta` sidecar (ASSET1 + random 128-bit ID, created on first save). Levels (LEVEL8 and later), prefabs and materials (MATERIAL2) store an ID table, and a reference to a missing file is found again by ID under the nearest common folder. Paths stay relative to the referencing file. Studio's Rename moves the sidecar and repoints open references. Sample assets have committed sidecars. Lighting keeps one GPU copy per asset key and frees unused ones. Dependency queries: `assetDependencies(file)` lists a level's, prefab's or material's direct references (prefab parts and material-file textures belong to those files); `findDependents(root, file)` scans for users (core test). Studio's Delete uses it. What was read from models and levels stays in `Cache` for the next start (`keptImports` in CoreTests). |
| File watching and hot reload | Done | `Lighting::reload` compares file times recorded when each load started. Studio checks once per second. Broken files are reported and recover when fixed. Polling, not ReadDirectoryChangesW, so it behaves the same on exFAT. |
| Image thumbnails and drag-and-drop import | Done | Studio generates thumbnails on worker threads and makes them again when a file changes. TestAssets drags a prefab to the 3D view and a texture to the Texture button. A file dropped from Windows Explorer has no automated test. |
| glTF skins and animation clips | Done | `engine::Rig` and `RigSkin` in `engine/animation.hpp`. Positions match Blender 5.1 to 0.1 mm (CoreTests). Of eight bones for a vertex, the strongest four count. Clips can also move parts without a skin. |
| glTF morph targets | Done | `RigSkin::shapes`, clips that move them, and the component Shape (core test, `Scripts/TestFeatures.ps1`). The graphics card does the work, for up to 128 shapes in a mesh (gpu test on four backends). |
| glTF cameras and lights | Done | Lights become objects with a Lamp, cameras objects with a Camera and its view angle (core test, compared with Blender 5.1). Those on animated bones go along with BoneFollow (features test). |

## 3. Rendering

| Item | Status | Notes |
|---|---|---|
| Canopy forest benchmark | Done | Four fixed camera passes, wind, frame and GPU timings, CSV summaries. `TestCanopy.ps1` in Engine-My-Games checks the Direct3D 11 run. The old limit of 33 FPS is solved (log entry 68). The test stays as the guard against it. |
| Normal, metallic-roughness, occlusion and emissive maps | Done | Tangents come from the file or from MikkTSpace, as in Blender. Green in a normal map is up. GPU tests check emission and normal maps on all three backends. Metallic-roughness and occlusion maps have no separate pixel test. |
| Image-based lighting, HDR environments | Done | `Level::environment` (equirectangular Radiance .hdr or LDR image) or a procedural sky from zenith, horizon and ground colors. `buildEnvironment` runs on a job: a 9-level prefiltered radiance chain (256 × 128, Phong lobe of equal GGX width per roughness) and 9 irradiance SH coefficients. `fs_lit` uses SH diffuse plus split-sum specular with Karis's analytic environment BRDF, scaled by `Level::ambient` and AO. The HDR path draws the environment as the background. Saved in LEVEL5. Core tests check SH and mips against a uniform HDR file; GPU tests check ambient and file environments on all three backends. A changed environment file is loaded again. `Level::turn` turns the picture. The equirect seam is not filtered across mips. |
| Multiple directional, point and spot lights | Done | `Level::lights`: up to 128 lights with color, intensity, smooth range falloff and spot cones. Saved in LEVEL4. LEVEL1 to LEVEL3 files load their point light as the first entry. Studio edits the list. GPU tests check each type, range and cone on all three backends. One loop in the forward shader; no clustered or tiled culling yet, so cost grows with lights times pixels. |
| Shadows for point and spot lights | Done | `Light::shadows`. 16 maps of 512 x 512 in one atlas: a point light uses 6 and a spot 1. The nearest lights in view get them. GPU test in all directions on three APIs. Plants cast them too. A map stays while nothing in its light moves (gpu test counts the draws). |
| Cascaded shadow maps | Done | Three sun cascades in a 3072 × 1024 depth atlas, split 75% logarithmic up to `Level::shadowDistance`, fitted to bounding spheres and snapped to texels to stop shimmer. 3×3 PCF, bias grows per cascade. Casters are culled per cascade. GPU test checks that shadows end at the shadow distance. The last tenth of each cascade goes over into the next, and the last one fades to light. |
| HDR target, bloom, tone mapping, anti-aliasing | Done | `Lighting::render`: RGBA16F scene target, threshold prefilter and a 5-level bloom chain, ACES fit with exposure, FXAA, and grading (contrast, saturation, tint, dark corners). Light shafts, depth of field and automatic exposure are extra passes that only run when a level uses them. GPU tests check each on all three backends. `Lighting::draw` keeps the old in-shader tone mapping for hosts that composite into their own target. |
| Light that bounces, and reflections of rooms | Done | The component RoomLight and `bounce.hpp`: paths traced on a job into a grid of points and a mirror cube, the nearest 4 rooms in a picture (features and gpu test). With `outdoors` its box goes along with the camera. No light goes through a thin wall. |
| Temporal anti-aliasing and motion blur | Done | `PostSettings::steady` and `motion` (gpu test). Things that move blur too, and keep steady edges. |
| Reflections of the picture | Done | `PostSettings::mirrors`: smooth things show what else is in the picture (gpu test on three APIs). The component Monitor is a true mirror, or shows a camera. Open: what is outside the picture comes from the sky or a RoomLight. |
| Contact shadows | Done | `PostSettings::contact`: a short way to the sun in the depth picture, for things too small for the shadow maps (gpu test on four backends). Only the sun, and only what is in the picture. |
| Clouds with depth | Done | `fs_deepclouds.sc`: a walk through a layer of 90 m at half the size, with light to the sun, and the same field for the shadows on the ground (gpu test on four backends). The graphics setting Clouds chooses. Mirrors, monitors and water show them too. |
| Mist | Done | The component Mist: a box of smoke that lamps and the sun shine into, with shadows (gpu test). |
| Glass | Done | The component Glass: clear or frosted, in a color, with what is behind it bent (gpu test on three APIs). It colors the light of the sun and of lamps with shadows. Glass shows glass behind it, four panes deep. The picture on the glass is in that light too. |
| Drawn look and lens effects | Done | `PostSettings::ink`, `tones`, `grain`, `fringe` and `flare` (gpu test on three APIs). |
| Water that answers | Done | `Ripples` in `engine/surface.hpp`: rings, wakes and drops, with `rings` and `splash` of the component Water (core test, gpu test on four backends, `Scripts/TestWater.ps1`). |
| Under water | Done | The camera in the box of a Water sees less far, and sounds are dull (gpu test). |
| Colors for players who do not see all of them | Done | `PostSettings::sight` and the settings of an exported game (gpu test). |
| SSAO | Done | Graph passes: depth prepass (shares `vs_lit`, so the scene draws with LEQUAL over identical depth), half-resolution AO from depth with normals from the nearer neighbours (12 samples, per-pixel rotation), 4×4 blur, then the scene applies AO to ambient light only. Studio toggles it and sets radius and strength. GPU test: SSAO only darkens pixels on all three backends. The prepass doubles geometry draws. The blur weighs its taps by distance, so the dark does not run over an edge. |
| Height fog | Done | `PostSettings::fog`. Off by default. Studio edits it and levels store it (`Level::look`). |
| Graphics settings with levels | Done | `Lighting::graphics`, `graphicsOptions`. Fifteen effects, four levels each, in games, AQUA and Slipline. GPU test on all four backends. The mirror and caustics are for one water surface. |
| Surface effects of a material | Done | `materialValues`: shine, clearcoat, sheen, anisotropy, thin film, parallax depth, fine detail, triplanar, MatCap. The GPU test checks each value. |
| Direct3D 12 and a choice of graphics API | Done | `Runtime/host/graphics_api.hpp`. In AQUA, exported games and Slipline, for the next start. |
| Render graph | Partial | `engine/graph.hpp` `FrameGraph`: declared reads and writes, in-place modify (a pass that reads and writes a resource), dead-pass culling, transient texture aliasing, consecutive bgfx views. CPU tests cover culling, ordering, aliasing and errors. The sun cascades are their own pass that writes an imported atlas, which the scene pass reads. Highland's `Renderer` does not use the graph. |
| GPU profiling | Done | Studio's Performance panel shows the GPU time of each pass from bgfx timers, and records frames to CSV. |
| Area lights | Done | Lamp of the kind Area (GPU test on all four APIs). |
| Debug render views | Done | `Lighting::show`: base color, normals, roughness, metallic, occlusion, clay, cascades, depth, wireframe. GPU test on all three backends. |
| Texture sizes by quality and distance | Done | `imageSizes`, `Lighting::textureQuality`. 64 to 4096 pixels, see [Textures.md](Textures.md). Large ones are compressed (BC7). |
| Automatic levels of detail | Done | `withDetail` simplifies meshes on the load job with meshoptimizer 1.3 (bgfx/3rdparty). The level is chosen from the error on the screen. See [Distance-detail.md](Distance-detail.md). |
| Occlusion culling | Done | [Impostor occlusion](Distance-detail.md#impostor-occlusion) skips hidden pixels with the SSAO depth prepass. [Hidden objects](Distance-detail.md#hidden-objects): detailed objects behind simple walls and hills are left out on the CPU, in the same frame, and so are shadows that nobody would see (core test with rays, GPU test on four APIs). Closed meshes with many triangles hide things too, and hills also from beside the terrain. |
| Octahedral impostors | Done | `Object::impostor`. 13 x 13 views with normals, depth, surface and emission, three views mixed with parallax, real depth, one instanced draw for each mesh and textures. See [Distance-detail.md](Distance-detail.md). The change from the mesh is soft. |
| Detail groups by size on the screen | Done | `Object::details`, `pickDetail`. Mesh, impostor or nothing for each step, with a soft change between them (`Scripts/TestFeatures.ps1`). On the forest: 9 % fewer triangles, same frame time. |
| Particles | Done | The component Particles and `Lighting::particles`, see [Components.md](Components.md). They can hit the ground (`solid`) and pull a tail (`trail`). Fog covers them. They are soft at surfaces when SSAO is on. They stand in the shadow of the sun. Open: soft edges in flat views. |
| Frustum culling in `Lighting` | Done | Shares the clip-plane box test with `Renderer`. The color pass culls against the camera. The shadow pass culls casters against the sun volume. Studio shows the culled count. The GPU benefit was not measured. |

## 4. Scene editor

| Item | Status | Notes |
|---|---|---|
| Keyboard shortcuts | Done | Each person can change them. Ctrl+S, Ctrl+Z, Ctrl+Shift+Z, Ctrl+Y, Ctrl+D, Delete, F, Q/W/E/R. TestStudio presses Ctrl+D, Delete, Ctrl+S and Enter through entry's input layer. |
| Unsaved-change protection | Built | Title marker `*`. Save / Don't save / Cancel before New, Starter, Open and dropped levels. On exit the host has already closed the window, so Studio writes the recovery file, then asks Yes/No in a message box. Automated runs skip the prompt. |
| Autosave and crash recovery | Built | Writes `<level>.autosave` every 60 s when there are unsaved changes. Offers Recover or Discard when a level opens and its autosave is newer: at start, with a project, with Open and in a tab. A project also offers scenes that never had a name. TestRecovery covers it. |
| Console and profiler panels | Done | Visible in TestStudio captures. CPU scopes: Frame, Lighting draw, Prepare assets, Read model, Decode image. |
| Dockable layout | Done | Scene, Inspector, Toolbar, Content and Console dock around a transparent centre. The default layout comes from DockBuilder; Reset layout rebuilds it; users' layouts persist in `Studio.layout.ini` (automated runs ignore it). The 3D view renders into the centre's rectangle (`Lighting::render` x/y offset), and picking, orbit and the gizmo use the same rectangle. GPU test checks the offset on all three backends. |
| Content browser | Partial | Lists folders and supported files under the working folder with type tags. Double click imports (TestStudio covers it). Drag onto the 3D view imports; drag onto Material's Texture button sets the texture (TestAssets covers both). Search filters by name, case-insensitive, through subfolders (TestStudio types into it). Images and environments show 64 px thumbnails decoded on worker threads (engine `thumbnail()`, core test). Right-click Rename... moves the file with its .meta and updates open references (TestStudio covers it). Right-click Delete... lists the saved files and open level that use the asset, then moves the file and its .meta to the Recycle Bin (automated runs delete permanently; TestStudio covers it). Rows in view check their files once a second and make their picture again after a change (TestAssets). A change that keeps the time of the file is not found. |
| Colors, keys and workspaces of each person | Done | `Studio/personal.inl`: four themes, eight accents, all shortcut keys, saved arrangements of the panels, notices over the 3D view (`Scripts/TestInterface.ps1`). |
| List of undo steps | Done | `Studio/history.inl`. Each step has its name from what changed in the scene. |
| Cube of directions, box selection, menu of the 3D view, show only the selection | Done | `Studio/viewport.inl`. |
| Help in the editor | Done | `Studio/help.inl` shows the files of `Docs`, with search and links. Pictures do not show. |
| Ready-made game screens | Done | **Game screen** in the menu of the hierarchy (`Studio/screens.inl`), with `arrange`, `fade` and `stays` in the engine (features test). |
| Snapping | Done | Toolbar Snap with move (m), rotate (degrees) and scale steps, passed to ImGuizmo. Ctrl inverts it while dragging. TestEdits drags with it. Sizes go from 0.01 to 10,000. V drags a corner to a corner (TestFields). |
| Eleven built-in shapes, ready-made scripts, pixel art editor | Done | `builtInShapes` in `engine/studio.hpp`, `GameScripts/`, `Studio/pixels.inl` (`Scripts/TestCreate.ps1`). |
| Makers for sounds, textures and models | Done | **Tools > Sound maker**, **Tools > Texture maker** and **Save as GLB** (`engine/make.hpp`, features test, `Scripts/TestCreate.ps1`). A made file opens again with its sliders (features test, `TestCreate`). A GLB has lamps, cameras, and characters with bones, shapes and clips too. Open: states of a StateGraph. |
| Script collector | Done | `ScriptCollector/` with 299 scripts in 19 categories, `Studio/collector.inl`. The test `collector` runs each one in a small level. `Scripts/TestScripts.ps1` takes, saves and removes one in the editor. |
| Multiple selection | Done | Ctrl-click toggles and Shift-click selects a range, in the hierarchy and (Ctrl) in the 3D view. Clone, Delete and the gizmo act on the whole selection; the Inspector shows the primary object, and an edit goes to all of them. Group, align and space evenly too. Engine functions `transformObjects`, `removeObjects` and `duplicateObjects` keep world poses and parent links (core test). TestStudio covers Ctrl/Shift clicks, Ctrl+D and Delete. TestEdits drags two objects together. |
| Keyboard input in Studio | Done | Fixed: bgfx.cmake built example-common without `USE_ENTRY=1` (upstream GENie sets it), so ImGui never received keys, text or modifiers. Shortcuts and text fields had not worked. |
| Reusable materials | Done | `.material` files (MATERIAL2 with an asset ID table; MATERIAL1 still loads; texture paths relative to the file). Objects link to one with `Object::materialFile` (LEVEL6). Level::load reloads linked files and keeps the stored values if a file is missing. In Studio, double-click or drop a material in Content to link the selection. Save as material... creates one, and Detach unlinks. Edits to a linked material reach every object using it and are written when the level is saved. Core test and TestStudio cover it. |
| Prefabs | Built | `.prefab` files are level files with one root and its descendants (`savePrefab`, `loadPrefab`). An instance root records its file (`Object::prefab`, LEVEL7). `Level::load` brings every instance up to date with its file (`refreshPrefabs`) and keeps what the instance has of its own: changed fields, added objects and removed parts, in the optional `PREFABS` section (`Scripts/TestFeatures.ps1 -Only Prefabs`). A missing file keeps the saved parts. Studio: place from Content (at the orbit target), Save as prefab..., Apply (writes the instance and updates all instances), Reset to prefab, Unlink. A prefab in a prefab stays linked (core test). Undo of Apply also gives the file back (`Scripts/TestEdits.ps1`). Save as prefab... has no UI test. Prefabs inside prefabs stay linked (core test). |
| Model previews | Done | Content rows for models (OBJ, glTF, GLB), prefabs and materials (on a sphere) show 64 px renders. Engine `previewLevel` and `previewCamera` (bounds framing) build the scene on a worker; a separate `Lighting` loads and renders one preview at a time into its own framebuffer (views 200+), so the open level's assets are not evicted. Above 500 pictures, those not seen for 300 frames go. OpenGL targets are flipped when drawn. Core test and TestStudio (log check) cover it; frames inspected on all three backends. A preview follows every file it shows: the model, its buffers, textures, materials and prefabs. |
| Multiple scenes | Built | Scene tabs above the toolbar. Each tab keeps its level, file, undo and redo, selection, camera and saved state; the active one lives in Studio's members and the others are stashed. "+" opens an empty tab; a .level from Content or a drop opens in a new tab (or shows its tab). Closing an unsaved tab uses the Save / Don't save / Cancel prompt; middle click closes. Tabs are locked during play. Background tabs autosave, and exit asks about every unsaved tab. TestStudio covers new tab, switch back and close without saving; the exit prompts for several tabs are not tested (automated runs skip them). |
| Developer tools | Done | Command line with suggestions while you type (TestFields), performance, scene report, render views, overlays, simulation speed, walk mode, screenshots. See [Studio-developer.md](Studio-developer.md). TestDeveloper covers them; the overlays and most render views were checked in pictures. |
| Settings in the Inspector | Done | Marks for what differs from the prefab or the default, a menu to reset, copy and paste one setting, and `-` where the selected objects differ (`Studio/fields.inl`, TestFields). Open: the settings of Scene, Lighting and Rendering have no marks. |
| Cutscene editor | Built | Timeline with drag, fields, undo, preview and camera path. TestDeveloper covers add, drag, undo, save and play. Ctrl selects more entries, which move, copy and go together (`Scripts/TestEdits.ps1`). |
| Projects and project hub | Built, with own settings and templates (`copyProject`, core test and TestProject) | A project is a folder with `<name>.aqua-proj` (PROJECT1: name, start level), `Assets/{Models,Textures,Materials,Prefabs}` and `Levels/` (sample assets are sorted by `assetFolder` and copied with `copyAssets`, which keeps IDs and rewrites references between the copies) (engine `Project`, `createProject`, recent list `readRecent`/`writeRecent`/`touchRecent`; core test "Projects"). Studio starts in a hub: recent projects with last-opened time, New project (name, location with folder picker, sample scene or empty), Add existing, Show in Explorer, Remove from list, missing folders flagged; `--project <folder>` skips it. The engine folder (shaders, layout, `Studio.projects`, logs) is fixed at launch; the open project is the working folder. TestStudio covers create, reopen and remove. Not yet: per-project settings, project templates beyond the sample, delete of a project from the hub. |

## 5. Physics and gameplay

| Item | Status |
|---|---|
| Capsule, convex hull and static mesh colliders | Done | `Object::collider`: automatic, box, sphere, capsule, hull, exact mesh. Exact mesh is for static bodies that are not triggers. It can move with a component and carries what stands on it. Levels store it in an optional `COLLIDERS` section, so other files do not change. Core test: rays, a walk through an arch, landing, outlines, file round trip. Studio has a picker, a `collider` command and a true outline in the Colliders overlay (`colliderEdges`). Equal objects share one shape. A body grows with `Components::resize`. More shapes on one object: `Object::colliders`. |
| Collision layers, triggers, raycasts and events | Done | Engine API, covered by the core test "Collision layers, triggers, contact events and ray casts". `Object::layer` (0–15) and `Object::collides` (mask) use Jolt's `ObjectLayerPairFilterMask` (Jolt built with 32-bit object layers); `Object::trigger` makes a Fixed body a sensor. `Physics::contacts()` returns begin and end events (solid and trigger) since the last call; `Physics::raycast(from, direction, length, layers)` returns object, point, normal and distance, skipping triggers. Saved in LEVEL9; older levels load with layer 0, all layers, no trigger. Studio edits them under Body and parent. One broad phase layer for all bodies (`shortcut:` in physics.cpp). |
| Character controller | Done | Studio walk mode uses Jolt `CharacterVirtual` for steps, slopes and walls. `Physics::place` and `enable` move or remove fixed bodies. |
| Constraints and joints | Done | `Object::joints` (`BodyJoint`): weld, ball, hinge and slider with limits, rope. To another body or the world, up to 8 for each Dynamic object. Joined bodies do not collide. Levels store them in an optional `JOINTS` section. Copy, remove, paste and prefabs keep the links correct (core test). `Physics::joints()` gives the ends for drawing. Studio has fields, commands and an overlay. The components Motor, Spring and Break act on them (core test, TestPhysics). The component Cord draws ropes. A Cord can pull its rope around corners (features test). |
| Cloth, bending ropes and vehicles | Done | Soft bodies and wheeled vehicles of Jolt: the components Cloth, Cord with `bend`, and Vehicle (features test). A tight rope goes around corners with `bend` on **Around corners**, also corners that move. |
| Water, decals and roads | Done | The components Water, Decal and Road, on three APIs (gpu test). A road levels the ground, carries bridges and can be solid. The component Row makes fences and rails (features test). The component River flows down through points, digs its bed and takes things along (features test). Water can have a current with a flow map, which AQUA draws around stones and shores (features and gpu test). |
| Doors and windows cut in walls | Done | The component Cut takes shapes out of a solid object, in the picture and in the physics (features test). It works while editing. |
| Recorded play | Done | `engine/playtest.hpp` and **Developer > Recorded play**: the keys of a play, done again after a change, with what is different (features test, `TestCreate`). Many are checked at once in the background, each in a program of its own. Menus and regions are in it. A recording with a menu keeps the names of the objects, so that it still works when a level gets other objects. |
| Cars that drive themselves | Done | The component Driver on a Vehicle follows a Road and stops behind others (features test). They let others go first at crossings, and overtake. |
| Rocks, stairs and buildings from numbers | Done | The components Blend (smooth shapes and caves), Stairs, Building (also round, with railings) and Rooms, in the picture and in the physics (features test). They work while editing. A building can have an L as its plan. |
| Fire, storms and time that goes back | Done | The components Fire, Storm and Rewind (features test). Rewind takes the other components back too. Things that were made go away, and things that were removed come back. |
| Physics materials | Done | `.physics` files, `Object::physicsFile` (`Scripts/TestFeatures.ps1`). |
| Things that shatter | Done | The component Shatter: Voronoi pieces of a convex shape, and pieces that break again (features test). A pot can be hollow. |
| Configurable joints and ragdolls | Done | `JointAxis` and the component Ragdoll (`Scripts/TestFeatures.ps1`). The component JointDrive and scripts change drives during play. A character that lies gets up into its clips (`rise`). The component BoneLimit changes one bone. |
| Menus and scores made of components | Done | `engine/interface.hpp`, see [Components.md](Components.md) (`Scripts/TestFeatures.ps1`). Lists scroll, also with their bar. Parts can be dragged in the view and snap to each other. The component Language translates the words. The component Entry takes typed text. |
| 2D games | Done | A 2D or 3D start for a project, `engine/flat.hpp`, the components Sprite, SpriteAnimation, Tiles, OneWay, Player2D, Camera2D and Parallax, and the Tiles panel (`Scripts/TestFeatures.ps1`). See [Components.md](Components.md). Slopes in a map and platforms to jump through (`OneWay`) too, slopes over two tiles, and ground that chooses its own edges and inner corners. Lamps shine at night (`light` of Camera2D), and bodies cast shadows. Two to four players share one picture. |
| Story editor | Done | **Tools > Story**, `engine/story.hpp` and the component Story: dialogue, answers, goals and checkpoints on the map, conditions and changes (`Scripts/TestFeatures.ps1`). See [Components.md](Components.md). Portraits: the component Portrait. Voices: `voice` of a step. Translations: the component Language. Notes and groups in the graph. |
| Navigation | Done | `engine/navigation.hpp` and the components Navigation, Agent, Obstacle, Link and Leaps (`Scripts/TestFeatures.ps1`). Our own code, after the method of Recast. Agents and the scripts that walk go around each other (`Components::steer`, `Scripts/TestFeatures.ps1 -Only Crowd`). They go around the player too. A grid finds who is near. |
| Characters that decide | Done | `engine/brain.hpp` and the components Team, Senses, Brain, Spot and Zone: trees of choices in `.brain` files, choice by score, memory, friends that tell each other, turns to attack, cover, and costly parts of the walking map. **Tools > Brain** edits a tree and shows it while the game plays (features test, `Scripts/TestBrains.ps1`, `Scripts/TestFeatures.ps1 -Only Minds`). The component Rules uses the same files for what happens in a level, and a brain can have another one inside it. Characters with the component Leaps jump over gaps and climb onto ledges. |
| Gameplay components and lifecycle callbacks | Done | `component.hpp`: `Behaviour` with `start`, `update` and `touch`, a type registry for a program's own types, and channels between objects. Ready types: see [Components.md](Components.md). Levels store them in an optional `COMPONENTS` section and keep unknown types. Studio has fields and commands and runs them in Play and in walk mode. See [Components.md](Components.md). Scripts are C++ files in `GameScripts/`: Studio makes them, attaches them and builds itself again. They can make copies of objects while the game runs (`Components::copy`, `Scripts/TestFeatures.ps1 -Only Copies`) and remove them (`discard`). Open: time trials do not run components. |
| Play over a network | Done | `engine/match.hpp`, the menu **Play together** and **Play in two windows** (features test, `Scripts/TestMatch.ps1` with lost packets and delay). See [Export.md](Export.md). Open: a test on two real computers, IPv6, regions around each player. |
| Input action mapping and controllers | Built | `engine::Actions` (`input.hpp`): named actions with keys, buttons, sticks and triggers, a text file for a player's own bindings, and labels for the device in use. Slipline and Emberline use it. See [Input.md](Input.md). The component SecondPlayer divides the screen for two to four (features test). Open: a physical controller has not been tested. Highland and Studio still read keys directly. The component Rumble makes controllers vibrate (not tried with a real one yet). |

## 6. World and environment

| Item | Status | Notes |
|---|---|---|
| Reusable cell window | Partial | `CellWindow` in `engine/simulation.hpp`. Synchronous. |
| World partition with asynchronous regions and persistent object state | Built | `Regions` in `engine/world.hpp` and the Region component, see [Components.md](Components.md). The Regions overlay shows what they load. A Region that is not loaded shows a simple stand-in. 32,768 objects at once: 30,000 take 12 ms a frame in AQUA. |
| Terrain, sculpting, painting | Done | [Terrain.md](Terrain.md). One field has up to 2,048 x 2,048 cells and 4 km a side. It can have holes, heights from a picture, and erosion by rain. Parts far away have fewer triangles. No caves. |
| Vegetation and foliage instancing | Built | Plants are stored in the terrain (`Terrain::kinds`, `Terrain::plants`, up to 200,000) and copy an object of the level with its children. Brush, fill and commands in Studio. Equal meshes share one instanced draw in the depth, color and shadow passes, also for normal objects. See [Terrain.md](Terrain.md). `Terrain::Kind::trunk` makes plants solid (core test, TestPhysics; 100,000 take 32 ms at the start of Play). Each kind can sway in the wind. Open: choosing plants on the GPU. |
| Placing by rules | Done | The component Scatter and `Runtime/src/scatter.cpp` (features test). See [Components.md](Components.md). |
| Time of day, weather | Built | The components Day and Weather, see [Components.md](Components.md). Sun, moon, stars, sky colors, clouds with moving shadows, rain and snow that stay out of buildings, and surfaces that get wet and dry again, and snow that lies, melts and gets tracks. The editor view can show the start hour and the weather. |

## 7. Audio, animation and scripting

| Item | Status | Notes |
|---|---|---|
| Spatial audio | Done | The component Echo gives a room its sound (core test), and SoundGroup makes many quieter at once. `Object::sound` and `engine::Sounds`: distance, left and right, start on play, touch, channel or script, in the editor and in exported games. See [Sound.md](Sound.md). WAV and OGG (own decoder, core test), and MP3, M4A and FLAC with the decoders of Windows. Walls make sounds dull with the component Muffle, less near a corner or a door. Long files load while the game plays. Open: playing long music from the disk without all of it in memory, more than one sound file for each object. |
| Audio stream | Done | `engine/audio.hpp`, Windows only. Open: Slipline and Studio still have their own output code. Long music is read while it plays, and an object can have more sounds (core test). The components Speech and Doppler (features test). |
| Skeletal animation | Done | `engine/animation.hpp`: text clips, blending, two-bone reach. The components FootPlant, HeadLook, RootMotion, HandReach, SpringBone and Lips (features test). A character can take the clips of another one with the same bones, also when they have other names (`Rig::borrow`, features test). `Components::animate` plays and blends the clips of imported characters. The GPU moves the vertices (`Lighting::poseMesh`): 50 characters of 916 triangles take 0.2 ms on the CPU. A mesh with an active shape, or with more than 128 bones, still uses the CPU. Far away a character has fewer triangles. Open: shapes on the GPU. |
| In-engine cutscenes | Done | `engine/sequence.hpp`: cameras, actor marks, lines, fades and events from a text file. Studio has a timeline editor; `Sequence::text` and `save` write the file. The component Cutscene plays one in AQUA and in exported games. |
| Movies as MP4 | Done | `engine/movie.hpp`, with the encoder of Windows (features test, `Scripts/TestMovie.ps1`). See [Export.md](Export.md). |
| Keyframe animation of objects | Done | `engine/keyframes.hpp`, the component Animator and a panel in Studio (`Scripts/TestCreate.ps1`). One file moves an object and those below it. Eight ways between two keys, one of them a curve with two handles. More keys can be moved and copied together. |
| Animation state machines | Done | The component Walk changes between standing, walking and running with the speed of the object (core test, TestCharacter). The component Clip adds states: while a channel is on, rises, falls and lands (core test). The component StateGraph and **Tools > State graph** draw free states and conditions (`engine/states.hpp`, core test, `Scripts/TestFeatures.ps1`). A Clip can move only one bone and those below it (core test, example Wave). A state can mix clips by speed, so that stand, walk and run are one state (core test, example States). Open: a graph inside a state. A state can hold another graph (core test). |
| Scripting with reload | Done | C++ only, by Olle's decision on 2026-12-21. AQUA builds the scripts and loads them again while it is open (`Scripts/TestScripts.ps1`). It builds when a file is saved, if you want. New scripts also load while the game plays, and it goes on where it was. |
| Reflection for scripts and editor | Planned | |

## 8. Build and distribution

| Item | Status |
|---|---|
| Standalone runtime without Studio | Done | `Player` runs the levels of a game with physics, components, scripts and cutscenes, in first person or from behind an Avatar. |
| Saved progress in exported games | Done | `engine::Progress` in `engine/world.hpp`: level, place, kept values and changed objects, also in regions. A core test and TestLevels cover it. See [Export.md](Export.md). Three saved games for each exported game. A level stays as the player left it with `stay` of Exit. Characters go on in the middle of their clips. |
| Asset packaging and project configuration | Done | `packLevel` collects the files that a level uses, and `writePack` puts them in one compressed `data.pack`. Exported games have a photo mode (TestFeatures), a Settings menu and the project's `Icon.png` (TestLevels). Compressed pictures (BC7) were tried and left out, see log entry 92. |
| Code from other projects | Done | Newest Dear ImGui, MikkTSpace, AMD CAS sharpness, clips by direction, calls in crash reports and the outline of the selection. See [Borrowed-code.md](Borrowed-code.md) |
| Crash reports | Done | `reportCrashes`: a text file with the end of the log, and a dump for Visual Studio. AQUA writes in `Crashes`, a game in `%APPDATA%/<game>/Crashes` (TestRecovery). Names the part of the program and the script that ran. Faults of the graphics driver and `abort` leave one too. Nothing is sent. |
| Windows export from the editor | Done | File, Export game. The folder has the C++ runtime and the licenses. See [Export.md](Export.md). Open: a signature. |

## Audit, 2026-12-21

This snapshot records the initial audit. The sections above supersede it for current status.


Verified by reading every Runtime source file and running BuildEngine.cmd (4 of 4 CTest cases pass).

| Area | Actual state | Weakness |
|---|---|---|
| Scene | `engine::Scene` has generational entity slots and a parent hierarchy. `engine::Level` is a separate flat object list with parent indices. | Two scene models. No components. `Level::matrices()` builds a throwaway Scene and validates the whole level on every call. Studio calls it several times per frame. |
| Rendering | `Renderer` draws instanced vertex-colored meshes with frustum culling (Highland, GPU tests). `Lighting` draws GGX objects with one sun shadow map and one point light (Studio). | `Lighting` has one draw per object, no culling (its `culled` stat is always 0), a fixed 24 m shadow area, and tone mapping in the material shader. No HDR target, no post-processing, no normal maps. |
| Assets | OBJ (one mesh per file), PNG, JPEG, BMP, TGA and PPM. Decoding runs on job workers. | `Lighting::prepare` waits for the jobs on the render thread. Assets are identified by path strings. Studio stores absolute paths from the file dialog. MTL materials are ignored. No cache, IDs or hot reload. |
| Physics | Jolt 5.3.0 boxes and spheres. Imported meshes use a bounding box. | No capsule, hull or mesh collider. No layers, triggers, raycasts or events. |
| Editor | Fixed three-panel layout, gizmos, picking, undo and redo, play mode, OBJ and texture import. | Depends on the bgfx example host (`example-common`, entry, ImGui wrapper). No shortcuts, multi-selection, autosave or unsaved-change guard. Rotation is entered in radians. |
| Core | Worker pool, fixed clock, cell window. | No logging, assertions, error reporting or profiler. |
| Missing | Audio, animation, scripting, input mapping, packaging and a standalone runtime. | |

The Runtime library itself does not include bgfx example code. Studio, Player and the games have `Engine::Host` for the window.
