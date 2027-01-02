# AQUA Engine development log

Newest entry first. Each entry states what changed, how it was verified, and what is left. Plan and status live in [ROADMAP.md](ROADMAP.md).

<!-- engines -->
## 2027-01-02 (230) - Reusable gameplay HUD

- [HUD guide and captures](GameplayHUD/README.md). Add Gameplay HUD in the Hierarchy or place RadialMeter, ProgressBar and Crosshair under a Canvas. The preset binds health, stamina and score. Existing levels stay unchanged.
- D3D12 Studio creation, save, reload, play and export checked with Scripts/TestGameplayHud.ps1. Also inspected an exported copy of Forest.level. The feature suite passed with segmented fill, clamping, ring values, icons and warning colors.

## 2027-01-02 (229) - Camera-filtered terrain lighting in live probes

- Committed baked texel sampling as 1fce979 first. Live probes now filter terrain color and height using camera footprint estimates and cached color mips. Baked volumes remain unchanged.
- [Saint Barth report](LiveTerrain/README.md) and [viewer](LiveTerrain/index.html). Same baked copy for both executables. Median D3D12 deltas were +0.106, +0.024 and +0.070 ms. Little visible change. Full live solves in the separate CPU check took 2.97 s cold and about 0.84 s warm. Four image pyramids used 85.33 MiB.
- D3D12 regression and Studio bake, reopen and export passed. Repeat 1080p solver output was stable. Both higher resolutions changed the probe coefficients. CPU refresh latency remains a limitation.

## 2027-01-02 (228) - Terrain texels and height blending in baked lighting

- Committed four-layer and path work as f8c5fc8 first. Use wrapped mip-zero bilinear terrain samples, variation offsets, alpha or brightness heights and normalized exponential weights. Reuse decoded layer images for each world bake. Live probes retain average colors.
- [Saint Barth report](TerrainTexels/README.md) and [viewer](TerrainTexels/index.html). All 148 sector charts matched the previous coverage. Island copy baked in 169.89 s. D3D12 median changes were within 0.11 ms. The waterfront difference was barely visible.
- D3D12 regression suite passed with equal-histogram texture placement, alpha and brightness checks. Rebuilt Studio passed the small bake, reload and export test.

## 2027-01-02 (227) - Painted terrain bounce and procedural paths

- Committed terrain and plants as 81791ab first. Use four bilinear ground weights and mean layer texture colors at ray hits. Gather static generated paths across a 16 m border. Include paths without model assets.
- [Saint Barth report](SectorPaths/README.md) and [viewer](SectorPaths/index.html). Island copy has 877 eligible paths. Bake took 234.94 s. Occupied texels fell 6.9% as receiver coverage changed. D3D12 median deltas were +0.191, -0.067 and -0.084 ms. The 1080p and 4K p95 times increased.
- D3D12 tests passed including paint blends and a translated procedural road. Studio small-project bake, reopen and export passed. Full island tested in the benchmark harness.

## 2027-01-02 (226) - Terrain and plant lighting across sectors

- Committed packed charts as f8d7dbd first. Sector bakes now gather parent and sibling terrain patches and plant instances. Ground bounce uses the first layer. Neighbor paths remain excluded.
- [Saint Barth report](SectorLand/README.md) and [frame viewer](SectorLand/index.html). The copied island has 23 visible parent tiles and 1,304,450 authored plants. Full bake took 164.11 s including overlap with other test work. Total storage stayed at 181,819,168 bytes. Pooled median D3D12 GPU times rose 0.107, 0.050 and 0.090 ms at 1080p, 1440p and 4K.
- D3D12 tests passed including translated terrain, canopy and disabled shadow controls. Studio small-project bake, reopen and export passed. The full island used the benchmark harness.

## 2027-01-02 (225) - Packed surface UVs and cross-sector lighting

- Committed sector lighting as ee743d1 first. Bake Lighting now packs planar charts, samples irradiance at triangle positions and gathers nearby static meshes and local lights from adjoining sectors. Legacy probe and projected map files remain readable.
- [Saint Barth measurements](SectorUV/README.md) and [frame viewer](SectorUV/index.html). The copied island baked in 103.08 s. All 148 smaller sectors have maps, up from 111. Median GPU time changed by +0.20, -0.14 and +0.27 ms at 1080p, 1440p and 4K. The main visible difference is brighter shaded plaster under the balconies.
- Probe fallback remains for crowded cells and surfaces outside the chart budget. Neighbor terrain, paths and vegetation instances are excluded.
- D3D12 tests passed including the translated emissive neighbor test. Studio baked AQUAGI03, reopened and exported byte-identical lighting in a small test project. The full island used the benchmark harness.

## 2027-01-02 (224) - Sector probes and projected irradiance maps

- Committed the 10 km bake fix first as 4183032. Bake Lighting now processes direct Region files, stores the volumes on the parent scene, and computes adaptive sector grids plus six depth-tested lightmaps for volumes up to 512 m. Older files remain readable.
- [Saint Barth report](SaintBarthLighting/README.md) and [frame viewer](SaintBarthLighting/index.html). Copy of the island plus 148 sectors baked in 85.87 seconds. Sector borders and hidden projection layers remain limitations. The median of three run medians increased by 0.37, 0.12 and 0.82 ms at 1080p, 1440p and 4K. Timing variation was large.
- D3D12 renderer tests and Studio bake, reload and export passed. The full island was baked through the benchmark tool using the shared bake functions. The Studio workflow test used a small project.

## 2027-01-02 (223) - Saint Barth lighting bake test

- After a84b7f9, tested D3D12 Studio on copies of the island and sector 128 0. The island produced a grid but failed validation. Allow non-casting, nonphysical baked RoomLight volumes to span multiple terrain tiles. Keep the ordinary object limits. The gpu-d3d12 test passed with a 14,338 m regression case.
- Both levels saved and reopened. Each file contained 6,912 finite, populated probes. Approximate job start to file write was 9.58 s for the island and 3.47 s for the sector. The island spans 14,338 by 10,242 m, so probes are about 597 by 427 m apart horizontally.
- Viewport comparisons show before above and after below. [Player start](BarthBake/island.png) at frame 1500 changed by 0.001 mean absolute RGB levels. [Government House](BarthBake/sector.png) at frame 600 was identical. The smaller live volume takes precedence. [Same sector with NATURAL 0 on both sides](BarthBake/control.png) shows an excessively dark baked courtyard. Keep local lighting enabled. No changes to the game project.

## 2027-01-02 (222) - Scene lighting bake, temporal filtering and frustum corners

- [Studio controls](Studio.md#bake-lighting-and-viewport-quality) include a background bake of indirect diffuse light for loaded static geometry and a temporal scale menu. Save the scene to retain its .aqualight probe grid. Rebuild after static changes. This is a capped volume, not per-texel UV lighting. Grid thumbnails use textured spheres.
- Native temporal AA uses directional edge filtering and history rejection. Smaller render scales include a wider reconstruction footprint at 33 and 40 percent. Tighten box bounds across frustum planes and test diagonal separation for GPU plants.
- Scripts/TestBakeLighting.ps1 passed with a byte-identical exported grid. The exported game reached frame 100 on D3D12. Final detail, forest and GPU tests passed. The two-metre shadow test now requires three draws including the surviving shadow draw. Pixel checks still verify shadow changes. No performance claim.

## 2027-01-01 (221) - Direct3D 12 throughout AQUA

- Studio, Player, filming, material compilation and exported games use D3D12 through bgfx. Ship 82 DXIL shaders. Re-export older games. Other platform implementations remain in upstream source and are disabled in AQUA builds.
- Record the current back buffer before presentation. The 1080p60 H.264 and AAC test film passed the cut, timing and repeatability checks. Export, levels and surfaces passed. All six selected runtime tests passed, including renderer enumeration. Saint Bert's moving harbor ran at 1080p, 1440p and 4K. This smoke run overlapped testing and is unsuitable for performance comparisons.
- DXC required dropping the conservative depth hint on distant impostors. They still write computed depth. The old D3D11 pipeline statistics query was retired.
- Added [13 research and design documents](Research/AQUA/) as supplied.

## 2027-01-01 (220) - Retain sun cascades as the camera travels

- Keep each light projection while all eight receiver corners, overlap and the filter margins fit. Check caster height and the original texel size. Use the fixed depth layer during camera motion and revalidate the geometry of each cascade.
- [Comparison](ShadowTravel/index.html) and [report](ShadowTravel/README.md) against b74714d. Saint-Barthélemy D3D11 harbor draws fell 33–36%. At 4K the far static cascade appeared in 10 of 240 GPU samples. Frame time varied substantially between runs. Read both timings before estimating game performance.
- Reproduced a 3 cm translation invalidating the old cache. Tested retention and compared with a fresh render after a cut. Built Player and Studio. All four renderer suites passed. Compared 15 readbacks. No game export.

## 2027-01-01 (219) - Separate fixed and moving sun shadow casters

- Added an on-demand 12 MiB static depth atlas. Retain fixed casters per cascade, restore the depth map and draw moving bodies and foliage over it. Camera projection changes can still force full shadow draws.
- [Comparison](MovingSun/index.html) and [report](MovingSun/README.md) against f41a592. Median GPU time fell 2.2–3.4% in one wind replay. The 1440p p95 increased. The separate camera-motion replay is in the report.
- The moving-box test first reproduced redundant near-cascade triangles on the old path. Verified cached output against fresh depth and checked that only 12 box triangles remain. D3D11, D3D12, Vulkan and OpenGL renderer suites passed. Built Player and Studio. No game export.

## 2027-01-01 (218) - Incremental sector loading and sun cascade caching

- Prefetch region data privately, build matching rows on workers, collect large update dependencies in parallel and slice subsequent mesh and texture uploads. Physics and scripts still attach together.
- Retain matching sun tiles, stabilize TAA receiver and plant bounds and reuse unchanged indirect plant commands. Projection changes, moving casters or wind can require full redraws.
- [Comparison](StreamingSun/index.html) and [report](StreamingSun/README.md) against 4767580. Stationary 1440p GPU time fell 3.2–5.9%. Stationary 4K drew about 40% fewer batches but frame times varied. Moving 4K regressed. Median CPU work on the 11 sector transitions went from 7.71 to 8.77 ms.
- Built Player and Studio. Core and projects passed. Renderer tests passed on D3D11, D3D12, Vulkan and OpenGL before the final parallel request scan. Measured that scan in the separate travel replay. No game export.

## 2027-01-01 (217) - Harbor material submission and D3D12 pipeline cache

- Cached lit uniform bindings, checked small rigid parts against existing occlusion coverage, added benchmark CPU submission and p99 output, and enabled a bounded D3D12 pipeline cache in Studio and Player.
- [Comparison](HarborMaterials/index.html) and [report](HarborMaterials/README.md) against f71d479. D3D11 metallic time dropped 19.5-35.0% and frame medians dropped 7.85-19.20%. D3D12 GPU time did not improve. Images differed slightly. Retained the original and repeat checks.
- Built Studio and Player. RenderTests passed directly on all four backends. Verified cache reuse and recovery in an isolated folder. No game export.

## 2027-01-01 (216) - Saint-Barthélemy depth and material rendering

- Added position-only opaque depth programs, reduced fallback map reads and trimmed light and room uploads. Extended ForestGpuBench to load the seven harbor sectors at the player start.
- [Comparison](SaintGPU/index.html) and [method](SaintGPU/README.md) against 58d10a4 on D3D11. Median frame times fell 2.46-4.16%. Metallic roughness remains dominant with no clear isolated improvement. At 4K p95 rose from 30.99 to 33.71 ms. Small image differences also occur in baseline repeats.
- RenderTests passed D3D11, Vulkan and D3D12 under CTest. OpenGL exceeded the 60 s timeout and passed directly in 68.33 s. No game export.

## 2027-01-01 (215) - Forest GPU comparison

- Added ForestGpuBench, earlier rejection for single-view impostors and two FXAA shortcuts. Rebuilt DXBC, GLSL and SPIR-V.
- [Comparison](ForestGPU/index.html) and [measurements](ForestGPU/README.md) against af8cdac on D3D11, RTX 3050 OEM. All 15 RGBA pairs matched. Median total GPU time fell 0.79-1.09% across three sizes. FXAA was consistently cheaper. Foliage savings remain uncertain and 4K p95 was slightly higher. Other backends still need runtime checks.

 - GPU frame time research

- [Research report](GPU-Performance/index.html) and [Markdown edition](GPU-Performance/README.md) connect 48 external references with archived AQUA profiles and a ranked experiment plan. All GPU timings are historical. No renderer changes.
- The standalone C++20 timestamp helper passed synthetic tests with MSVC against the vendored bgfx header. Checked local report links, chapter anchors, reference count and the three calculator defaults. Rebaseline current scenes before acting on older profiles.

## 2026-12-31 (213) - Displaced structural damage

- [Compare the pier and steps](Fracture/index.html). Studio can bake missing chunks into a separate mesh using adaptive edge subdivision and seeded inward displacement. Use closed convex rigid meshes. Custom collision shapes and LODs are unchanged.
- Studio baked, saved and reopened a fractured box. EdgeBench checked mesh closure and depth, then measured D3D11 GPU medians of 1.203 to 1.272 ms on the pier and 1.100 to 1.381 ms on the five steps. Unique stair meshes increased scene draws from 8 to 26.

## 2026-12-31 (212) - Chipped stone and concrete

- [Compare the pier and steps](Spall/index.html). The optional spall profile derives chip coverage, cavity shading and normal slopes from a procedural height field. It keeps existing geometry and does not change silhouettes. The demos use selected edge strips.
- EdgeBench d3d11 Runtime/shaders build/spall/test stone measured 8 draws in both scenes. Studio saved the profile on 12 existing strips without duplication. Shader compilation passed for DXBC, GLSL and SPIR-V.

## 2026-12-31 (211) - Procedural edge relief and adjustable damage

- [Compare six captures](EdgeRelief/index.html). Studio creates or updates wear coverage, procedural bevel normals and one-step parallax on the existing edge strips. Relief keeps the original mesh and does not change depth or silhouettes. Receiver shading approximates the parent material with its constant tint, roughness and metallic.
- Studio created and updated 12 strips without duplication. EdgeBench passed on D3D11/12, Vulkan and OpenGL. The D3D11 shader cabinet used 12 triangles and 8 scene draws versus 444 and 10 for real bevels. Frame times were close at 0.795 and 0.799 ms.

## 2026-12-31 (210) - Rounded meshes with edge wear

- [Compare the captures](Bevel/index.html). Studio can bake a world-space radius into an immutable mesh with area and angle weighted normals and rebuilt tangents. The original creases guide editable edge strips. Limited to closed convex solids with three planes meeting at each vertex.
- Studio baked, saved and reopened the fixture with 12 strips. EdgeBench passed on D3D11, D3D12, Vulkan and OpenGL. The 80 mm six-segment example moved the edge inward 33.137 mm on its bisector. D3D11 median frame time rose from 0.7891 to 0.8021 ms. Studio compilation overlapped some runs, so CPU measurements are noisy.

## 2026-12-31 (209) - Edge decal instancing and channel packing

- [Comparison and timings](DecalBatch/index.html) show 12 compatible strips in one draw. Direct3D 11 CPU render submission averaged 0.0635 ms after batching versus 0.1015 ms before. The projection still reads depth and writes shaded RGB only.
- EdgeBench checked visibility and draw counts on Direct3D 11/12, OpenGL and Vulkan. It also checks mixed-resolution mask packing and a PNG round trip. [Tools / Channel packer](DecalBatch/README.md) exports linear RGBA masks. Packing runs synchronously and the user assigns the resulting PNG to material slots.

## 2026-12-31 (208) - Edge decals

- [Edge wear](EdgeDecals/README.md) folds decal UVs onto both faces of a crease. Studio can generate a batch of editable child decals from the Material menu or the edgedecals command. Projector boxes now use consistent triangle winding.
- Studio created all twelve strips on a box from the menu, saved them, and passed the command undo/redo and reload checks. EdgeBench passed on D3D11, D3D12, Vulkan and OpenGL. The flat decal regression produced 890 green pixels and zero unrelated changes. One draw per visible strip, rigid meshes only for automatic placement.

## 2026-12-31 (207) - Shadowed air and HDR highlights

- [Four lighting comparisons](Atmosphere/README.md) include a Sun Hall walk, raw D3D11 measurements, and a new level in Projects/Surfaces. The existing froxel grid now samples two depths, blends shadow splits and responds to camera and density changes. Surface and volume extinction share RGB coefficients. Bloom uses a soft luminance knee before downsampling.
- Against 8cccffe, mean median frame times changed by -0.060 to +0.094 ms at 1080p on the RTX 3050 OEM. RenderTests passed on D3D11, D3D12, Vulkan and OpenGL and Studio stepped Sun hall 60 times. Thin shadows remain limited by froxel resolution and the sun shadow range.

## 2026-12-31 (206) - Vertex paint and terrain horizon culling

- Studio Tools > Terrain now paints rigid meshes into separate .vpaint snapshots. TestVertexPaint.ps1 exercised a stroke, Undo, Redo, save and reopen. Only RGB changed on 12 of 1,080 corners in the UI fixture.
- [Comparisons and measurements](Ridge/README.md) cover the D3D11 RidgeBench runs. Frame time averaged 3.167 to 1.616 ms behind a ridge with identical captures. The 12,000-box layout is a stress test. Ordinary meshes use vertex tint and cutout alpha. Skins and explicit LOD groups are excluded.

## 2026-12-31 (205) - Spectral wind sea and breaking crests

- [Wave comparisons](Water/Breakers/README.md) include a new Cove terrain, four paired clips and two 1080p trials per setting. The new options add 0.12 to 0.54 ms to average median frame time on the RTX 3050 OEM.
- The waterAnswers test, six Studio play checks and Ocean exports on D3D11, D3D12, Vulkan and OpenGL passed. The active surf strip supports terrain and fixed boxes. Curl and spray are visual. The FFT uses one periodic tile.

## 2026-12-31 (204) � Breaking waves, persistent foam and drying sand

- [Surf trials](Water/Surf/README.md) includes paired images and movies, raw timings and settings for the 1-in-8 beach. New entry levels are Beach and Depth steps. The Water component accepts surf, beach_x and beach_z.
- All 16 engine tests passed after a separate run of gpu-gl, which initially timed out. TestWaterScenes played five levels and ran a clean Ocean export on four backends. Direct CPU field evaluation and incremental sampling agree to 0.000008 m at cell centers in the test.
- About 1 ms more CPU time on the two 1080p D3D11 views. The simulation covers one local strip. Arbitrary coastlines and overhanging waves are still open.

## 2026-12-31 (203) � Water detail and three playable examples

- [Water trials](Water/README.md) includes captures, camera passes, timings and remaining work. Added optional detail, crest shaping shared with buoyancy, river mesh clearance and flow fixes, and frustum checks for reflection selection.
- All 16 engine tests, TestWater and TestWaterScenes passed. Studio played each level for 60 steps. The new scenes were measured on D3D11 only.

## 2026-12-30 (202) — Grass mesh and card comparison

- [Grass trials](Vegetation/Grass/README.md) compares unchanged, geometry and hybrid levels with four and 15 grass types. The original project stays unchanged. Build VegetationBench and run Scripts/CompareGrass.ps1 to make a playable copy.
- The new meshes have 48 triangles at middle distance and 12 far away. The hybrid combines masked cards with real blades. The separate color and normal atlases are shared. Young, old, dry and trampled forms use the same detail steps as healthy plants. The limit per terrain is now 32 types, including trees.
- Fixed a missing gameplay contact on terrain with only procedural ground cover. A character supplied zero contacts in the reproduction and one after the fix. Feature tests cover that path and the new limit. Scripts/TestGrass.ps1 and Scripts/TestVegetation.ps1 passed. The fixed-camera checks found wind, folding and recovery in 27 groups.
- At the meadow edge, two 1080p Direct3D 11 runs gave 10.77 ms GPU with the original grass, 9.39 ms with 15 geometry types and 10.00 ms with 15 hybrid types. The extra types cost about 0.9 ms of CPU submission. No other GPU or API was timed.

## 2026-12-30 (201) — Vegetation: ground that grows by rules, one wind, light through leaves

- **Colors in the corners of models** (glTF `COLOR_0`). The engine ignored them before. Old levels with such models change.
- **Plants cover the ground by rules** (`Terrain::Kind::density`, `cover.hpp`, `COVER` in a level, command `cover`): density, groups, layers, heights, slope and shade. The level keeps only the rules, the seed and the strokes of the brush (`Brush::Kind::Grow`, command `grow`).
- **Living plants** (`PostSettings::lively`, command `lively`): one wind over the land, plants that keep their length, and grass that lies after a walk (`bend.hpp`). Off in old levels.
- **Light through leaves** (`Material::thin`), leaf pictures that keep their area far away, and loose leaves that become fewer with distance (`withFewerLeaves`).
- **Importer:** a glTF material with `alphaMode` MASK and no other values keeps its holes.
- **Examples:** `Projects/Vegetation`, a woodland trail, a wetland and a library of plants from `Scripts/MakePlants.py`. [Guide](Vegetation/README.md), [results](Vegetation/RESULTS.md).
- **Checks:** all 16 test programs of the engine pass. TestVegetation (new), TestNaturalLight, TestWeather, TestWater, TestSurfaces, TestDeveloper and TestExport pass.
- **Cost:** woodland trail 4.5 to 10.2 ms, wetland 4.1 to 5.7 ms (1920 x 1080, Direct3D 11, RTX 3050). Old forest with all of it off: 0.15 to 0.2 ms more, from the larger corners.
- **Left:** no roots or bark with real depth, few needles on the spruce near the camera, and corners show on leaves on the ground below 0.5 m.

## 2026-12-30 (200) — Realistic surfaces: scanned materials, bumps on the ground, wetness for each material

- **Layers of a terrain have bumps, roughness and shade** (`Layer::normal`, `Layer::surface`, `GROUNDMAPS` in a level, command `layer_maps`). Before, a normal map on a terrain did nothing, as a terrain has no tangents.
- **True distance** (`PostSettings::exact`, command `exact`): smaller sizes of pictures keep their light, cut-out leaves have no dark edges, and far bumps look rough. Off in old levels.
- **Shade in the fog** (`PostSettings::fogShade`, command `fog_shade`): fog under trees and roofs gets less light. It is on where Natural light is on. This closes the first open point of entry 199.
- **Takes up water** (`Material::soak`): each material gets dark or shiny in its own way in rain. Water stands in the low parts of its height.
- **Examples:** `Projects/Surfaces`, a forest path and a wet street, each with a level from before. `Scripts/MakeSurfaces.py` gets the six CC0 materials of Poly Haven. [Guide](Surfaces/README.md), [results](Surfaces/RESULTS.md).
- **Checks:** all 16 test programs of the engine pass on Direct3D 11, Direct3D 12, Vulkan and OpenGL. TestNaturalLight, TestWeather, TestWater, TestDeveloper, TestStudio, TestExport and the new TestSurfaces pass.
- **Cost:** forest path 6.57 to 6.81 ms, wet street 4.71 to 5.02 ms (1920 x 1080, Direct3D 11, RTX 3050).
- **Left:** on Vulkan a frame takes about 3 ms longer than the graphics card needs when the fog has light or shade. The engine from before does this too. The cause is not known.

## 2026-12-30 (199) — Natural light: shade under trees, a sky with a bright side

- **Natural light** in Rendering, and the command `natural_light` (`PostSettings::natural`, `NATURAL` in a level). It is 0 in old levels, and the picture is then the same to the last pixel. 32 m fits most levels. [Results, pictures and measurements](Lighting-study/RESULTS.md).
- **Plants hold back the light from the sky** and throw on their own color (`leaves.hpp`). This is also in RoomLight with `outdoors`. Before, the plants of a terrain did nothing there.
- **A box of light goes along with the camera**, without an object in the level. A RoomLight that somebody made wins. Bright signs light what is near.
- **The sky has a bright side** (`SkySide`), in the light on things and in reflections. Clouds take it away.
- **The fog follows its lamps.** Where a lamp goes out or moves, the old light no longer stays for many pictures (`airChanges`). This is for all levels with Light in fog.
- **Checks:** all 16 test programs of the engine pass. New: `leafShade`, `Tests::naturalLight`, sides of the sky, and `Scripts/TestNaturalLight.ps1`. TestDeveloper, TestWeather and TestExport pass.
- **Cost:** forest with 10,000 plants, 1920 x 1080, Direct3D 11, RTX 3050: 6.19 ms before, 6.21 off, 6.59 on. An update takes 0.6 s on a job.
- **Left:** fog over dark ground has the light of the open sky. In a split screen the box goes along with the first player. Not seen in a whole game.

## 2026-12-30 (198) — Mud that keeps tracks, and light in the fog in water and mirrors

- **Soft layers of terrain** (`Terrain::Layer::soft`, `SOFTGROUND` in a level): the button with a person in **Layers**, or the command `soft 2 1`. Feet, wheels and things leave marks there, as in snow. Marks are darker and smoother than the ground and have sides. In rain, water stands in them, and full rain washes them flat in five minutes. No layer is soft in old levels.
- The marks are those of the snow (`Tracks`), 6 cm fine and up to 32 m from the player. They change the light on the ground, not its shape.
- **Light in fog** now also shows in monitors, mirrors and the largest flat water. Each has its own small grid, 80 x 45 x 32. The lens of the water picture is oblique, so `fs_airover.sc` takes that out of the depth.
- **Tried in a copy of Saint-Barthelemy**, whose level did not change. With its own thin fog, `fog_light 4` gives rays of the sun over the hills in the morning. Its lanterns get no glow, because its fog starts at 250 m. With `fog .004`, `fog_start 1` and `fog_light 1.5` they do. Thick fog of .002 with 4 is too bright toward the sun.
- **Checks:** all 16 test programs of the engine pass, on Direct3D 11 and 12, Vulkan and OpenGL. New ones: marks in mud, in rain and on hard ground, a lamp in the fog in a mirror and in water at its right place, and rain that washes marks away. Of the Studio checks, TestDeveloper, TestInterface, TestWater, TestWeather and TestStudio pass.
- **Cost:** forest, 1920 x 1080, Direct3D 11, median of the graphics card. Soft ground: about 0.1 ms. The light in the fog with a lake: about 0.6 ms, and the measurement moves by as much.
- **Left:** wet ground with a soft layer does not mirror what is around it (`mirrors`), because its shader has no free place for the picture. The picture in water shows the light in the fog, but not the fog itself, as before.

## 2026-12-30 (197) — Light in the fog

- **Light in fog** in Rendering, and the command `fog_light` (`PostSettings::fogLight`, `FOGLIGHT` in a level). The sun and all lamps shine into the fog of the level, with their shadows and those of the clouds. It is 0 in old levels, so they look as before.
- It is the main idea of "Creating the Atmospheric World of Red Dead Redemption 2" (Bauer, SIGGRAPH 2019). The view is cut into 160 x 90 x 64 blocks out to 1,000 m. `cs_air.sc` finds the light in each block, `cs_airsum.sc` adds them up from the eye outwards, and `fs_airover.sc` adds the sum to the picture. The places move in their blocks from picture to picture (Halton), and nine tenths come from the pictures before. See `Lighting::Data::fillAir`.
- **Volumetric fog** in the graphics levels also sets the blocks: 80 x 45 x 32, 160 x 90 x 64 or 240 x 135 x 96.
- The component Mist and this share the light of the lamps (`air.sh`).
- **Already there** from the same list of techniques: GGX and split-sum light from around, blocks of lamps, shadow cascades, clouds with depth, probes, SSAO, bloom, ACES, and antialiasing over several pictures.
- **Checks:** `Tests::fogLight` in `gpu.cpp` (a lamp, a thing beside it, a turn of the camera, a roof in the sun) passes on Direct3D 11 and 12, Vulkan and OpenGL. All other test programs of the engine pass. Seen by eye in the start scene of AQUA.
- **Cost:** forest, clouds, 1920 x 1080, Direct3D 11, median of the graphics card: 7.0 ms without, 7.2 Low, 7.6 Medium, 8.6 High. With 100 lamps: 8.9, 9.2, 9.7 and 11.1. AQUA was open at the same time.
- **Left:** monitors and the scene in water did not show this light until entry 198. The light behind glass and water is that of what lies behind them. Not seen in a whole game.

## 2026-12-30 (196) — "Powered by AQUA" while a game loads

- **An exported game** shows the Cube Q logo, "Powered by AQUA" and a bar when it starts, for two seconds at least, and then fades to the level. It is there before the first level is read. A later level that loads shows it too, in place of the text "Loading..." over a level with missing parts.
- **A loading screen of the creator** (`loading` of a Canvas) comes after the two seconds at the start, and in place of it for later levels.
- `Runtime/host/powered_by.hpp` draws the logo from points, so it is sharp at each size and needs no file. Tests with `--screenshot`, `--ui-test` or `--route` do not wait for it, except with `--brand`.
- **Checks:** `TestBrand.ps1` (new) looks at the first picture, the logo, the fade and the level on Direct3D 11, Vulkan and OpenGL. TestLevels, TestExport, TestMatch, TestInterface and TestMovie pass.
- **The bar moves while the level is read.** At the start, another thread reads the level, makes its physics and loads the first regions, and the player draws (`behindBrand`). Nothing knows how far that is, so this part of the bar goes by time. After it, the bar counts files, and the last ones count for more: they are the large ones.
- **The first level is read once.** The start read `game.level` two times, the first time only to know if it is a title screen.
- **A slow load**, seen in a normal window: Saint-Barthelemy, 1280 x 720, RTX 3050. The game shows after about 16 s, before after about 18 s (one or two runs each). Before, the bar was empty for 10 s. Now it stands still for 1 to 3 s at two places at most.
- Found there and fixed: the two seconds were counted with the time step of the game, at most 0.1 s for a frame, so a slow load kept a creator's loading screen away for too long. Now it is the real time.

## 2026-12-30 (195) — Twice the frames on a large map, and clouds that do not jump

- **Plants on the graphics card:** a level can have 384 different draws of plants, not 256 (`mostLists`, `cs_plants.sc`, `cs_orders.sc`). Saint-Barthelemy has 281, so the processor did all its plants in one thread.
- **Collect draws** does less work again and again. The parts of a plant are looked up once for all grounds (`PlantKinds`). The tables for the card grow in place. Grounds find at the same time which of their triangles hide something, without those outside the picture (`hidingGround`). Objects go to the threads in parts of 512, not 2,048.
- **Clouds** jumped up to 26 pixels from picture to picture. `vs_sky.sc` took the direction of a pixel from `u_invViewProj`. Far from the middle of a level that has too few digits, and each small move of "Steady edges" gave another direction. Now it comes from `u_invProj` and `u_invView`.
- **Checks:** Saint-Barthelemy, 1920 x 1080, High, RTX 3050, on foot in the town: median 41.2 ms before, 20.5 ms after; 95 % of frames under 45 ms before, 23 ms after. Collect draws at the start place: 24 ms before, about 11 ms after. Five pictures of the same moments, with and without the second change: no visible difference. A film of a camera that turns: a cloud moves 1.3 to 1.9 pixels in each picture.
- Not done: no automatic test looks at the clouds far from the middle of a level.

## 2026-12-30 (194) — A debug menu, one choice for graphics, and fast regions

- **Debug menu.** F8 in an exported game shows frame times, the use of the processor and of the graphics card, memory, draw calls, regions, and the longest passes and parts (`Runtime/host/debug_panel.hpp`).
- **Graphics** in the settings is one choice: Low, Medium, High, Ultra (`graphicsLevels`). The page with 18 effects, **Quality** and **Textures** are gone from the menu. `Settings.txt` keeps its lines, so old files still work.
- **Levels load faster.** `Level::load` looked for the files of each object on disk again, and copied the table of files for each object. Now it looks once for each file. A region of 933 objects: 1.6 s before, 0.07 s after.
- **Stand-ins** of regions share their models and mean colors (`StandInParts`). 117 regions: 61 s of work in the background before, about 2 s after.
- **Checks:** Saint-Barthelemy with 117 regions, 1920 x 1080, RTX 3050, on foot in the town: median 57.3 ms as one level, 41.2 ms with regions; 95 % of frames under 61 ms before, 45 ms after; no waits. First picture after 56 s before, 13 s after. Stand-ins seen by eye for the first time. `TestLevels.ps1` presses the new buttons, and all 16 test programs pass.
- Not done: most of a frame is still "Collect draws" in one thread (24 of 40 ms there). The graphics card works 31 % of the time.

## 2026-12-30 (193) — A character with clips does not copy the level

- **Animations** has `dress`: it puts the poses, the tints and the hidden objects in the level itself, and `Worn::undress` puts back only the objects that changed. The Player uses it for each picture. Before, one character with clips copied all objects in each frame. `shown`, for Studio, still makes the copy.
- The special case for hidden objects in the Player (entry 192) is gone, because `dress` does the same.
- **Checks:** Saint-Barthelemy, 23,851 objects, 1920 x 1080, RTX 3050, on foot in the town, median of a frame with the character: 66.1 ms before, 57.3 ms after. All 16 test programs pass; `Tests::dressed` in `gpu.cpp` is new.

## 2026-12-29 (192) — Weather that changes by itself

- **Climate**, a new component, plays the kinds of weather of a `.weather` file: limits, how long, what can follow, and which sound follows which quantity. See [Weather](Weather.md). `WeatherPlan` reads the file and `WeatherCycle` is the clock, without a level (`climate.hpp`).
- **Afloat**, a new component, rolls and heaves a ship with the waves of its Water.
- `Air` has `gloom` (dark clouds without rain) and `breeze` (wind over the ground). The breeze slants the rain, and moves plants and each Cloth. With no breeze, all of this is as before.
- **Storm** reads `every` in each step, so that Climate can change it. 0: no lightning.
- **Player** has `--keep <name> <value> <seconds>`: a kept number for tests.
- **Wet ground mirrors the picture.** With `mirrors` in the look, wet terrain uses the new shader `fs_groundwet`: pools and wet soil show houses and things. It has no marks in the snow and no light through colored glass, because all 16 places for textures are in use. All wet things are a little smoother than before.
- **Shadows of the sun, "Low":** each of the 4 x 4 texels counts by the part of it that is in the filter. The edges had square steps. An edge is about 10 % wider (`shadowEdges`: 1112 to 1222).
- **Far plants:** more than about 1 km away, a bush could be a hole with the sky in it. The test for "is this pixel in the ball of the object" now has room for the steps of the depth.
- With `gloom`, the light comes from all clouds, the ground throws back less, and the fog has one color. Before, fog and pools shone brighter than the sky.
- **Day** has `lean`: how far to +Z the sun and the moon pass. Below 0, they pass in the south. Its `moon` makes the night brighter. **Lamp** has `hides`: the object shows only while the channel is on, for a flame or a glass that shines. A sound of Climate can follow `hour`.
- **Hidden objects:** the Player does not copy the level any more when objects are only hidden. In a level with 23,779 objects, a frame went from 63.6 ms to 53.4 ms (median, 1920 x 1080, RTX 3050). With a Motion or a Tint it still makes the copy. Studio also still makes it.
- **Wet ground:** with Climate, steady rain makes the ground 1.6 times as wet as the rain is strong, up to 1. Before, rain of .6 made almost no pools.
- **Checks:** all 16 test programs. Saint-Barthelemy at 1920 x 1080 on an RTX 3050, 66 m on foot in the town, median of a frame: 48.6 ms without the new components, 50.6 fair, 51.0 gale, 52.5 in a change to thunder. The processor sets this speed, not the graphics card (13 to 16 ms).
- **Left:** a Water that Regions brings later keeps its own waves. Climate has no seasons and does not use the time of day.

## 2026-12-29 (191) — The wind of the clouds

- **Weather** has the field `wind`: meters that the clouds move in a second, 0 to 30. The default is .6, as before, so old levels look the same. The shadows on the ground go along.
- The way of the clouds is added up in each step (`Air::blown`), so they do not jump when another Weather with another wind starts.
- Check: `days()` in `core.cpp` (6 m and 50 m in 10 s), and the cloud shadows in `gpu.cpp` move with the wind. All 16 test programs pass.

## 2026-12-29 (190) — A camera sees as far as it says, and a lone plant stands straight

- `far` of the component Camera can be up to 30,000 m. A game with a walking player and the view in the editor use the largest `far` of the cameras in the level (`sightOf`), and at least 1,800 m as before. An island of 10 km was cut off at 1,800 m.
- Check: `features.cpp` tests the limits and `sightOf`. All 16 test programs pass. The map Saint-Barthelemy, with `far` 14,000, shows its whole island.
- **Fixed:** a plant without wind that was the only copy in its draw became a bar of hundreds of meters. A draw of one copy uses the matrix of the copy, and the height of the root of the plant is in that matrix (`alone`). Check: `plants()` in `detail.cpp` compares one tree as an object and as a plant. Mean difference 14.0 before, and less than 0.00001 after.
- Left: flicker of surfaces that are close together, far away, was not measured.

## 2026-12-29 (189) — Far shadows of the sun in every second picture

- `Lighting::reuseFarSun`: the third shadow map of the sun stays for a second picture. Its things are then not searched either. The player uses it, but not for films, and Studio only while a level plays. In the editor, each picture has its own shadows.
- The map is drawn again at once when the view needs more than the map has (at 60 FPS: a turn faster than somewhere between 60 and 120 degrees per second), when the sun or the list of things changes, after `cut()`, and when a thing moves whose shadow can fall there. With the usual 60 m of shadows, this map starts 15 m from the camera, so a late shadow of a runner would be seen to jump. Less than half a texel (4 cm) does not count.
- A character or another mesh that changes its shape, and whose shadow can fall there, also stops it. A level with many people in the distance gains nothing.
- The lowest point where a shadow can fall comes from the box of a solid thing, not from the ball around it. A wide floor gave a point far below it.
- GPU time at 1920 x 1080, Direct3D 11, RTX 3050, still camera: Forest at eye height −3.4 % (−0.20 ms), with Low −6.1 %, Canopy −3.9 %, Forest from 60 m −1.3 %. The boxes (188) did not change beyond the noise. Single slow frames are not faster.
- Check: `farSun()` in `gpu.cpp` has ten cases, each compared with a picture that has its own shadows. A camera that walks at 5 m/s and turns through Forest and Canopy: at most 0.002 % of the pixels change visibly. A box that runs 2 to 8 m before the camera there does not stop the saving, and one 20 m away does.
- All 16 test programs pass, and `TestExport`, `TestLevels` and `TestDeveloper`. `core` failed once at a time limit for sounds (`soundWays`) with three other tests beside it, and passed alone.
- Left: in both levels, wind did not change the pictures of the comparison, so late shadows of leaves in strong wind were not seen. Only one graphics card was measured. No gain with more than one eye or monitor.

## 2026-12-29 (188) — Several threads look through the objects of a level

- `gather()` went through all objects on one thread. Now it does so in parts of 2,048 objects (`Part`), each with its own lists, and joins them in the order of the objects. The order decides between surfaces with the same depth. A level with fewer objects has one part, and works as before.
- The memory of the batches goes to the next picture (`spare`).
- Frame time at 1920 x 1080, Direct3D 11, i5-13400F, medians, the mean of the runs:

| Scene | Before | After |
| --- | ---: | ---: |
| 25,600 boxes | 7.06 ms (142 FPS) | 4.24 ms (236 FPS) |
| The same behind a wall | 7.00 ms (143 FPS) | 4.18 ms (239 FPS) |

- No change in Forest and in a crowd of 400, where the graphics card is the limit.
- Check: `manyParts()` in `gpu.cpp` compares a small scene with the same scene among 18,000 objects. It fails when the parts are joined in another order. The pictures of boxes, wall, Forest, crowd and Canopy are the same as before, byte for byte. All 16 test programs pass.
- Left: the boxes all have one mesh and one material. A level with thousands of different materials was not measured. The shadows of large meshes that can be behind a wall (`shades`) and the plants of a field are still on one thread. The processor is still the limit for the boxes.

## 2026-12-29 (187) — A forest is faster, most of all with low graphics

- **The depth prepass stays when ambient occlusion is off.** It was a part of AO, so a player who chose "Off" got full lighting on all hidden leaves, and a lower FPS. The AO passes themselves are still left out.
- **Impostors cost less.** The prepass tells the graphics card that their depth is never nearer than their card (`SV_DepthGreaterEqual`), and draws near things first. The card is as large as the box of the object, not as its ball. The color pass leaves out a pixel before it reads the pictures, when the prepass found something else there.
- Frame time at 1920 x 1080, Direct3D 11, RTX 3050, before and after:

| Scene | High | Low |
| --- | --- | --- |
| Forest, eye height | 6.45 to 5.48 ms (155 to 183 FPS) | 8.00 to 4.97 ms (125 to 201 FPS) |
| Forest, from 60 m | 6.44 to 5.87 ms | 7.12 to 5.50 ms |
| Canopy, eye height | 6.29 to 5.21 ms (159 to 192 FPS) | 7.69 to 4.71 ms (130 to 212 FPS) |

- Forest on the other APIs, eye height: Vulkan 16 % less, Direct3D 12 14 % less, OpenGL about 4 % less.
- Check: `checkPrepass()` in `detail.cpp` compares AO off with an AO of strength 0, and it failed before. The number of passes in `gpu.cpp` without AO is one more. All render tests pass on the four APIs. The pictures of before and after have a PSNR of 55 to 65 dB.
- The place of the early `discard` in `lit.sh` counts: after the derivatives, the forest from 60 m took 0.7 ms more on Direct3D 11. OpenGL needs it after them.
- Left: a level of 25,600 boxes with AO off takes up to 0.1 ms more GPU time, but the CPU is its limit. Only one NVIDIA card was measured. When three copies run at the same time, `gpu-d3d11` often fails at `other(plain, shot()) == 0` in `materials()`: 8 of 12 runs, and 4 of 12 with the renderer before this change. In the runs that were looked at, one color value of one pixel changed by 1 of 255, once, some frames after the start. The cause is not known. Alone, the test passed 9 of 9 times. The study with the next steps: [Polygon-performance](Polygon-performance/README.md).

## 2026-12-29 (186) — The waits of both threads in the Performance panel

- The panel shows how long the main thread waits for the render thread, and the render thread for the main thread (`waitRender` and `waitSubmit` of bgfx). With GPU time, they show if the CPU or the graphics card is the limit.
- **Record 600 frames** has two new columns at the end: `wait_render_ms` and `wait_submit_ms`.
- Check: Studio at 1280 x 720, Direct3D 11, medians. Forest with full detail: frame 22.4, GPU 22.5, main thread waits 20.3 ms. A level with 25,600 boxes: frame 12.2, GPU 1.0, render thread waits 11.4 ms. `Scripts/TestDeveloper.ps1` checks the new columns.
- Left: tests run with a fixed clock, so `frame_ms` is always 16.67 there. The frame times above come from the times in the log.

## 2026-12-29 (185) — Crisper leaves in impostors, with the correct brightness

- FXAA does half as much on impostors, whose pixels are smooth already. The alpha of the scene tells it where they are.
- Impostors get less sun where leaves with different normals are mixed. From 60 m high, `Forest.level` was 4 % too bright, and now it is less than 1 %.
- Cost: 0.1 ms of GPU time at 1920 x 1080, 2 %, where impostors fill the picture.
- Check: `fromHigh()` in `detail.cpp` compares brightness and edges with meshes, and it failed before. The check of the copied depth now lets less than 20 values differ by 3 at most, because two shaders can round differently.
- Left: the leaves are still softer than those of a mesh, because three pictures are mixed.

## 2026-12-29 (184) — Impostors with pictures from above only

- **Pictures from above only** (`Object::impostorAbove`, command `impostor above`): the 13 x 13 pictures cover the upper half of the directions. Same memory, and 14 to 20 % nearer to the full mesh for a tree in `DetailTests`. See [Distance-detail.md](Distance-detail.md#pictures-from-above-only).
- Seen from more than 10 degrees below, the object is a mesh. Plants on the graphics card do the same: a part with this setting has a second job for the plants seen from below, and only for squares that can have them.
- **Level format.** An optional `ABOVE` section after `IMPOSTORS`. Other files do not change. An older build cannot open a level that has it.
- Check: new parts of `core.cpp` and `detail.cpp` (Direct3D 11, Vulkan, OpenGL) and of `Scripts/TestDeveloper.ps1`.
- `Forest.level` uses it for its trees, branches and stones: 3 to 12 % nearer to the picture without impostors, for 1 to 2 % more GPU time.
- Left: the change to the mesh at 10 degrees is at once. From high above, impostors of leaves are softer and about 4 % brighter than the mesh, with both settings. Fewer and larger pictures (9 x 9 of 116 pixels, the same memory) were tried and not kept: the leaves stay as soft and become brighter.

## 2026-12-29 (183) — A notebook with papers

- **NotebookComponent** shows a book with people, places, papers and entries from a `.book` text file. The player looks closer at a part of a paper, reads it as text, puts another beside it or on top of it, marks papers that do not belong, and finds the places that an entry means. All is kept with the saved game.
- `Runtime/src/book.cpp` reads the file and names the line of a fault. Its pictures are exported and its words can be translated, as those of a story.
- In a menu, the arrow keys and the D-pad go to the nearest control in that direction, such as from a list to the map beside it. Without one there, they go to the next as before.
- An **Image** of an interface can show a part of its picture (`Control::from`).
- Check: a new part of `scripts.cpp` plays both puzzles, closes the book, and loads the kept numbers again. New parts of `core.cpp` (the pictures go along into a game) and `features.cpp` (the directions).

## 2026-12-29 (182) — A game that can be played with only a controller, and larger talks

- **Fault:** the menu of a game (Start) did not hear a controller, because the program did not tell Dear ImGui that there is one. Now the D-pad and the left stick go through it, A chooses and B goes back.
- **Fault:** the D-pad did nothing in talks and in menus made of a Canvas. It now does the same as the left stick, and it walks.
- **Fault:** the size of texts in **Settings** made the buttons of a talk larger, but hardly the words, because their box had no room. `Components::letters()` tells a screen how large the letters are, and a **Story** makes its box higher, also when the player changes the size during a talk. The program sets it.
- **SurveyComponent:** while the drawing is up and a place to mark is within a meter, **Use** marks it before it reads a note. The sheet is below the line that tells what to do.
- `--press` of the Player takes the buttons of a controller and `stick:x,y`.
- Check: new parts in `features.cpp` and `scripts.cpp`, and in `Scripts/TestFeatures.ps1` a talk and the settings used with a controller.
- Left: all of this was tried with simulated input. Nobody has held a real controller.

## 2026-12-28 (181) — Steps that differ by ground

- **FootstepAudioComponent** takes the names of boxes, as OpenForPlayerComponent does. It plays only while the player is in one of them. One object for each ground gives steps on stone, grass and linoleum.
- `Components::inside(object, at)` tells if a point is in the box of an object. Echo, OpenForPlayerComponent and the steps use it. Before, two of them had their own copy.
- Check: a new part of `scripts.cpp` walks over two grounds. It fails without the change.

## 2026-12-28 (180) — A new look for the editor

- **Look.** The theme Graphite with the accent Azure is the default, with the colors of a picture that Olle chose. See [Editor-UI.md](Editor-UI.md#look-and-arrangement-since-2026-12-28).
- **Arrangement.** Workspaces are tabs below the menus. Play, Pause and Step are in the middle. Project and Console are tabs below the view, Project has a tree of the folders, and a strip beside the view opens tools. The panel "Scene" is now "Hierarchy", and "Content" is "Project".
- **Controls.** Sliders have a knob and a field for the number, lists look like buttons, and the axes have letters.
- An earlier `Studio.layout.ini` is kept as `Studio.layout.ini.old`. Own workspaces from before open their tools in the normal arrangement.
- Checks: all 46 editor suites passed, the last ones after corrections of their own positions. Pictures at 1280 x 720 and 960 x 600, in play, in the big view, in the project hub and with the themes Light and Night.

## 2026-12-28 (179) — People go away with the floor above

- **Fault:** OpenForPlayerComponent did not hide an object with Walk or another animation. A person on the third floor stood in the air above the lobby. Objects with bones are drawn in a loop of their own, and it did not read `open`. It does now. They go at the middle of the fade and do not fade themselves.
- **StoryWalk** clicks only on what is nearly level. Before, a click could meet a wall and take the player to the ground in front of it.
- **Hints of keys** do not show while a talk or another menu is open. The keys do nothing then, and the hint was behind the box.
- **Player** has the key R for `--press`, for tests.
- Checks: a new part of `detail.cpp` (5250 pixels of a hidden person before, 0 now) and of `features.cpp` (the hint). Both fail without the change.

## 2026-12-28 (178) — An old drawing over the floor

- **SurveyComponent.** The player holds up a drawing of the floor and marks where the place is different. Each mark is a kept number, so stories can use it. A wrong mark has an answer.
- **ClickToWalkComponent** leaves a click to the script that calls `pick` for an object without HighlightComponent. Its mark on the ground was a broken sign and is a cross now.
- **Recorded play** also has the clicks in the scene. Before, a script that uses the mouse did nothing when the recording played again.
- Checks: a new test in `scripts.cpp` (marks, save and load, E, a recorded click), all 16 engine tests, and the editor tests TestDeveloper and TestScripts.

## 2026-12-28 (177) — A title screen, more than one game in a program, and climbing

- **Title screen.** `title` of a Canvas makes its level a main menu: no Esc menu, and the mouse is free. A Button can open a `.level`, and its `game` (1 to 3) chooses the saved game. It says "go on" when there is one. Esc in a game then has **Main menu**, and an Exit to the title ends that game.
- **ClimbLineComponent.** Click a place and climb to another one, for a price that is paid once.
- **CompanionFollowComponent** comes in beside the player after it was hidden or left far behind, and goes to other floors in a level with a Navigation.
- **Story.** A Wait step can show its text as the goal.
- **StoryWalk** plays the stories of a game without a window, with clicks, and reports what the player cannot get to.
- Checks: new tests in `features.cpp` and `scripts.cpp`, and all 16 engine tests.

## 2026-12-28 (176) — 14 of the 62 codes expanded

Each entry, its limits and the reasons for the other 48 are in [Engine-62-expansions.md](Engine-62-expansions.md).

- **Game screens.** Dials begin at any angle, cover a part of a turn and go both ways (17). Bars fill from the right, the top and the middle (46). `{place#|st|nd|rd|th}` for places, and counting rules for five more languages (55).
- **Shapes.** `turn` of Lathe for half columns and slices (33). **Soften** rounds a shape and keeps its sharp edges (61). **Save for a 3D printer...** writes STL and counts open edges (52).
- **Light and color.** `white <color>` finds the white balance (24). `haze` of Day gives each hour a real sky (72). **Goes with it** offers five colors that match (93). Round pictures of Photo mode say what they are (65).
- **Motion.** `drag` and `slipstream` of Vehicle (18). `pull_line` of Particles (82). The black of a cutscene comes from each side (77), or closes around an object (79).

## 2026-12-27 (175) — Code from 100 engines, outside the roadmap

The best code of 100 open engines that the license permits, one commit for each. See [Engine-100-review.md](Engine-100-review.md) and [Borrowed-code.md](Borrowed-code.md).

- **1 ezEngine.** **Move to the grid of the world** in the snap settings: objects end on the grid, also when they began beside it. Copied from `ezSnapProvider::SnapTranslation`.
- **2 Crown.** Exported games use an even frame time: uneven frames do not make motion jump, and no time is lost. Copied from `DeltaTimeFilter::filter`.
- **3 rbfx.** `curl` and `curl_size` of Particles and of the parts of an effect: whirls in the air carry smoke, magic and leaves about. Copied from `CurlNoise3DInstance::Generate` and `PerlinNoise::GetDouble`.
- **4 O3DE Atom.** **Dark parts** and **Bright parts** in Rendering: own colors for the shadows and the light, such as blue and orange. The weights are copied.
- **5 Wicked Engine.** SpringBone: hair, a tail or a cape goes around the body, and `limit` holds how far it turns. The push out of capsules and the limit are copied.
**5 Wicked Engine.** **Fog from** in Rendering and the command `fog_start`: near things stay clear, and the fog begins at a distance. The way it begins is copied.
- **6 OGRE-Next.** Lamp: `ies` gives a Point or a Spot the light of a real lamp, from a file of its maker. The reader of the files is copied.
- **7 Lumix.** The Texture maker has **Bend**, for walls and floors made by hand. The warp is copied. Saved textures from before open as they were.
- **9 Panda3D.** `.wav` files with A-law or µ-law play. Copied from the tables of `wavAudioCursor.cxx`.
- **10 Urho3D.** Drop a `.tmx` map of Tiled on the view: its layers become Tiles, its picture objects Sprites and its rectangles triggers. Copied from `TmxFile2D`.
- **11 Godot.** Ctrl+K finds commands, objects and files with letters left out, the best first. Copied from `FuzzySearch`.
**11 Godot.** Number fields take sums such as `(2+0.5)*2`. Copied from `Expression`.
**11 Godot.** Copy and paste between AQUA and other programs. Copied from `DisplayServerWindows::clipboard_set` and `clipboard_get`.
**11 Godot.** All files of a drop from Explorer come in, not only the first. Copied from `DropTargetWindows::handle_hdrop_format`.
- **14 Overload.** Each copy of an object has a name of its own: **Box copy**, **Box copy (1)**. Copied from `String::GenerateUnique`.
- **15 Torque 2D.** **Equal gaps** in Arrange and `spread x gaps`: the same empty space between objects of different sizes. Copied from `GuiEditCtrl::justifySelection`.
- **16 Cocos2d-x.** A Sprite with Exact mesh or Convex hull has a body with the shape of its picture, so one drawn picture can be the ground of a level. Copied from `AutoPolygon::marchSquare` and `rdp`.
- **17 Axmol.** `border` of an Image: a frame, a panel or a speech bubble of any size keeps its corners. Copied from the SLICE9 part of `Sprite::updatePoly`.
- **18 GamePlay3D.** `downforce` of Vehicle: the air presses a fast car on the road, so it holds in fast bends. The idea is from `PhysicsVehicle::applyDownforce`, the code is our own.
- **20 Lumos.** With the eye that adapts, a small bright lamp or the sun does not make the whole room dark. The mean of the middle of the histogram is copied.
- **23 Acid.** **Big pixels** and **Old television** in Rendering, and the commands `rows` and `screen`: looks of old games. The glass, the lines and the big pixels are copied.
- **24 Filament.** **Warmth** and **Green to magenta** in Rendering, and the commands `warmth` and `magenta`: the light of the picture gets warm, cool, green or pink. The white balance is copied.
- **25 Torque 3D.** **Align low sides** and **Align high sides** in Arrange, `align y low`. Copied from `WorldEditor::alignByBounds`.
- **27 Diligent Engine.** The shadows of the sun have edges that are 5 to 9 % narrower, at no cost: each shadow map covers the smallest ball around its part of the view.
- **28 Donut.** A tall tower, a mountain or a thing high in the air keeps its shadow. Before, all that was more than 60 m toward the sun from the view was cut off. The reach of the map is copied.
- **29 MiniEngine.** Motion blur: what stands still, such as the player, leaves no smear on the background that moves. The weights are copied.
- **30 nCine.** `loop` of SpriteAnimation can go back and forth, for breathing and swinging. The idea is from `RectAnimation`, the code is our own.
- **31 Atlas Engine.** Design only: `box` of **ExtraSound**, a sound that fills a place, such as a forest or a river.
- **33 Skylicht Engine.** The component **Lathe** turns an outline around an axis: vases, columns, bowls, barrels, bottles and own shapes. The code that makes the mesh is copied.
- **34 Hyperion.** `mountains <seed> <height> <width>` and **Make mountains** in the Terrain window: mountains with ridges, and low land between them. Copied from `TerrainGenerator::SampleProceduralBaseHeight` and `TerrainNoise`.
- **38 Hork.** Drop a `.map` of TrenchBroom or Quake on the view: brushes, triggers, lamps and entities become objects of AQUA. Copied from `ConvexHull` and `ConvexHullVerticesFromPlanes2`.
- **40 RaZ.** **Clips of another character** reads motion capture files (`.bvh`). The reading of the joints is copied from `BvhFormat.cpp`; the motion is our own.
- **41 Isetta.** The sticks of a controller steer slowly and in each direction. Copied from `InputModule::DeadZoneOptimize`.
- **42 FlexEngine.** The Sound maker has 43 ready sounds: steps on seven grounds, animals, tools, wind, waves, a campfire, calm music. The recipes are copied.
- **45 ObEngine.** Paste `tomato` or `#f80` in a color field. Copied from the names of `Color`.
- **46 Thunder Engine.** An **Image** of a game screen fills with a kept number, from its left or its bottom: health, fuel, hearts.
- **48 Yave.** The mouse pointer shows arrows at the edge of panels and a line over text. Copied from `to_cursor_shape` and `to_windows_cursor_icon`.
- **49 Garden.** The list of objects scrolls while you hold a dragged object at its edge. Copied from `HierarchyEditorSystem::preUiRender`.
- **50 MoerEngine.** Each crash leaves a report of its own, and its text is there also when the dump fails. Copied from `CreateUniqueArtifactPair`.
- **51 Echo.** A short press of a key or button counts also when the game is slow. Own code, after the event queue of Echo.
- **52 StereoKit.** Import of STL models. Copied from `modelfmt_stl_binary_flat` and `modelfmt_stl_text_flat`.
- **53 olcPixelGameEngine.** Camera2D can stay until the object leaves a box, or go screen by screen. The rules are copied. The screens below 0 were wrong in the original and are right here.
- **54 LÖVE.** A **Canvas** can take its letters from a picture: a `.fnt` file of BMFont. Letters that it does not have come from the normal font. The reader of the file is copied from `BMFontRasterizer`; the drawing is ours.
- **55 Fling.** Words that follow a number: `{coins|coin|coins}` in a text, with the right number of forms in each language of a translated game. Copied from `GetPluralCategory`.
- **59 Oxylus.** glTF files with old materials (`KHR_materials_pbrSpecularGlossiness`) come in with their colors, metal and pictures, and no longer in white. Copied from `SpecularGlossiness.cpp` (Apache-2.0, changed).
- **61 Radium.** **Round** in Edit shape makes a shape by hand rounder with Catmull-Clark subdivision. The rules for faces, edges and corners are copied.
- **63 EveryRay.** **Fur** in the material: hairs on animals, toys and carpets, also on characters that move. The layers and the test of the hairs are copied.
- **64 Doriax.** `slump <passes> <degrees>` and **Let it slide** in the Terrain window: soil slides down slopes that are too steep. Copied from `TerrainErosion::thermal`.
- **65 OSPRay.** Photo mode saves a picture of everything around the camera with **Use**, for programs and pages that show 360 degree pictures. The way of each pixel is copied.
- **68 pbrt-v4.** The light in rooms is made in half the time (4.9 s to 2.3 s in a room with 4,608 points), with the same result. The split of the tree is copied.
- **69 Mitsuba 3.** Glass mirrors at both of its faces, as a real pane does: about twice as much when you look straight at it. The sum is copied.
- **70 Intrinsic.** PostProcessVolumeComponent gives a place its own look: `color`, `contrast`, `warmth`, `corners`, and `edge`, in which the look comes step by step as the player walks in. The blend by distance is copied.
- **71 Cycles.** Any color can be that of a real light, from a candle to a blue sky: right-click its name, then **Warmth**. The curve is copied.
- **72 appleseed.** **Real sky** gives a level the colors of nature for the height of its sun and for the haze. The model of the sky is copied.
- **73 LuxCoreRender.** The light in rooms goes on until it hardly changes, in place of four bounces always. Bright rooms are brighter and right within 2%. The test for the end is copied.
- **77 Skia.** The black of a cutscene comes from the left or in strips. Copied from `LinearWipeAdapter` and `VenetianBlindsAdapter`.
- **78 ThorVG.** Movies can be GIF files: **GIF** in Developer > Recorded play, or `movie 3 gif`. The encoder is copied.
- **79 Solar2D.** The black of a cutscene closes and opens as a circle. Copied from the iris filter.
- **82 Drag[en]gine.** `pull`, `pull_reach` and `pull_fade` of Particles and effects: a black hole, a portal or magic that charges up. The force with its falloff is copied.
- **86 o2.** **Do not stop at this key** in the Animator: an object goes through a key with one speed. Copied from `CurvesEditor::SmoothKey`.
- **87 Little Engine Vulkan.** An **Entry** has a cursor: Left, Right, Home, End, Delete, and Ctrl+V. Copied from `InputText`.
- **90 Scion2D.** **Springs into place** between two keys of the Animator. Copied from `ElasticOut`.
- **93 IceShard.** **Mix without grey** in the Effect window: colors between two others, around the color wheel. The conversions to OKLCH are copied, with those of Björn Ottosson; the mix is ours.
- **97 Explosion Engine.** Design only: recorded play can be checked in a project at the root of a drive.
- **99 GlistEngine.** `[color=red]words[/color]` gives words a color in stories, in the lines of a cutscene and in Text, Button and Toggle. Other words in square brackets show as they are. The reader of the marks is copied.
- **100 ETEngine.** The command line gives back the line that you began. Copied from `DebugConsole::TextCallback`.
<!-- /engines -->

## 2026-12-27 (174) — Scripts name their variables once

Step 15 of [ROADMAP.md](ROADMAP.md). See [Components.md](Components.md).

- `Behaviour::inspect` was only for the live values of the Inspector. Now it is the one list of the variables of a script. `save` and `load` use it, so a script does not write them again.
- `scriptOf` makes the fields of a component from the same list. A line with limits and a help text is a setting. The script needs no constructor.
- During play, the Inspector shows the settings too, with their limits, lists, colors, words and objects. The command `values` changes all of them.
- When scripts are built during play, variables come back by name. A new variable does not disturb the others. A setting comes back only if somebody changed it during play.
- New scripts have this form. 32 ready scripts and 11 types of the engine lost their own `save`, and most of them their own `load`.

**Decisions.** A saved state ends with a sign of the names, so a script with other variables does not take wrong numbers. Saved games from before today still load.

**Verified.** FeatureTests `variables`: all kinds of settings, limits, a saved game, one from before, one of another build, and a new build with a variable more, one with another kind and another default. CoreTests, ProjectTests, ScriptTests and CollectorTests. `TestScripts.ps1`: AQUA builds a changed script during play, and its variable is still there. The picture of the Inspector was looked at.

**The whole set, after steps 1 to 15.** All 15 engine tests pass. The five games build, and `TestWorld` and `TestSlipline` pass. All 48 editor scripts pass; `TestDeveloper` still looked for the old form of a new script, and passes with the new one.

**Limits.** Words that a script works with are shown but not saved. Variables of objects in a Region come back as in a saved game, so only when their names are the same.

## 2026-12-27 (173) — Plants chosen on the graphics card

Step 14 of [ROADMAP.md](ROADMAP.md). See [Distance-detail.md](Distance-detail.md).

- A compute shader picks how to draw each plant of a field, and makes the draws. The processor tests only squares of the terrain.
- `choose` in `lighting.cpp` stays the only place with the rules. The processor asks it once for each range of distances, and gives the shader the answers as a table.
- Shaders of the type compute are compiled with the others and go into exports.

**Verified.** DetailTests `onCard` draws a forest of 94,609 plants both ways: from the ground, from above, with wind, with a detail group and with a plant limit. At most 0.09 % of the bytes differ on Direct3D 11, Direct3D 12, Vulkan and OpenGL. Processor time for this forest on Direct3D 11: 2.67 ms before, 0.37 ms after. GPU time: 2.74 ms before, 2.80 ms after.

**Limits.** The numbers of objects, triangles and impostors do not include these plants, because only the card knows them. Shadows of lamps are still chosen by the processor.

## 2026-12-27 (172) — Network play over IPv6, and regions around each player

Step 13 of [ROADMAP.md](ROADMAP.md).

- One socket speaks IPv4 and IPv6. A name with more than one address is asked at each of them, until one answers.
- `Regions::update` counts the nearest player, also those of SecondPlayer. So a region stays while anybody is in it. This holds for two players at one screen too.
- **Play together** shows the IPv4 and the IPv6 address of the computer.

**Verified.** FeatureTests `matchFar`: two games on `::1`, the guest walks 86 m away from the host. More than 1,000 steps have the same sum on both, and both have the region and the ground under the guest. The list finds a game by its loopback address and by its own one. Addresses in ten forms. FeatureTests `matches`, CoreTests `regions`, and `TestMatch.ps1` with two exported games over `::1` that lose 10 % of the packets.

**Limits.** Not tried between two real computers or across the internet. The list of games sends IPv4 only: in a network with IPv6 alone, type the address.

## 2026-12-27 (171) — Time trials with components

Step 12 of [ROADMAP.md](ROADMAP.md).

- The rules of a time trial moved from the editor to `Runtime/include/engine/course.hpp`. `Components` holds a `Course` when the level is one, and moves it in its own step. So components, scripts, sounds, particles, screens and regions run in a time trial as in all play.
- The exported game plays time trials, with the same view and numbers on the screen (`Runtime/host/course_hud.hpp`).
- A checkpoint keeps the whole level, as a saved game does: a door that was open is open after **Continue**.
- Objects of a time trial (the ball, cores, fences, checkpoint and finish) take components and sounds in the Inspector.
- A second play path in the editor, with its own world and its own steps, is gone.

**Decisions.** The menu of a campaign and its short sounds stay in AQUA; an exported game plays a level, and exits lead on. A component that sends the player back ends the run. A saved game begins the run anew. The test players refuse a time trial.

**Verified.** FeatureTests `timeTrial`: a core works a switch, a door opens, a crash, the checkpoint with the door still open, the finish, and a level without a finish. CoreTests `course` and `courseItems`. TestCampaign plays four courses twice. TestCourse also exports a course and drives it, and the picture was looked at.

**Limits.** R and C in the exported game were not pressed by a test. The best time is not in a file.

## 2026-12-27 (170) — Characters that jump and climb

Step 11 of [ROADMAP.md](ROADMAP.md).

- The new component **Leaps** says how wide a gap, how high a ledge and how deep a drop a character takes. It works with Agent, Brain and all scripts that walk with `Legs`.
- `WalkMap::leaps` looks along all edges of the walking map for another floor within reach. A box as large as the character must fit on the whole way. Each half meter of an edge has one such place. `Navigation` keeps them for each set of numbers, and leaves out those that go through an Obstacle.
- A jump costs its length, a fifth more, and 1 m. So a character takes a bridge that is near, and jumps when the way around is longer.
- `Navigation::flights` has the characters in the air, and `Components::step` moves them: an arc for a jump, up and then over for a climb. A saved game in the middle of a jump goes on from there.
- `Legs` now crosses a **Link** in a straight line, as Agent did. Before, it tried to walk there.

**Verified.** FeatureTests `leaps`: an agent and a character with a brain cross a gap of 2.5 m and climb 1.5 m to the goal. Too wide, too high and too deep places are refused, also those with a wall or a closed door in the way. With a bridge, it does not jump. On 100 x 100 m with 300 blocks, AQUA finds 11,460 places in 0.2 s when play begins, and a way across takes 14 ms and not 7 ms.

**Limits.** The places are those of the start of play: a gap that a moving bridge leaves is not one. A character jumps only straight along the X or Z axis of the world. No clip was tried on an imported character.

## 2026-12-27 (169) — Ropes around corners that move

Step 10 of [ROADMAP.md](ROADMAP.md).

- A corner of a rope belongs to the object that it is on, and moves and turns with it. A lift that comes up under a rope takes it along, with the weight on it. When the lift is down, the rope is straight again.
- Every piece of the rope can get a new corner, not only the two at its ends.
- `Cord` keeps the corners by object. Saved games from before this open too: there a corner is a place in the world.

**Verified.** FeatureTests: a lift goes up 4 m and down under a rope of 5.02 m. The rope gets three corners, stays within 2 cm of the edges, and is at most 6 cm longer, while the lift is at its fastest. A saved game has the same corners.

**Limits.** The object at the corner feels no force. A rope goes through Dynamic objects.

## 2026-12-27 (168) — Projects with settings and templates

Step 9 of [ROADMAP.md](ROADMAP.md). See **Project settings** and **Templates** in [Export.md](Export.md).

- `.aqua-proj` can have a version, and settings that a new player begins with. An export puts these in `Settings.txt` of its data, and the game reads that file before the one of the player.
- **File → Save as template** copies a project to `Templates`, and the hub makes new projects from it. A copy leaves out exports, hidden folders and unsaved work. When a copy fails, nothing of it stays.
- The hub could already move a project to the Recycle Bin.
- **Players can add mods** moved from the menu **File** to the project settings.
- **Fixed on the way:** a picture of a level in the hub could have the sky of the picture before it.

**Decided.** An older AQUA cannot open a project file with these new lines. Files without them stay as they were.

**Verified.** CoreTests: a copy of a copy uses only its own files, and wrong files are refused. TestProject does all of it with the mouse, and exports and starts the game. The settings in the exported game were not checked on the screen.

## 2026-12-27 (167) — Marks on the settings of a scene

Step 8 of [ROADMAP.md](ROADMAP.md).

- The settings in **Scene**, **Lighting** and **Rendering** have the gray mark when they differ from a new scene, and the menu with **Reset to default**, **Copy** and **Paste**. A place and a direction of a light have no usual value, so they have no mark.
- It is the same code as for objects (`Field` in fields.inl): `setting` and `lightSetting` give it a value of the level in place of one of the object.

**Verified.** TestFields types two settings, copies one to the other, resets one, and undoes the reset. It reads each result from the saved level.

## 2026-12-27 (166) — More things that hide others

Step 7 of [ROADMAP.md](ROADMAP.md). See **Hidden objects** in [Distance-detail.md](Distance-detail.md).

- A closed mesh with many triangles hides what is behind it. When it loads, a job finds up to 6 boxes that are fully inside it (`solidBoxes`), so the test costs as little as for a house of boxes. The result stays in `Cache`.
- A hidden object throws no shadow of the sun when all of the way of that shadow is hidden too. This is also for whole squares of plants.
- Hills hide things for a camera beside the terrain, where one looks at them over its edge.
- **Fixed on the way:** a wall that was changing into its far picture, and so was drawn with gaps, could hide things.

**Verified.** RenderTests on four APIs, each against the same picture with the test off, and not one pixel is different: a wall of 19 200 triangles hides 37 of 180 balls and 19 shadows, and hills hide up to 113 things from 16 places beside the field. CoreTests: the boxes in a ball fill 52 percent of it and stay inside, and a ball with a hole has none.

**Limits.** Shadows of lamps are not left out. Those stay in their maps anyway while nothing moves. The time that this saves in a real level was not measured.

## 2026-12-27 (165) — The picture of a window on the floor

Step 6 of [ROADMAP.md](ROADMAP.md). The sun and lamps with shadows throw the picture on a Glass, and not only its color.

**Verified.** `redLight` in RenderTests on four APIs: a window that is half red and half blue lies on the wall in the same two halves as one sees from the side of the sun.

**Limits.** The picture is as fine as the shadow map: one point is about 1 to 3 cm near the camera, and coarser far away. A picture that is laid from three sides (triplanar) comes with the usual places of the mesh.

## 2026-12-27 (164) — Clouds with depth in mirrors

Step 5 of [ROADMAP.md](ROADMAP.md). Mirrors, monitors and the picture in water have the same clouds as the sky, and not the flat ones.

**Verified.** `cloudsInMirror` in RenderTests on four APIs: the sky in a mirror against the same sky without one, turned around. Of 11 317 pixels with clouds 278 are different, all at edges. With the flat clouds it was 9381.

**Limits.** Each mirror in the picture walks through the clouds once more. The graphics setting Clouds at Low gives the flat ones everywhere.

## 2026-12-27 (163) — No light through thin walls

Step 4 of [ROADMAP.md](ROADMAP.md). A dark room beside a bright one in the same RoomLight stays dark, also with a wall of 2 cm.

- Each point of the light knows how far a wall is on its six sides, up to the next point. Where a wall is between two points, a place takes the light only from the point on its own side. The bounces do the same.
- The reflections of a room are seen from its middle. A point that does not see the middle gives its own light in their place.
- This costs a pixel in a room three more reads of a texture.

**Verified.** `bounces` in RenderTests on four APIs: beside the wall 0 of 255 and on its bright side 219. Before, 79 came through. `rooms` in FeatureTests: every point behind the wall has no light.

**Limits.** The six ways go straight along the box. A wall that stands at an angle to the box can still let a little light through, and at the end of a wall the light can change in one line on the floor. Turn the room so that its walls go along the box.

## 2026-12-27 (162) — Faces on the graphics card

Step 3 of [ROADMAP.md](ROADMAP.md). A face that smiles does not cost the CPU time for each corner any more.

- The moves of all shapes are in one texture for each mesh, and each corner knows which of them are its own (`skin.sh`). This is for the picture, the shadows, the depth, and the ways of moving things for TAA and motion blur.
- The box around a face grows with its shapes, so nothing is left out at the edge of the picture.
- A mesh with more than 128 bones or shapes stays with the CPU.

| `face.glb`, i5-13400F | CPU before | CPU now |
|---|---|---|
| One pose of its 3 meshes | 161 to 280 µs | 1 to 8 µs |

**Verified.** `faces` in RenderTests on Direct3D 11 and 12, Vulkan and OpenGL: not one pixel is different from the face that the CPU made, and at amount 0 the face is as at rest.

**Limits.** Far away a face has fewer triangles, and those keep their shapes only at the corners that are left.

## 2026-12-27 (161) — What AQUA read stays for the next start

Step 2 of [ROADMAP.md](ROADMAP.md). See **The folder Cache** in [Textures.md](Textures.md).

- `kept` in `Runtime/src/pictures.cpp`: keeps what was made from a file, with the size and time of each file it came from and a sum over all of it. Another build of the program makes all again, so an old result can never stay after a change of the code.
- It holds models with their simpler shapes, skins, bones with clips, the names and places of pictures inside models, mean colors, and which files a level, prefab, material, model, effect or brain uses.
- An exported game does not write there, and reads its models as before.

| i5-13400F | Before | First start | After that |
|---|---|---|---|
| Models and pictures of `Forest.level` | 324 ms | 391 ms | 63 ms |
| Which files use `tree.glb`, 40 forests in a project | | 4582 ms | 15 ms |

**Verified.** `keptImports` in CoreTests: the same bytes from the store as from the file, for OBJ, GLB, glTF, a character with clips and a face with shapes. The second time each file had other bytes with the same size and time, so it was not read. Damaged and shortened files in the store, a changed model, a moved one, clips beside a character, and a level that uses another model.

**Limits.** A file that changes but keeps its size and its time to 100 ns is not seen. The first start takes a fifth longer.

## 2026-12-27 (160) — A window of our own

Step 1 of [ROADMAP.md](ROADMAP.md). AQUA, exported games and the games beside the engine do not use the example code of bgfx any more.

- `Runtime/host/window.cpp`: the window, keys, letters, mouse, controllers and files from Explorer. The first thread has the window and draws. The program runs on a thread of its own, as before.
- `Runtime/host/ui.cpp`: draws Dear ImGui with bgfx. CMake target `EngineHost`.
- Closing the window asks first now. Before, a window that was started without the hub closed at once, and the questions came after that in boxes of Windows without Cancel.
- The window waits at most 16 ms for a picture, so it still answers while a large project loads.
- **Gone:** the hidden keys of the example code, also in exported games: Ctrl+Q closed the game at once, and F1, F3, F6 to F10 changed the picture. Slipline has Ctrl+Q itself now, and Highland F7.

**Verified.** 47 editor scripts. New in `TestStudio`: closing without the hub with unsaved work, with Save, Do not save and Cancel. `TestWorld` of Highland on three APIs with a change of the API, and a picture of Slipline, Emberline and Firstlight.

**Limits.** Windows only, as sound and controllers are. Not tried with a real controller.

## 2026-12-27 (159) — Lessons inside AQUA

Step 15 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md), the last one. See **Learn AQUA** in [Studio.md](Studio.md).

- `Runtime/src/lesson.cpp`: reads a lesson, and says if a check holds in a scene. The six are in `Runtime/lessons`.
- `Studio/lessons.inl`: the window Learn, the light, and the project of the lessons. Command `lesson <1 to 6>`.
- `Studio/check.hpp`: the steps of `--clicks` are now a function that **Show me** uses too, slower and with a pointer.
- The guides about effects and packages are now in Help.

**Verified.** `lessons` in CoreTests. `Scripts/TestLessons.ps1`: all steps of the six lessons with the mouse, each check open before and done after; the game of the last one starts; the files of the user's project are the same; with unsaved work it stays open; the way from the hub, a lesson too early, and Begin again.

**The whole set, after steps 8 to 15.** All 15 engine tests pass, on four graphics APIs. Of the 47 editor scripts, 46 pass. `TestSpeech` failed once while others ran beside it, and passed 8 times alone. The cause is not known: for a moment another slider had the focus.

**Limits.** The words are only in English. **Show me** cannot click in windows of Windows, so it puts the exported game in the folder `Exports` of the project. Nobody who is new to AQUA has tried the lessons yet.

## 2026-12-27 (158) — Films from recorded play

Step 14 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). See **Film recorded play** in [Studio-developer.md](Studio-developer.md).

- `Sequence` can hold a recording, its speeds and a figure. Each camera can hold on to an object and can blur. The cameras work in cutscenes of games too.
- `Runtime/src/take.cpp`: the play between two steps, and the figure at the place of the player.
- Player: `--film <file>` with `--movie` and `--play`. Each picture is an exact time of the play. The sound is stretched with the speed. `--stills` writes pictures for tests.
- `Studio/filming.inl`: AQUA plays the recording once in the memory and keeps each step, so the preview shows any moment from any side.
- **Fixed:** all movies had red and blue swapped. A cut showed the blur of the jump between the cameras (`Lighting::cut`).

**Verified.** `films` in CoreTests. `Scripts/TestFilm.ps1`: a cut in picture 90, a box within 6 pixels of where the play has it at four times, movement between two steps at a quarter of the speed, a stop, 4 s of movie, 8 pictures that are the same in two runs, and a film made with the mouse. By hand: a person who walks, with cameras that follow and ride, and a tone of 110 Hz that is 28 Hz at a quarter of the speed.

**Limits.** One recording in a film. Particles go in steps, also in slow motion. The preview has no particles and no sound. Steps over 512 MB are not kept: then the preview begins later.

## 2026-12-27 (157) — Packages between projects

Step 13 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). See [Packages.md](Packages.md).

- `Runtime/src/package.cpp`: gather, make, read, compare, add and remove. The file has the seal of patches and mods. The project keeps the sum of each file that it took, so AQUA knows what was changed by hand.
- `Studio/packages.inl`: **Tools → Packages**, with the packages of the project, the shelf in `Packages/` of AQUA, and a page to make one. Command `package`.

**Verified.** `packages` in CoreTests: a prefab with a model, two pictures and scripts in an empty project while the first project is away; an update that changes one picture, keeps a changed one and follows a moved model; removal that leaves no file; two packages with the same files; damage, 14 bad places or programs, and a level that points outside. `Scripts/TestPackages.ps1`: the same with the mouse, without trust nothing goes in, and the exported game moves the door by its script.

**Limits.** The sum finds damage. It does not prove who made the package.

## 2026-12-27 (156) — Effects of many parts

Step 12 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). See [Effects.md](Effects.md).

- `Effect` in `Runtime/src/effect.cpp`: the file, curves with handles, limits and the six ready-made effects. `EffectPlayer` in `particles.cpp` plays it, with the `Emitter` of Particles.
- Component **Effect**, `world->effect("Boom", place)`, and pictures with frames in `vs_particles`.
- `Studio/effects.inl`: **Tools → Effect**, with the list, the curves, the colors and a picture with a time bar. Command `effect`.
- Repaired: a picture that cannot be read stopped the export since entry 152. Now AQUA warns and copies it as before. Pictures that the engine makes had no smaller sizes, so particles with them did not show.

**Verified.** `effects` in CoreTests: numbers of each kind at given times, exact values of curves, the same effect with the same seed, refusals and packing. `Runtime/tests/gpu.cpp`: frames of a picture on four APIs. The particles of HEAD and of now compared for 10 cases of the component Particles, 7,299 lines of exact numbers: all equal. `Scripts/TestEffects.ps1`: an effect made with the mouse, undo, one of the engine changed, and both in exported games.

**Limits.** Frames are not blended. The window plays no sound.

## 2026-12-26 (155) — Clips for characters made by hand

Step 11 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). See **Make a clip for a character** in [Studio-tools.md](Studio-tools.md).

- `PoseClip` in `Runtime/src/animation.cpp`: whole poses at some times, with a smooth way that does not go past a key. Saved in `<model>.clips` beside the model (now `CLIPS2`; older files load).
- `pullBone`: a hand or foot goes to a point and its limb bends; the hips move and the feet stay. `Rig::mirrored` finds the pairs by name, and else by place.
- `Studio/posing.inl`: **Tools → Clip maker**, with the bones in the 3D view. Command `pose`.

**Verified.** `clipsByHand` in CoreTests: the end of the arm within 1 cm of three points, feet that stay, mirror and back, equal poses that stand still, the same poses after saving, names, and copies of walk, wave and idle within 0.44, 0.83 and 0.28 cm with 18 of 25, 7 of 17 and 4 of 17 keys. `Scripts/TestClips.ps1`: with the mouse in AQUA, three keys, undo, mirror, a copy of the walk, and an exported game where Clip and StateGraph play the clip.

**Limits.** The faces of characters are not in these clips; use Shape or Lips. Tried with one figure only.

## 2026-12-26 (154) — Shapes made by hand

Step 10 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). See **Shape an object by hand** in [Studio-tools.md](Studio-tools.md).

- `Runtime/src/handshape.cpp`: a mesh of faces with any number of corners, and the tools: move, pull out, inset, bevel, cut ring, bridge, fill, join, remove. Each tool works on a copy, and the shape stays as it was if the result is not whole.
- Component **HandShape** keeps it as text. The parts with their own material are objects inside it. Pictures lie in meters.
- `Studio/shaping.inl`: corners, edges and faces with the mouse in the 3D view, with the same handles, snapping and undo as objects. Command `shape`.

**Verified.** `handShapes` in FeatureTests: each tool by corners, faces, closed and volume, and 2,000 random tools (at most 261 faces). A ball falls through a hole, and a crate rests at the right height. `Scripts/TestShapes.ps1`: a house with roof, room and second material made with the mouse, undone, saved, written as GLB, walked into in AQUA and in the exported game. All FeatureTests, TestVoxels, TestCreate, TestAssets.

**Limits.** At most 20,000 corners or faces. A dynamic body is the hull around the shape. Two parts that go through each other are not joined to one.

## 2026-12-26 (153) — Sound from all sides and through doors

Step 9 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). See [Sound.md](Sound.md).

- `Runtime/src/head.hpp`: time and shade between the ears for headphones, after Brown and Duda (1998), and one own reflection of the outer ear. The player chooses **Listen with** in Settings.
- `Runtime/src/soundways.cpp`: with **Muffle** in a level, a sound finds the open way around walls and through doors (A* on squares of 0.75 m), and comes from the last opening. A door on a hinge counts as a wall now.

**Verified.** `headphones` and `soundWays` in CoreTests: time within 2 % and level within 6 % of the formulas, 9 dB between front and behind and 14 dB between front and above in some part of the sound, no clicks around the head; through the door the left ear hears 5.8 times as much as the right, and with a closed door the sound is 3.8 times quieter; a 2D level; 32 sounds take 5 % of a core and at most 1.7 ms in a frame. TestExport, TestMixer, TestLevels and TestSpeech. The setting used with the keys in an exported game, and it is saved.

**Limits.** Not judged by ear. One search in 20 ms, so with many sounds behind walls each waits for its turn.

## 2026-12-26 (152) — Pictures that look after themselves

Step 8 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). AQUA makes the smaller sizes of each picture and compresses them, also with alpha and inside model files, and keeps them in `Cache` (at most 2 GB, cleans itself). Exports contain them. The pictures stay below a limit of memory: `Lighting::textureMemory`, command `texture_memory`. See [Textures.md](Textures.md).

- New: `Runtime/src/pictures.cpp`. The name of a file is the hash of its source, so equal pictures share one file and a changed picture gets a new one.
- **Texture quality** starts at High now.
- Mods may contain prepared pictures, but cannot replace those of the game.

**Verified.** `ownPictures` in DetailTests on three backends: 85 to 21 MB, mean difference 0.63 of 255 (with a normal map), second start 11 to 15 times faster, forty pictures at most 53 MB with a limit of 64 MB, damaged and missing files. TestExport, TestMods, TestDeveloper and TestAssets. An own picture of 2048 looked at in AQUA and in an exported game.

**Limits.** BC7 uses only its mode 6. The export is larger, as it also has the originals.

## 2026-12-26 (151) — Code from other projects

Asked by Olle: bring the best code of six repositories into AQUA, with the licences checked first. The licences, the plan, the files and what was left out are in [Borrowed-code.md](Borrowed-code.md).

- **Dear ImGui** 1.93.2 WIP (docking b8287e7) in place of 1.93.1 WIP.
- **Tangents** from MikkTSpace (zlib), as in Blender. A model of 2,901 corners, exported by Blender 5.1 with and without tangents: the mean difference is 0.2°, and one corner is more than 1° away. It has no area in the picture.
- That comparison found an old fault: shapes without tangents had green in a normal map pointing down, so bumps looked like dents when the light came from above or below. The texture maker, glTF, and the sides without UVs all use green as up. Fixed in `computeTangents` and in the ground of Voxels. Normal maps on boxes and other shapes therefore look different now.
- **Sharpness** (AMD CAS, MIT): the seventeenth graphics effect, off at the start. The noise that hides steps in a sky, and the film grain, come after it, so it does not make them stronger.
- **Clips by direction** (Lumix, MIT): a state can have clips for ahead, back, left and right, and mixes the three that are nearest to the way that the character goes. `look` of Avatar turns the character to where the player looks.
- **Calls in the crash report** (Lumix, MIT): the functions with file and line in AQUA, and the place in the module in an exported game, which has no names.
- **Outline of the selection** (Lumix, MIT), also behind other objects and around the pose of a character. **Developer → Overlays** turns it off.

**Verified.** All 15 parts of ctest, on four backends, with new tests: `sharpness` and `outline` in RenderTests, `directions` in CoreTests, mirrored UVs in FeatureTests. All 42 editor scripts: TestCharacter needed a change, because its picture at rest had the new line, and passes. TestRecovery asks for the calls, TestExport for the licence texts, and TestFeatures sets a direction with the mouse. The line, sharpness and the state graph were looked at in AQUA. A program without names wrote the place of each call.

**Cost.** Sharpness: about 0.1 to 0.4 ms at 1920 x 1080 (RTX 3050, Direct3D 11; the timer is not exact for so short a pass). Tangents take longer to compute: 200 ms in place of 30 ms for 200,000 triangles, once at loading, and only for models that come without them. One comparison in the `graph` test allows a difference of 1 now, because OpenGL rounds an object that is drawn alone in another way.

**Limits.** Terrain, decals, clothes and objects without a model get no outline. Clips by direction were tested with the walk and the wave of `walker.glb`, because there are no real clips for going sideways in the repository. No crash was made in an exported game itself.

## 2026-12-26 (150) — Clouds with depth

Step 7 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). The clouds of Weather have a bottom, sides and a top. Their edges shine at the sun, they are grey below, warm in the evening and dark at night, and the same clouds throw the shadows on the ground. New graphics setting **Clouds**: Off, Flat (as before), With depth (at the start), With depth, fine.

- After "The Real-time Volumetric Cloudscapes of Horizon Zero Dawn" (Schneider, 2015), own code: 32 steps through the layer and 3 to the sun from each place in a cloud, at half the size.
- Four neighbouring pixels take their steps at different heights, and the sky takes their mean. So no picture must be kept, and the same moment always gives the same picture.
- Cost at 1920 x 1080 on the RTX 3050, Direct3D 11, for the pass: 0.4 ms ahead over a forest, 1.34 ms when the whole picture is sky. Fine: 1.5 and 6.6 ms. A sky without clouds costs the same as before.

**Verified.** `clouds` and `deepClouds` in RenderTests on four backends. All 15 parts of ctest: `core` failed once in `rings`, a time limit on a busy computer, and passed alone. Editor scripts TestWeather, TestInterface, TestExport, TestDeveloper, TestWater and TestFeatures. Pictures at noon, in the evening, at night and in rain looked at.

**Limits.** Mirrors and monitors show the flat clouds. The smallest puffs throw no shadow. The pattern of all clouds repeats after 25 km. In the evening, faint lines can show on high sides.

## 2026-12-26 (149) — Ideas from six other projects

Read in their source: Dear ImGui 34e18a4, Flax 9967750, Lumix b449003, X-Ray 2a8e514, Spartan 78da9d7 and Overload 26efaa5. No code was copied: these are own implementations, and the licences of Flax, Spartan and X-Ray do not permit a copy here.

| What | Idea from |
| --- | --- |
| Inspector: marks for changed settings, reset, copy and paste of one, `-` where the selection differs | Flax `CustomEditors/CustomEditor.cs`, `GUI/PropertyNameLabel.cs`; ImGui `ImGuiItemFlags_MixedValue` |
| V drags a corner to a corner | Lumix `renderer/editor/scene_view.cpp`, Flax `Gizmo/TransformGizmoBase.cs` |
| Command line: suggestions while you type | X-Ray `xrEngine/XR_IOConsole.cpp` |
| Crash report tells what ran, down to the script | Spartan `error_handling/breadcrumbs.h` |
| Contact shadows | Spartan `screen_space_shadows/bend_sss.hlsl` |

- An edit in the Inspector with many objects selected changes only the setting that you touched.
- Contact shadows share the pass of ambient occlusion and its blur. In the forest of DetailTests at 2560 x 1440 (RTX 3050), the difference is less than the noise of the measurement: about 7.1 ms with and without.

**Found on the way, and corrected.** A call of `abort` and a fatal fault of the graphics driver left no crash report.

**Verified.** All 15 engine tests (contact shadows on Direct3D 11 and 12, Vulkan and OpenGL) and all 42 editor scripts, with the new `Scripts/TestFields.ps1` and a crash both ways in `TestRecovery.ps1`. TestCharacter, TestStudio and TestScripts reached their time limit while six scripts ran at the same time, and passed alone.

**Limits.** The marks are not on the settings of Scene, Lighting and Rendering. Contact shadows come only from the sun, and a thing outside the picture gives none.

## 2026-12-26 (148) — Water that answers

Step 6 of [ROADMAP-NEXT.md](ROADMAP-NEXT.md). What falls into a Water makes rings and drops, what swims and walks leaves waves, walls send them back, and floating things move with them. The values are `rings` and `splash`. At 0, the water is as before.

- `Ripples` is the wave equation on 192 x 192 cells of 25 cm around the player. The map repeats, as the one for tracks in snow, so nothing moves in it when the player walks.
- A thing that drifts with the current makes no waves: its speed counts against the water.
- A step costs 0.3 ms, and 3 ms once at the start.

**Found on the way, and corrected.** After a step while paused, AQUA drew the old light, weather and water.

**Verified.** Core tests `rings` and `waterAnswers`, the gpu test on Direct3D 11 and 12, Vulkan and OpenGL, and `Scripts/TestWater.ps1` in AQUA and in exported games.

**Limits.** Only one field for each water, around the first player: in split screen, the others see rings only near that player. River has none. The rings are not saved.

## 2026-12-26 (147) — A test suite of two thirds the size

| | Before | After |
| --- | ---: | ---: |
| Test code, lines | 17,151 | 14,256 |
| Test code, bytes | 1,068,496 | 869,841 |
| Fixtures and test data, bytes | 444,859 | 162,977 |
| All, bytes | 1,513,355 | 1,032,818 |
| Lines of the engine that the tests run | 93.24 % | 93.27 % |

- `Runtime/tests/check.hpp` has what the test programs share (checks, small objects and levels, steps, the list of tests), and `window.hpp` what those with pictures share. A test program runs only the tests that its arguments name. CoreTests is 83 tests with names now, and not one function.
- `Scripts/Testing.ps1` has what the editor scripts share: a home for AQUA, starting and waiting, projects and levels in short form, checks of files and pictures. TestDirector is a part of TestCampaign, and Picture.ps1 of Testing.ps1.
- Smaller files with the same cases: the chime is 0.5 s long, the FBX worm has 3 bones, and the course for TestCampaign has 29 objects and not 657.
- Each editor script has one folder with its own name in `build/studio-checks`, and empties it at the start. Before, each run left a new folder: 858 of them had taken about 300 GB.
- CMake gives each test its own folder, because they run at the same time and some write files with the same name.

**Found on the way, and corrected.** A level with dug ground could not be loaded (a limit of 1,000 letters for the text of a component). The Inspector showed no live values while a game plays. DetailTests wrote past the end of a list, and used Direct3D 11 when asked for 12. TestColliders never checked the missing model of a plant.

**Verified.** All 15 engine tests, three times at the same time as each other, and all 40 editor scripts. Every check that went was compared with what took its place, and about 100 values were broken on purpose to see the tests fail. Coverage with `Microsoft.CodeCoverage.Console`.

**Open.** An impulse on a body in the step before it falls asleep is lost. No test reads damaged sound data in an OGG file: all 59 damaged ones already fail in their header.

## 2026-12-26 (146) — The 15 steps of ROADMAP-15: projects that hold together, larger scenes, FBX, own surfaces and tools, mods

The roadmap with its evidence and checks is [ROADMAP-15.md](ROADMAP-15.md). Numbers are from an i5-13400F with an RTX 3050 OEM.

1. **Links that survive a new name.** Each object has an id. A new name goes into every field, script field and file that names the object.
2. **Compare and join levels**, field by field: `merge.hpp`, the window **Compare scenes**, `AQUA.exe --merge` and a button that teaches Git to use it.
3. **One command** checks, plays and exports a project: `AQUA.exe --build`, with a text or JUnit report and an exit code. The window **Check the project** shows the same.
4. **Up to 1,024 lamps** in a picture and 64 for each part of it. 300 lamps over one floor all light it on four APIs, for less than 0.9 ms of the processor. Canopy with few lamps is within 0.5 % of before.
5. **Drawn size** (Quality, Balanced, Fast, Hold the frame rate). At 67 % the picture is 3 times nearer to the full one than a stretched picture. Canopy at 1440p goes from 123 to 188 FPS with Balanced.
6. **Particles on the graphics card** (`card` in Particles), up to 100,000, for about 0.13 ms. New for all particles: `wind`, `wind_turn` and `swirl`.
7. **Land of 2,048 x 2,048 cells**: loads in 0.1 s, a stroke of the brush takes 1 ms, and an exported 4 km land takes 1.23 ms of the graphics card at 1080p.
8. **FBX**, binary 7.1 to 7.7, with an own reader. Files from Blender 5.1 match the same scene as GLB within 0.004 mm, also in moving clips. Of 400 damaged files, none stops the program.
9. **Own surfaces**: a graph of boxes that makes a shader (`shading.hpp`, **Tools > Surface**), and SurfaceNumberComponent to change it while playing.
10. **Own tools**: each file in `GameScripts/Tools` is a window in AQUA (`tool.hpp`). Two examples.
11. **Music in layers and a mixer**: Music, MusicLayer and SoundBus. After 10 minutes, three layers have not one wrong sample. Games have a volume for music, effects and voices.
12. **Look back** at the last part of play, with the values of scripts. A step costs 0.067 ms to keep.
13. **Timeline** of all threads and a list of memory (**Developer**). A scope costs 45 ns.
14. **Menus that speak** in exported games, F2, with the voice of Windows.
15. **Patches and mods**: `addon.hpp`, **Export a patch**, **Export a mod** and the page **Mods** in the game. In the test, one new picture and one new level are 226 KB for a game of 3,155 KB, and the patched files are the same to the last byte as a new export.

**Verified.** All 15 engine tests, and the editor scripts, with new ones: TestProject, TestSurface, TestTools, TestMixer, TestLook, TestTimeline, TestSpeech and TestMods. TestStudio opens Highland with Ctrl+K now, because the menu **Tools** became longer than a small window at 125 % (it scrolls).

**Limits.** Older versions of AQUA cannot open levels that use the new parts. A patch cannot change the program. The check sum of patches and mods finds damage, not a forger. FBX has no face shapes, lights or cameras.

**Not checked.** FBX files from Mixamo (they need a login), the sound of music and voice by ear, menus with a person who uses a screen reader, **Hold the frame rate** in a real game (only with made-up times), and mods between two computers that play together.

## 2026-12-26 (145) — Fifteen big steps from research: play over a network, area lights, Scatter, movies and light that bounces outdoors

Compared with Godot 4.6 and 4.7, Unity 6.3 and 6.4, Unreal Engine 5.7 and 5.8, and the game accessibility guidelines. The list is in [ROADMAP.md](ROADMAP.md).

1. **Network link, play together, smooth moves, Host and Join** (steps 1 to 4): `engine/match.hpp`. Each computer calculates the whole game with the same steps, and only the keys go over UDP. A part that gets lost is sent again. Exported games have **Play together** in the menu, and AQUA has **Play in two windows**. See [Export.md](Export.md).
2. **Area lights** (5): Lamp of the kind Area, a bright rectangle.
3. **Lamps through glass** (6) color their light, as the sun did already.
4. **Scatter** (7): copies of objects by rules, on any ground. See [Components.md](Components.md).
5. **Cameras** (8) go over into each other (`blend`) and follow an object or the player.
6. **Movies** (9): MP4 files with sound, of a scene, a recorded play or a cutscene. It uses the encoder of Windows, so there is no new library.
7. **Help for players** (10): **Settings > Easier to see and play**, with the size of subtitles, how dark it is behind them, and one press in place of holding a key.
8. **Fields of scripts** (11) can be a color, an object of the level, or words. LookAtComponent uses one: `target`.
9. **Save as GLB** (12) has characters with their bones, shapes and clips.
10. **Recorded play** (13) has clicks in menus, and regions.
11. **Large levels** (14): what nobody sees is found on all processor cores, shadows look only at what is not in a batch, and AQUA keeps no new copy of the scene while there is no input.
12. **Light that bounces outdoors** (15): `outdoors` on RoomLight. The box goes along with the camera, in steps.

- Measured in AQUA with a hidden window, Direct3D 11, i5-13400F and RTX 3050 OEM, 30,000 objects: 17.7 ms a frame before, 11.8 ms after. In play 17.5 and 11.9 ms. Shadow cascades 1.2 to 0.07 ms, the copy of the scene 3.2 to 0.07 ms, collecting draws 6.6 to 5.0 ms.
- Network test on one computer, with 10 % of the packets lost and 30 ms of delay: both games have the same places in all steps that both wrote down (119 of 119).
- Slower: the first start of each new program on OpenGL takes about 3 s longer (8.6 and 12.3 s, two runs each), because the driver compiles larger shaders. Later starts take 0.8 s. The other APIs do not have this.
- Canopy at 1920 x 1080, Direct3D 11, the build of 02:54 (before entry 144) against this one, medians of three runs in turns: Grove 230 and 229 FPS, Woodland 208 and 208, Canopy 186 and 184, Full mesh 135 and 135. One of the new runs was 6 % slower, the two others were equal. So the new lights cost nothing where they are not used.
- Outdoor light in the forest, box 90 x 30 x 90 m, spacing 4: 0.4 s in the background for each step of the camera. The old light stays until then, and the picture waits 0.1 ms.
- Checks: 14 of 14 CTest cases, TestStudio, TestExport, TestDeveloper, TestLevels, TestRegions, TestInterface, TestCreate, TestPhysics, TestFeatures (24 levels on three APIs), and the new TestMatch and TestMovie. Seen in AQUA and in a game: a street with and without outdoor light, an area lamp, a red pane, Scatter, the object field, the menu and **Easier to see and play**.
- Limits: IPv4 only, and across the internet the first computer must open UDP port 27045. There is no password. Regions load around the first player only. An Area lamp has shadows inside 140 degrees. Lamps through glass use the color of the material without its picture. A Scatter with another name leaves its old copies with bodies. Clips of a StateGraph are not in a GLB. A new name of an object does not change the fields of scripts that name it. Outdoors, light can come through walls that are thinner than the spacing.
- Not checked: two real computers, and controllers in a network game.
- Own scripts must be built again, because engine headers changed. Levels with new fields of words do not open in older builds.

## 2026-12-26 (144) — Fifteen big steps: four players, overtaking, ropes around corners, hollow pots and time that brings things back

1. **Three and four players:** more objects with SecondPlayer. The picture is in quarters.
2. **2D for all players:** `everyone` on Camera2D zooms out until all are in the picture.
3. **Overtaking:** a Driver passes a slower one when the road ahead is straight and free (`overtake`).
4. **Crossings:** where two ways cross, the first to come goes first. Bridges do not count.
5. **Buildings with a corner:** the plan is an L (`corner_x`, `corner_z`), with floors, stairs and roof.
6. **Particles in the shadow** of the sun.
7. **Longer trails:** 8 to 48 points, by how long the tail is.
8. **Glass behind glass:** up to four panes deep, each with its own copy of the picture.
9. **Ropes around corners:** `bend` on **Around corners**. The rope is a pulley between its outer corners, so its length stays the same.
10. **Hollow pots:** `hollow` on Shatter. The pieces are parts of the wall, in the picture and in the physics.
11. **Rewind for things that were made or removed.** What `discard` takes stays hidden for as long as time can go back.
12. **Many recorded plays at once,** each in an AQUA of its own without a window. AQUA goes on meanwhile.
13. **GLB with lamps and cameras.**
14. **Lamps and cameras on animated bones** of an imported file go along with them.
15. **32,768 objects** at once. It was 8,192.

- Measured in AQUA with a hidden window, Direct3D 11, i5-13400F and RTX 3050 OEM: 18 ms a frame with 30,000 objects (1,000 of them move), and 5 ms with 8,000. 5,000 particles with trails take 1.2 ms on the CPU.
- Found and fixed: Rewind knew components by their place in the list. After a copy was gone, that place was of another component, which got the wrong values. A key for a later player worked for one step only. The distance of glass was that of its middle, so a large pane near the camera could count as far.
- Regions already had stand-ins, and text input already existed (Entry). The roadmap said that they were open.
- Checks: 14 of 14 CTest cases, `TestStudio`, `TestExport`, `TestDeveloper`, `TestLevels`, `TestRegions`, `TestInterface`, `TestCreate`, `TestPhysics` and `TestFeatures`. Slipline builds. The rope, the pot, the glass, the smoke, the L buildings and four players were looked at in AQUA.
- Limits: a rope sees only corners that stand still, and loses its Spring there. More than 8,192 bodies that move and touch each other at once can miss contacts. Older builds cannot open a level with more than 8,192 objects. A copy that Rewind hid stays in the level, so a Brain that makes copies after each rewind fills it slowly.
- Not checked: real controllers for the third and the fourth player, and Rewind together with regions.

## 2026-12-26 (143) — Benchmark: the entries 134 to 142 cost nothing where they are not used

Canopy (its level has none of the new values), commit 03999cd against ff3f8e4, Direct3D 11, i5-13400F and RTX 3050 OEM. Three runs each, in turns. Each number is the median of the average FPS.

| Scene | 1280 x 720 before | after | 1920 x 1080 before | after | 2560 x 1421 before | after |
|---|---|---|---|---|---|---|
| Grove, 390 trees | 372 | 377 | 222 | 226 | 150 | 150 |
| Woodland, 5,000 trees | 350 | 352 | 201 | 202 | 130 | 131 |
| Canopy, 10,000 trees | 318 | 318 | 179 | 179 | 113 | 116 |
| Full mesh, 390 trees | 155 | 155 | 129 | 131 | 110 | 111 |

- 2560 x 1440 was asked for, but Windows made the window 1421 high, because its title bar must fit on the screen.
- The differences are at most 3 %. Runs of the same build differ by up to 6 %. The triangles are the same.
- The graphics card is the limit in all four scenes, so the savings on the CPU from entry 134 do not show here.

## 2026-12-26 (142) — A stream through the forest

- `Forest.level` has a stream 11 m behind the campfire, from one side of the terrain to the other. Its way was searched between the trees: 185 of the 10,000 trees moved to the bank, 15 of them among the first 390. Eight stones from far away stand in it.
- The terrain now has 256 x 256 cells of 2 m, not 32 x 32 of 16 m, so that it can have a bed. Earth and gravel are painted along it, with **Meet by height** at 0.5. The file is 0.9 MB, not 0.4 MB. 37 patches of grass moved away, because they do not bend with the ground.
- Three **Water** objects lie one after the other, each with a flow map from **Flow around things** (`forest-stream*.png`). The middle one is 64 m long, so its map is finer. Draw the maps again after you move a stone in the water.
- i5-13400F and RTX 3050 OEM, Direct3D 11, 1280 x 720, three runs each, against entry 141: about 0.15 ms more on the graphics card with 390 trees (2.16 to 2.30 ms) and with 10,000 trees (3.15 to 3.29 ms), and about 0.1 ms more to submit. The runs without the stream differed by up to 0.13 ms.
- Correction: the entries 136, 137, 138 and 141 said 10,000 trees, but those numbers are from 390 trees. The texts are changed.
- The test of the forest now knows water: the wireframe view shows it as a box, and hiding impostors needs no pass of its own next to water.
- Checks: 14 of 14 CTest cases, TestLaunch, TestDeveloper and TestColliders.

## 2026-12-26 (141) — The forest uses the new values

- `Forest.level`: Many shades and Dark roots on trees, branches and grass, Moss on the 165 stones, no visible repeats in the ground, and a campfire whose sparks pull a tail. See [Forest.md](Forest.md).
- Not used there, because nothing fits: Cut out (the leaves are meshes), Meet by height (only one ground layer is painted) and flow maps (there is no water).
- 390 trees, i5-13400F and RTX 3050 OEM, Direct3D 11, 1280 x 720, three runs each: 2.08 to 2.10 ms on the graphics card, and 0.58 to 0.64 ms to submit. This test does not draw the flames or the light of the campfire.
- The test of the forest counted each component as wind. It now looks at the objects that sway, and all others must stand still.
- Checks: 14 of 14 CTest cases, TestLaunch, TestDeveloper and TestColliders. Only the level and a test changed, so the other scripts did not run again.

## 2026-12-26 (140) — Trails behind particles

- **Particles** has a new value `trail`: the seconds of a tail that stays where the particle was. It bends, gets thinner and fades to nothing. 0 at the start: as before.
- Each particle keeps up to 9 points of its way (`been` in `Emitter`). `Particles::Piece` is the part between two of them. Two pieces share the corners where they meet, so there is no gap and no bright seam.
- The pieces go through the shader of the particles, in the same draw. `glow` now comes with each particle and not with each draw: before, light and smoke behind each other made a draw for each change. A test scene with three emitters needs 6 draws and not 462.
- 5,000 particles with a trail on the i5-13400F: 0.05 ms a step (0.03 ms without), and 1.0 ms for each picture to make 40,000 pieces. A picture shows at most 16,384 particles and pieces, the nearest ones.
- Not there: a picture along the tail, and a tail that outlives its particle. The script TrailRendererComponent still draws dots.
- Checks: 14 of 14 CTest cases (new ones for the points of a trail, a corner in the picture, and light and smoke in one draw, on four graphics APIs), TestStudio, Developer, Export, Levels, Interface, Create, Features and Slipline.

## 2026-12-26 (139) — Water with a current, and flow maps

- **Water** has two new values: `flow`, the meters per second of a current, and `turn`, where it goes. It takes along what floats in it, and the player. 0 at the start: then the picture is as before.
- A PNG on the component is a flow map: red goes along the x of the object, green along its z, and 128 is still.
- **Flow around things** in the Inspector (command `flow_around`) draws one of 128 x 128 (`flowAround` in `surface.cpp`): the slope of a potential that is even (Laplace, by over-relaxation, 0.36 s). Terrain and all shown meshes that do not move and cross the surface are in the way. A harbour is still. When land is all around, it says so. Each click makes a new picture in `Pictures`.
- The ripples go along with the current, and lines of foam show it (`streaks` in `lit.sh`). They follow `foam`.
- Not in the way: plants of a terrain, and roads, rows and buildings from components. The large waves do not follow the current. No whirls behind stones.
- One stream with six stones, i5-13400F and RTX 3050 OEM, Direct3D 11, three runs each: about 0.10 ms more on the graphics card with a current (0.81 to 0.91 ms, one slower run left out).
- Checks: 14 of 14 CTest cases (new ones for the map, a floating box, turned water, a harbour, and the picture), TestStudio, Developer, Export, Levels, Interface, Create, Features and Slipline.

## 2026-12-26 (138) — Ground textures without visible repeats

- A switch for each terrain layer hides that its texture repeats (`Terrain::Layer::vary`, off at the start, command `vary`). Patches of the texture are each moved by another amount (`layer` in `lit.sh`). After the idea in "Texture repetition" by Inigo Quilez, own code.
- Without the preference of that method for the brighter patch: it made a test picture 5% lighter. Now the difference is below 1%.
- For grass, earth and sand. Bricks and stones with clear edges get blurry where two patches join.
- The level file has a new section `VARIED`, only when a layer uses it.
- Forest at 390 trees, i5-13400F and RTX 3050 OEM, Direct3D 11, three runs each: 2.07 to 2.08 ms on the graphics card without, 2.09 to 2.10 ms with it on the grass (and **Meet by height** at 0.5).
- The picture files of the GPU tests of 136 and 137 now have the graphics API in their name, as these tests run at the same time.
- Checks: 14 of 14 CTest cases, TestStudio, Developer, Export, Levels, Interface, Create, Features and Slipline.

## 2026-12-26 (137) — Ground layers meet by height

- **Meet by height**, a slider under **Layers** in the Terrain window (`Terrain::blend`, 0 to 1, 0 at the start, command `meet`). Where two layers meet, the high parts of a texture stick out of the other layer: grass between stones in place of a fade.
- The height is the alpha of the texture. Without alpha it is the brightness beside the mean of the picture. A layer without a texture is flat.
- The share of a layer is multiplied by 2 to the power of 12 x blend x height (`ground` in `lit.sh`). So a layer never shows where it is not painted, and 0 gives the picture from before.
- The level file has a new section `BLENDS`, only when a terrain uses it.
- Forest at 390 trees, i5-13400F and RTX 3050 OEM, Direct3D 11, three runs each: 2.07 ms on the graphics card at 0, 2.08 ms at 0.5.
- Checks: 14 of 14 CTest cases (new ones for both kinds of height, a layer alone, and the level file), TestStudio, Developer, Export, Levels, Interface, Create, Features and Slipline.

## 2026-12-26 (136) — Pictures with holes (alpha masking)

- **Cut out**, a new value under **Surface effects**: nothing is there where the color picture is more see-through than this. 0 is off, and 0.5 is usual. For leaves, ferns, fences and nets.
- The same pixels are left out of the view, the depth, the shadows of the sun and of lamps, the cover for rain, motion blur and the pictures for far away (`cut.sh`). It works for objects, plants, grass, cloth and characters. Things without holes keep their shaders.
- The back of a leaf gets light as a front does. Far away, the smaller mipmaps count as less see-through, so that thin things stay.
- **Sheet**, a new shape: one flat layer. A **Square** has a back with the picture the other way around, which shows through the holes.
- glTF: `alphaMode` MASK is read and written. BLEND is still solid: set **Cut out** by hand.
- Not with **From three sides**. A click, a bullet and a body still hit the whole shape. `MakeTextureSizes.py` still refuses such pictures.
- Forest at 390 trees, i5-13400F and RTX 3050 OEM, Direct3D 11: 2.07 ms on the graphics card without holes, and 2.25 ms with the value on for each tree, branch and stone. Not compared with a build from before this change.
- Checks: 14 of 14 CTest cases (new ones for the view, both kinds of shadow, the back, the picture for far away, the change to it, characters and glTF), TestStudio, Developer, Export, Levels, Interface, Create, Features and Slipline.

## 2026-12-26 (135) — Shades of green, dark roots and moss

Three new values under **Surface effects** of a material. All are 0 at the start, so existing levels look the same.

- **Many shades:** each plant leans to yellow or to blue, and so do patches of about 40 m. In grass each blade has its own shade. The place decides, in the vertex shader (`plants.sh`).
- **Dark roots:** meters from the foot that are darker. Plants of a terrain also darken the ground under them, and so does grass that stands on a terrain as an object. The shade is in the fourth channel of the layer texture: the fourth layer is what the other three leave.
- **Moss:** on what faces up and in corners, in patches. Not on terrain.
- Not on characters with bones: Many shades and Dark roots. Dark roots does not show on an impostor. The shade of the ground is as fine as the cells of the terrain (16 m in the forest).
- Forest at 10,000 trees with all three, i5-13400F and RTX 3050 OEM, Direct3D 11: at most 0.09 ms more on the graphics card and about 0.04 ms more to submit.
- Checks: 14 of 14 CTest cases (new ones for roots, the ground under plants and grass, and a terrain that changes size), TestStudio, Developer, Export, Levels, Interface, Features and Slipline.

## 2026-12-26 (134) — Less CPU time for many objects, plants and bodies

- **Collect draws:** a `Look` compares the numbers of a material before its texture names. Parts of plants that look the same share one material, so that most comparisons are of an address.
- **Physics** uses up to 7 worker threads, one less than the processor has. It was always 3.

Measured with the last commit and this one, i5-13400F, RTX 3050 OEM, Direct3D 11, 1280 x 720, median: collecting 8,192 objects 3.3 to 2.8 ms, with 400 materials 5.3 to 3.8 ms, the forest 1.34 to 1.05 ms. The forest waits for the graphics card, so its frame is not faster. A step with 2,000 boxes 6.8 to 5.3 ms, with 500 boxes the same. 1, 3 and 7 threads put 2,000 boxes in exactly the same places after 300 steps.

Tried and left out: AVX2 (nothing for drawing, some 10 % for physics, and older processors cannot start the game), Jolt without its profiler (no clear difference), and lists that are used again (the forest was 15 % slower). `occlusion.cpp` already fills only between the edges of a triangle, and takes under 0.02 ms in these scenes.

Verified: 14 of 14 CTest cases, TestStudio, TestDeveloper, TestExport, TestLevels, TestFeatures and TestSlipline.

## 2026-12-25 (133) — Sky, god rays and lamps with levels, surface effects, Direct3D 12 and no frame limit in Slipline

- **Graphics settings:** three more, so fifteen. **Procedural sky** scatters the light of the sun in the air (Rayleigh and Henyey-Greenstein) and has clouds. **God rays** takes 8, 32 or 64 steps. **Point lights** sets how many lamps there are, their shadows and the size of those.
- **Surface effects** (`materialValues`, a table for the Inspector, files and checks): shine, clearcoat, sheen, anisotropy, thin film, parallax depth, fine detail, triplanar and MatCap. The usual values draw what they drew before. GLB files take the first five in and out. Files keep only the values that differ, as names (MATERIAL3 and SURFACES, both newer than the last commit, changed for this).
- **Dithering:** the tone mapping adds less than one step of color, so that a sky has no bands.
- **Direct3D 12** draws the same as the others, and gets its own GPU test. Players select a graphics API in AQUA, in **Settings > Graphics** of a game and in Slipline, for the next start. If the computer does not have it, bgfx uses another one that works.
- **Slipline:** lamp posts at dusk and dawn, clouds, mist on the sea, lacquer on the car, and no wait for the screen (asked by Olle). The race stays at 120 steps each second.
- **Two faults found in pictures:** uneven colors had a square on Vulkan, because the noise used `sin` with large numbers, which each driver rounds in its own way. It now uses the hash of the clouds. Clouds made straight streaks, so each size of noise is turned.

Not made: deferred or clustered rendering (sixteen lamps for each object is enough so far), tessellation and bindless textures (the engine does not use them, and parallax depth covers small shapes), and another shader compiler (bgfx and shaderc make DXBC, SPIR-V and GLSL already).

Verified: 14 of 14 CTest cases, with each material value and each level on Direct3D 11, Direct3D 12, Vulkan and OpenGL. TestStudio, TestDeveloper, TestInterface, TestLaunch, TestExport, TestLevels, TestFeatures (24 levels) and TestSlipline pass. AQUA and an exported game start on Direct3D 12. GPU time at 1920 x 1080, RTX 3050 OEM, Quarry Run, Direct3D 11: Off 1.0 ms, Low 2.1, Medium 2.9, High 5.0. Medium on Direct3D 12 and Vulkan 3.5, on OpenGL 4.9.

After a review: shine 0 also has no reflection at flat angles (the new GPU check fails without it), GLB files keep lacquer, velvet, brushed, rainbow and shine in both directions (tested), and the arrows reach the graphics API in the menu of Slipline.

Limits: god rays from Low to High differ little in Slipline, only at their edges. The new surface effects were checked in the GPU test, and only lacquer was looked at in a game. Triplanar and Uneven stay in the world, so they are for things that stand still.

## 2026-12-25 (132) — Twelve graphics settings with levels

`Lighting::graphics(GraphicsSettings)` sets the level of each effect, 0 to 3. `graphicsOptions` has the names, the levels and a help text, so each menu is a loop. The values at the start give the picture as it was: caustics and rim light are off, reflections and soft shadows are Low.

- **Procedural noise:** uneven color on terrain and on materials with **Uneven**. Medium also changes how smooth they are, High also adds small bumps.
- **Normal maps, roughness maps:** none, a coarser size, normal, or sharper far away. High also calms glitter of bumpy surfaces.
- **Ambient occlusion:** 6, 12 or 20 looks. High is full size.
- **Soft shadows:** a hard edge, 3 x 3, a disc, or softer with the distance to what makes the shadow.
- **Subsurface scattering:** for materials with **Light inside**.
- **Water reflections:** the sky, what is in the picture, or a mirrored picture of the scene at half or full size (`Camera::above` cuts off what is under water).
- **Water caustics, rim light, volumetric fog, bloom:** more detail with each level.
- **Tone mapping:** none, Reinhard, the curve that we had, or Stephen Hill's fit of ACES (MIT, from BakingLab).

Materials got `uneven` and `scatter`. Files change only when a material uses them (MATERIAL3, and a section SURFACES in levels).

The levels are in **Settings > Graphics** of each game, in **Performance > Graphics levels** of AQUA (also commands, such as `graphics_bloom 3`) and in Slipline. Slipline also got real water with sand under it, maps for road, dirt, ice and rock, thin fog, and an FPS counter.

Verified: the GPU test draws all 48 levels on Direct3D 11, Vulkan and OpenGL. Each level changes the picture, only the mirror shows what is above the view, and the start values are equal to no settings. 13 of 13 CTest cases, TestStudio, TestDeveloper, TestInterface, TestLaunch, TestExport, TestLevels (clicks Bloom to High and reads the file), TestFeatures and TestSlipline pass. In Slipline all 48 levels were captured and compared. GPU time of a picture at 1920 x 1080, RTX 3050 OEM, Quarry Run: Off 0.9 ms, Low 1.3, Medium 1.8, High 2.9.

Limits: only the largest flat Water has the mirror and caustics. In Slipline the levels of volumetric fog above Low differ little, because its fog is thin.

## 2026-12-25 (131) — Fifteen big steps: two players, rules without code, mirrors, OGG, rooms from numbers and recorded play

1. **SecondPlayer:** two people at one screen, side by side or one above the other, with a controller or the arrow keys.
2. **Monitor:** a mirror, or a screen with what a camera sees.
3. **OGG:** our own Vorbis decoder, written from the public specification. Windows is not needed for it.
4. **SoundGroup:** many sounds get quieter or duller together.
5. **Rules:** what happens in a level, without code: when something becomes true, things happen. The Brain window edits them.
6. **Driver:** cars follow a Road by themselves, brake for bends and stop behind others.
7. **Rewind takes everything back:** doors, switches, brains, health and kept numbers, not only bodies.
8. **A brain in another brain,** and saved games keep the notes of characters and what a rule did already.
9. **Buildings:** round towers with a cone or a flat roof, and railings beside the stairs and on the roof.
10. **Clips between characters with other bone names:** it finds hips, spine, arms and legs by what the names mean.
11. **Colored shadows:** the sun through red glass is red on the floor.
12. **Rooms:** a dungeon from numbers. One can reach each room.
13. **Buttons to begin again, for a new game or to quit, and a loading screen** that the creator draws.
14. **The makers remember their sliders:** open a sound or a texture again, change it and save it over the old one.
15. **Recorded play:** AQUA plays a scene again with the same keys after a change, and says what is different.

- Step 9 was to be linked prefabs in prefabs. They were linked already, and only the roadmap said otherwise.
- Examples: the levels **Rules** and **Together** in `Projects/Examples`.
- Found and fixed while testing: the check of recorded play took steps of 1/60 s, and AQUA takes 1/120 s, which only the test with the mouse showed. A loading screen covered the scene while one edits. A second player with the shape Bean stood in the floor. Rules could not ask how near the player is to an object with a name. A thing that kept the channel of Rewind on could never let go. Rules could not move walls that have no component. A camera with a shape of its own saw its own inside. One more line in the Tools menu pushed the last ones off the screen at 125 %, so Recorded play is in the Developer menu.
- Checks: all 13 engine tests (new in core, features and gpu for each step), `TestStudio`, `TestTabs`, `TestLaunch`, `TestDeveloper`, `TestLevels`, `TestEdits`, `TestBrains`, `TestAssets`, `TestInterface`, `TestRecovery`, `TestCreate` (new: a made sound and texture open again, play is recorded, and a wall in the way is noticed), and `TestFeatures` with 24 levels on three graphics APIs. Looked at in AQUA: both new levels, the mirror, the screen, split screen, the Rules in the Brain window and Recorded play.
- Not checked: a real controller for the second player, OGG files from many programs, and how the loading screen looks in a large exported game.
- Not done: more than two players, colored light of lamps through glass, clicks in menus in recorded play, and buildings with a corner in their plan.

## 2026-12-25 (130) — Fifteen big steps for the AI of characters: senses, memory, trees of choices, teamwork and a Brain window

1. **Team:** characters have foes of any team, not only the player. The player can change sides.
2. **Senses:** sees with an angle, hears noises, feels hits. It takes time to be sure, and remembers where a foe was.
3. **Friends tell each other** what they see.
4. **Brain:** a tree of choices in a `.brain` file, with 26 parts. What is on top interrupts what is below.
5. **Notes and conditions:** 13 things that an If can ask.
6. **Best score:** chooses by distance, health, time since the last one, notes or chance.
7. **Movement:** go, patrol, wander, flee, search and look.
8. **Attack:** hits or shoots, never through a friend, and only so many at once.
9. **Go around the foe:** those that wait spread out on all sides.
10. **Take cover:** finds places by itself. Two never take the same one.
11. **Zone:** parts of the walking map that cost more, such as mud.
12. **Spot:** places to use, one person at a time.
13. **Brain window,** in **Tools:** it lays the tree out by itself. While the game plays, it shows what runs and what the character knows.
14. **What characters see and know** in the 3D view.
15. **Six ready-made brains,** and characters with one in the menu of the hierarchy. Far characters think four times less often.

- Example: the level **Minds** in `Projects/Examples`.
- Our own code. The names of the choices follow what is usual for behavior trees.
- Found and fixed while testing: in a preset, those that waited for their turn never came near. A character that went to an object with a body never arrived. The player was always of team 1.
- Measured: 100 soldiers in one fight take 2.6 ms a step in the features test, with the map of the floor included.
- Checks: all 13 engine tests (new: the brain file, senses, friends, scores, turns, cover, shots, flight, spots, zones, a 2D level and each ready brain), `TestBrains` (new), `TestStudio`, `TestDeveloper`, `TestEdits`, `TestTabs`, `TestCreate`, `TestAssets`, `TestLevels`, `TestInterface`, `TestRecovery`, `TestLaunch`, and `TestFeatures` with the new level on three graphics APIs. `TestStudio` once took too long on OpenGL while other tests ran beside it, and passed alone.
- Not checked: brains in a 2D game from the side, with imported characters and their clips, and with 100 characters in AQUA itself.
- Not done: a brain inside another one, and saved notes. A character that comes back with a Region knows its home, but has forgotten its foes and notes. EnemyAIComponent and the scripts like it stay as they were, and see only the player.

## 2026-12-25 (129) — Fifteen big steps for the interface: themes, own keys, workspaces, history, help and game screens

- **Themes and accents,** in the Editor settings: Night, Black, Grey and Light, and eight accents. All colors go through `rgb`.
- **Notices:** new messages show over the 3D view. Before, they were only in the status bar.
- **Shortcut keys:** a list of all, and each can change. New keys: Ctrl+R rename, Ctrl+A all, H hide, Shift+H show only the selection, Ctrl+H history, F1 help, F5 play.
- **Workspaces,** in the new menu **Window:** six ready ones, and own ones with a name.
- **History:** the list of undo steps with what each one did.
- **Hierarchy:** rename in the list, the arrow keys, open and close all groups, show only the selection, and an object that is selected elsewhere comes into view.
- **Content:** the path with a button for each folder, favorite folders, kinds of files, and the size of the pictures.
- **Console:** search, the number of messages, warnings and errors, the same message only once, copy and clear. The page Issues is gone: the numbers do this.
- **Find a setting** in the Inspector. **Find anything** (Ctrl+K): also objects, files, components and the guides. The last commands come first.
- **3D view:** a cube of directions, a box that selects, and a menu on the right button.
- **Help** (F1): the guides of `Docs` in AQUA, with search and links. A component's menu goes to its place.
- **Game screens:** main menu, pause, settings, health and score, and the end.
- **Screens in the engine:** `arrange` on Image (column, row, columns), `fade` and `stays` on Canvas. **Screen shape** shows a game as on a wide screen or a phone.
- Changed: while one edits, a menu shows only when it is selected. A main menu would cover the scene.
- Found and fixed while testing: `TestLaunch` compared bytes, and Git gives its sample other line endings, so it failed on this computer also before.
- Checks: all 13 engine tests (new: the places in rows and columns, and a screen that opens, stays, fades and closes), `TestInterface` (new), `TestStudio`, `TestDeveloper`, `TestEdits`, `TestTabs`, `TestCreate`, `TestAssets`, `TestLevels`, `TestFeatures`, `TestRecovery` and `TestLaunch`. Pictures of the themes, the help, the settings and the menus in play were looked at.
- Not checked: the notices and the cube by hand, the light theme in each tool window, and the new screens in an exported game.
- Not done: scripts must be built again after this version, because the engine's Control has a new field. The dark drawing areas of the animator, story and state graph stay dark in the light theme. There is no button that starts the level again.

## 2026-12-25 (128) — Fifteen big steps: glass, drawn lines, caves, buildings, fire, storms, and makers for sounds and textures

- **Glass:** clear or frosted, colored, with what is behind it bent.
- **Drawn lines and steps of light** for a cartoon look. **Film grain, color fringes and lens flare.** All in **Rendering** and off at the start.
- **Under water** one sees less far, the picture moves, and sounds are dull.
- **Plants bend away** from the player, characters and things that move.
- **Blend:** melts shapes into rocks and caves, also in the physics. The distances are after Inigo Quilez, and the mesh is made with surface nets (Gibson 1998). The code is our own.
- **Stairs,** straight or around, with a rail. **Building:** floors, windows, door, roof and stairs in the box of an object.
- **Shatter `again`:** pieces that hit something break into smaller ones.
- **Fire** goes from thing to thing, and rain puts it out. **Storm:** lightning, and thunder that comes later. **Rewind:** time goes back for bodies and the player.
- **Sound maker,** after the way of sfxr (MIT), **Texture maker** and **Save as GLB** (`engine/make.hpp`).
- Found and fixed while testing: names in glTF files kept the backslash before a quote. Rewind let things fall again when it was at the end of what it knew. Flames were hidden inside the thing that burns.
- Checks: all 13 engine tests (new for all fifteen steps, the picture ones on Direct3D 11, Vulkan and OpenGL), `TestStudio`, `TestDeveloper`, `TestEdits`, `TestAssets`, `TestLevels`, `TestFeatures`, `TestCharacter`, `TestWeather` and `TestCreate` (new: the three makers with the mouse). A house, a cave, both kinds of stairs, glass, fire, lightning, the drawn look, under water and the two windows were looked at in a picture.
- Not checked: frame times in a large level, how the made sounds and the thunder sound, a saved GLB in Blender, and Rewind and the plants by hand.
- Not done: network play, split screen and OGG. Rewind does not take other components back. Glass does not show other glass behind it. A made sound or texture does not remember its sliders.

## 2026-12-25 (127) — Fifteen big steps: reflections, rivers, doors in walls, and characters that share their clips

- **Reflections** of what is in the picture, in **Rendering**. Off at the start.
- **Motion blur and Steady edges know what moves,** also characters. Before, only the camera counted.
- **Mist,** a box of smoke with light and shadows in it.
- **The shadow maps of lamps stay** while nothing in their light moves.
- **Cut:** doors and windows in a solid wall, also in the physics. The method is that of csg.js by Evan Wallace (MIT).
- **River:** flows through points, digs its bed and takes things along.
- **Clips of another character** with the same bone names, with other axes, another rest pose and another size.
- **SpringBone** (hair, tails, capes), **HandReach** and **Lips**.
- **Speech** makes the music quieter while someone speaks. **Doppler** changes the pitch of what comes nearer.
- **Photo mode** in exported games, with the component PhotoMode.
- **Help for players:** larger texts, less camera shake, no motion blur, and other colors. The colors are after Machado, Oliveira and Fernandes (2009) and Fidaner, Lin and Ozguven (2005).
- **Own curves** between two keys in the Animator, with two handles as in CSS.
- **Place objects:** a brush that puts copies of an object on any surface.
- Found and fixed while testing: the new brush could not see an object that was added in the same frame. It waits for the models now.
- Checks: all 13 engine tests (new for the steps in the engine), `TestStudio`, `TestDeveloper`, `TestEdits`, `TestAssets`, `TestScripts`, `TestLevels`, `TestCreate` (new: a curve drawn with the mouse, the brush), `TestCharacter` (new: borrowed clips in the exported game, photo mode on three graphics APIs) and the levels Ragdoll, Faces, States and Settings of `TestFeatures`. A river, a cut wall, mist, reflections and placed stones were looked at in a picture, which is the same on the three APIs.
- Not checked: frame times of these parts in a large level, how Doppler and Speech sound, the clips of real Mixamo files, and the new player settings by hand.
- Not done: network play, split screen and OGG. Reflections show only what is in the picture. Photo mode is only for 3D levels. Bones with other names cannot share clips.

## 2026-12-24 (126) — Fifteen big steps: light in rooms, bridges, things that break, and scripts that change during play

- **Light that bounces in rooms,** and **reflections of the room.** The component **RoomLight** traces paths on a job (160 for each point, 4 bounces) and follows doors and lamps. A closed room is dark now: before, the sky lit it.
- **128 lamps** in a picture. At most 16 light one thing, chosen for each object.
- **Steady edges** (temporal anti-aliasing) and **Motion blur,** in **Rendering**. Both are off at the start.
- **Roads level the ground, carry bridges and can be solid.** The component **Row** makes fences and rails along a path.
- **Terrain from a picture,** also with 16 bits, and **rain** that cuts valleys. The method is that of Hans Theobald Beyer (2015); the code is our own.
- **Shatter:** an object breaks into Voronoi pieces, by a hit, damage or a channel.
- **FootPlant, HeadLook and RootMotion** for imported characters. `walker.glb` has a new clip, `stride`.
- **Echo:** the sound of a room (a feedback delay network after Jot and Chaigne, 1991; own code).
- **Scripts load while the game plays.** It goes on where it was, in the same way as a saved game.
- **One animation for a group:** `object <names>` in an `.anim` file, and in the Animator the object that you select.
- **Crash reports** for AQUA and for exported games, in a local folder. Nothing is sent. The command `crash` tries it.
- Found and fixed while testing: `Rig::solve` gave the bones with Z the other way than the skin. So a sword with BoneFollow swung against the arm (0.6 m ahead in place of behind), and a Ragdoll bent its limbs the wrong way. The old tests compared the bones only with themselves.
- Checks: all 13 engine tests (new for each step in the engine). `TestStudio`, `TestCharacter`, `TestLevels`, `TestAssets`, `TestEdits` and `TestDeveloper`. `TestScripts` (new: a script changes during play and goes on), `TestCreate` (new: a group animation), `TestRecovery` (new: a crash report) and the levels Ragdoll, Faces, States and Settings of `TestFeatures`. A bridge on ground cut by rain was looked at in a picture.
- Not checked: frame times of these parts in a large level, and how the echo sounds.
- Not done: network play and split screen (each changes most of the engine), OGG (needs a decoder). Motion blur is only for the camera. The light outside does not bounce. RootMotion moves, but does not turn.

## 2026-12-24 (125) — Fifteen big steps: water, cloth, vehicles, roads, and graphs in graphs

- **Water:** waves, foam, reflections and things that float. The picture and the physics use the same waves.
- **Decals** on the ground and on walls. **Roads** through points, on the terrain.
- **Terrain levels of detail,** and a **stand-in** with few triangles for each region that is not loaded, so the distance is not empty.
- **Cloth, ropes that bend, and vehicles** with springs, a motor and gears, all on Jolt.
- **Light shafts, depth of field and automatic exposure,** in **Rendering**. A level that does not use them has no extra pass.
- **Text input:** the control **Entry**. Its words are kept with the progress.
- **Music that streams,** and the component **ExtraSound** for more sounds of one object.
- **A graph inside a state** of a state graph: choose a `.states` file as the clip, and **Open this graph** to go into it. An exported game has all of it in one file.
- **Prefabs inside prefabs** stay linked. A prefab inside itself is refused.
- Found and fixed while testing: the ends of a bending rope pushed the bodies that it joins, so a weight swung higher than it began. A rope does not touch these two bodies now.
- Checks: all 13 engine tests (new for each step), `TestStudio`, `TestAssets`, `TestEdits`, `TestCharacter`, `TestScripts`, `TestDeveloper`, `TestRegions` and the levels States, Prefabs and Settings of `TestFeatures`. Water, a flag, a road, a decal, a car, a rope and a nested graph were looked at in pictures.
- Not checked: frame times of these parts in a large level, how the car feels to drive, and the stand-ins by eye.
- Not done: split screen (almost everything knows one player), OGG (needs a decoder). A road does not level the ground, and has no bridge.

## 2026-12-24 (124) — Fifteen steps: many objects at once, holes in the ground, and plants in the wind

- **One edit for the whole selection.** A field that you change in the Inspector changes in each selected object. Each keeps its other values, name and position.
- **Group** (Ctrl+G) puts the selection in a new object. An object with a body cannot have a parent, so AQUA refuses it there.
- **Align** and **Space evenly** in **Arrange**, for each axis.
- **Kept views:** Ctrl+1 to Ctrl+9 keep a view of the scene, 1 to 9 go back to it. They last until the tab closes.
- **Search by component:** `t:Lamp` in the search box of the hierarchy, or `select t:Lamp`.
- **Select objects that use it,** in the menu of a file in **Content**.
- **Tests that drag the gizmo,** with snapping and with two objects.
- **Color grading:** contrast, saturation, tint and dark corners, in **Rendering**. The start values do not change the picture.
- **Holes in terrain:** the brushes **Hole** and **Fill**. Bodies, rays and the view go through a hole.
- **Pitch varies** of a sound, and `pitch` for scripts.
- **Plants sway.** Each kind has its own strength. The shadow and the depth pass move with it. Impostors stand still.
- **Animations, cutscenes, levels, materials, progress and projects** are saved with `writeFile`, so a failure does not damage the old file. These files now have LF line ends.
- **Shadows of lamps in 2D levels.** 256 rays for each lamp with `shadows` find the bodies around it. Only while the game plays.
- **Camera,** a component that has the view of the game, also with a channel. Cameras of glTF files get it with their view angle, and with `on` at 0.
- **Plants cast shadows from lamps.**
- Checks: all 13 engine tests (new: grading, a plant in the light of a lamp and in the wind, a 2D lamp, holes, pitch, Camera, saved values), `TestEdits` (new: snapping, two objects dragged, changed, grouped, lined up, kept views, search), `TestStudio`, `TestDeveloper`, `TestAssets`, `TestTabs`, `TestCreate`, `TestLevels`, `TestRecovery`, `TestScripts` and five levels of `TestFeatures`. The hole, the brushes and the Rendering section were looked at in pictures.
- Not checked: the time that swaying plants, their lamp shadows and the 2D rays take in a large level.
- Not done: OGG (needs a decoder), text fields in menus, prefabs in prefabs, letters that go from right to left.

## 2026-12-24 (123) — Six fixes from the review of entry 122

- **Colliders overlay:** a missing model of a solid plant gives a message. Before, it ended AQUA. More than 256 different shapes no longer empty the cache in each frame: 300 rocks of different sizes took 35 s for 60 frames, and now 285 frames take less than 2 s.
- **A sound goes on to its end** when its copy is removed with `discard`, at the place where the copy was.
- **The first language of a level** is not saved as the choice of the player. A saved game keeps the language that it has.
- **`writeFile`** is the one way that word tables, stories, state graphs and Undo of prefabs replace a file. It leaves no `.tmp` file when it fails.
- **Story boxes** count letters, not bytes.
- Checks: all 13 engine tests, `TestColliders` (new: 300 shapes, a missing model), `TestLevels` (new: the first language; it fails without the fix) and `TestEdits`.
- Not done: other savers (animations, cutscenes, levels, projects) still have their own code.

## 2026-12-24 (122) — Fifteen steps: things in hands, floors to come up through, and more of the scene to see

- **BoneFollow.** An object below a character follows one of its bones: a sword, a hat, a lamp. `Behaviour::posed` is new. It comes after the bones have their pose, so nothing lags one step behind.
- **Exact meshes that move** carry what stands on them. Jolt can move them when it gets a mass, which it does not use here.
- **OneWay floors** also let moving bodies come up, not only the player.
- **Normals** stay right on a bone with uneven scale, on the processor and in the shader.
- **Tangents** count each triangle by its angle, so the way that a face is cut does not change the light.
- **Sounds with another rate** keep more treble (a curve through four samples). A tone of 5 kHz in a file of 22 kHz keeps more than 90 % of its strength between the samples, in place of 76 %.
- **Voices of a story** go on in the middle of the line after a load.
- **The menu of an exported game** speaks the language of the game. **Add the words of this level** adds its words to the table.
- **Solid particles** also hit things in the preview.
- **Overlays:** solid trunks of plants in **Colliders**, and the new **Regions**.
- **Outlines of colliders** are made on a job, so a large model does not hold up AQUA.
- **Animator:** select, move, copy, paste and delete more keys together. **Own copy** gives an object its own file.
- **The hub deletes a project** to the Recycle Bin. It refuses a folder that also holds AQUA or the open project. Windows now asks first when something is too large for the bin.
- Checks: all 13 engine tests (new: bones, moving meshes, floors, tangents, normals, the tone, the voice, trunks), `TestEdits`, `TestCreate`, `TestDeveloper`, `TestCharacter`, `TestStudio` and `TestLevels`. Regions, trunks and the selected keys were looked at in pictures.
- Not checked: the menu of a game with a language table in a picture, solid particles in the preview in a picture, and the real Recycle Bin (tests delete the folder).
- Not done: one copy in memory of a picture that two models have. The picture would then belong to one of the two files.

## 2026-12-24 (121) — Fifteen steps: soft shadow ends, letters of the world, and edits that hold together

- **Shadows of the sun** go over from one cascade into the next, and fade at the shadow distance. Before, a hard line showed.
- **SSAO stays on its side of an edge.** The blur looks at the distance, and the surface direction comes from the nearer neighbours. On OpenGL, an object had a dark rim on the wall behind it. It is gone.
- **The environment picture turns** (`Level::turn`, the optional section `TURN` in a level).
- **Seven ways between Animator keys:** slow start, slow end, too far and back, and bounce are new.
- **glTF clips without bones** play, such as a machine with moving parts. Such a file now comes in as one object with the parts below it.
- **More than one Lamp** on an object can fade (`Behaviour::slot`).
- **All triggers grow** with `resize`.
- **Long sounds load while the game plays.** A minute of `.wav` held up the start for 0.5 ms. All of it is still in memory after that.
- **Letters** from the fonts of Windows: Greek, Cyrillic, Japanese, Korean and Chinese, in AQUA and in games (`Runtime/host/fonts.hpp`).
- **Groups in the graph of a story**, which move with their steps.
- **Cutscenes:** select more entries with Ctrl, then drag, copy, paste or delete them together.
- **Undo of Apply to prefab** also gives the file back.
- **The hub** gives a project a new name, and **Continue without a project** offers a scene that was lost there without a name.
- **Pictures in Content** go out of memory when there are more than 500 and nobody looks at them.
- Checks: all 13 engine tests, the new `Scripts/TestEdits.ps1`, `TestRecovery`, `TestCreate`, `TestDeveloper`, `TestCharacter`, `TestStudio`, and `TestFeatures` for Story and Prefabs. Letters, a group and the cutscene timeline were looked at in pictures.
- Not checked: more than 500 pictures in Content, and letters in an exported game (it uses the same function).
- Not done: Arabic, Hebrew, Hindi and Thai letters, Jolt broad-phase layers (all bits of the object layer are in use, for a small gain), playing music from the disk.

## 2026-12-24 (120) — Fifteen steps: languages, crowds, bodies that grow, and menus that snap

- **Languages.** The new component **Language** reads a `.csv` table and changes the words of screens, stories, cutscenes and hints. **Add the words of this level** fills the table and keeps the rows that are there. The kept number `setting.language` chooses, and exported games save it (`engine/words.hpp`).
- **Notes** in the graph of a story, for the makers of the game.
- **Lists** move with the bar at their right side. **Menu parts snap** to the sides and the middle of other parts. Ctrl turns this off.
- **Crowds.** `Components::steer` finds who is near with a grid. 1,000 walkers take 16.4 ms a step in place of 47.6 ms, and they end at the same places. The rest of the time is not in this search.
- **Bodies grow** with `Components::resize` (`Physics::resize`). Before, only the picture grew.
- **Copies can go for good:** `Components::discard`. The next copy gets the free place, so a game that makes and removes copies does not reach the limit of 8,192 objects.
- **Lamps fade** with their channel (`fade`).
- **Sounds go on** to their end when the same object makes its sound again. At most four at once.
- **glTF with eight bones** for a vertex: the strongest four count. Before, only the first four were read.
- **Equal objects share one collision shape** at the start of play.
- **An environment picture** that another program changes is loaded again.
- **Sizes** in the Inspector and with the handles go from 0.01 to 10,000.
- **Recovery** offers a scene that never had a name, when its project opens. Before, its autosave stayed in the folder and nothing showed it.
- Checks: all 13 engine tests, `Scripts/TestFeatures.ps1` for Settings, Story, Crowd, Copies, Platformer and Playground, `TestRecovery` and `TestTabs`. The snapping, a note and a story with å, ä and ö were looked at in pictures.
- Not done: letters that are not Latin in the font of the game, fading of more than one Lamp on an object, extra triggers that grow with `resize`, a lost scene without a name outside a project.

## 2026-12-24 (119) — Soft particles, visible ropes, bone limits, voices, and menus to drag

- **Soft edges.** Particles become softer where they meet a surface. They read the copy of the scene depth that far impostors use. This needs SSAO, because only then is there a depth prepass. Flat views and levels without SSAO keep the hard line.
- **Visible ropes.** The new component **Cord** draws the Rope joints of its object, in the editor and in the game. A rope that is longer than the way hangs down. It is a curve for the eye: it does not touch things. Without the joint, it is gone. `Joints.level` has a lantern on a rope.
- **Limits for one bone.** The new component **BoneLimit** gives one bone of a Ragdoll its own `bend` and `twist`.
- **Voices.** A Say or Choose step of a Story can name an object with a sound. The Story panel makes that object from a sound file. The line `voice` in a `.story` file is optional, and files without voices do not change.
- **Drag menus.** Parts of the menu of the selected object move with the mouse in the view, with undo.
- Checks: `features` (the length of a cord, a bone with a limit of 2 degrees, a voice that starts once and stops), the GPU test (a soft and a hard edge on three APIs), `Scripts/TestFeatures.ps1 -Only Settings` (drags a title with the mouse).
- Not done: ropes that bend around things, shadows of particles, snapping while a menu part moves, a voice that goes on from the middle after a load.

## 2026-12-24 (118) — Getting up, drives that change, clips in saved games, portraits and lists

- **A character gets up.** When the channel of a Ragdoll goes off, its bones go from how it lies to its clips in `rise` seconds (`Components::hold` with `part`, `Motion::held`). Each bone turns in the one above it, so limbs keep their length. It can fall again from halfway. `rise` is 0.5 for each Ragdoll, also in old levels. Set it to 0 for the old way.
- **Drives that change.** The new component **JointDrive** moves a Configurable joint to a place, or keeps it at a speed, and a channel changes it. Scripts call `Physics::jointDrive`.
- **Saved games keep the clips.** A character goes on in the middle of its clip (`Components::Memory::clips`), also after a region or a level comes back. The section `CLIPS` in the file is optional, and old saved games load as before.
- **Portraits.** The new component **Portrait** on a person shows a picture beside the words of a Story.
- **Lists that scroll.** `scroll` of an Image cuts what is below it at its edges. The mouse wheel and the arrow keys move it. A clipped button cannot be clicked.
- **Fixed: a wrong check, and a wrong report in entry 117.** Entry 117 said that all engine tests pass. The build had stopped at an error in another file, so `features` ran an old program. Its new check for tile corners had a wrong number (21 in place of 22). The tiles were correct. The number is correct now, and all test programs are new.
- Checks: `features` (getting up, drives, a clip that goes on, a portrait, a list) and `core` (the file of a saved game).
- Not done: limits for each bone, a getting-up clip that fits how the character lies, dragging a list by its bar, a voice for each line.

## 2026-12-24 (117) — Corners, gentle slopes, levels that remember, and fog on particles

- **Inner corners.** Tiles has the field `corners`: 2 x 2 pictures around a hole. Painting with **Edges** uses them where ground goes around a corner. In the **Tiles** panel: **Corners**.
- **Gentle slopes.** Two tiles side by side are one slope, at 27 degrees (`gentle_rises`, `gentle_falls`). In the panel: **Gentle up** and **Gentle down**.
- The supplied tiles are `Runtime/assets/flat/Soil.png` now, with these pictures. It replaces `Earth.png`. Games that use `Earth.png` have their own copy, which does not change.
- **Levels stay as the player left them.** Set `stay` of an **Exit** to 1. It works in AQUA until Stop, in exported games, and in saved games (`Progress::left`). Without it, a level starts anew as before. A saved game without such levels has the same file as before. `progressOf`, `addCopies` and `placeBodies` in `engine/world.hpp` are for the game and the editor.
- **Sound around corners.** With **Muffle**, a sound near the end of a wall or beside an open door loses less. AQUA looks for a way 1 m and 2.5 m beside the wall. Only sounds behind a wall need these rays. A level with Muffle can sound a little louder near corners than before.
- **Fog covers particles**, also those that shine (`Runtime/shaders/fog.sh`, which the surfaces use too).
- Checks: `features` paints corners and walks over a gentle hill. `core` measures the sound beside a wall and saves the levels that wait. The GPU test compares near and far particles in fog on three APIs. `Scripts/TestLevels.ps1` goes to a second level and back in an exported game.
- Not done: shadows and soft edges of particles, sound around two corners, tiles with two open corners.

## 2026-12-24 (116) — Faults in the scripts of the collector

- **Fixed: a crash.** NumberBarScreen, TypewriterText, LuckyBox and FishingSpot ended the program when their text had no words, such as a space or `|`. Now they stop with a message.
- **Fixed: damage.** LinkedHealth does not send a hit back to the twin. CriticalHit, BackstabBonus and BleedWhenHit know which hit is their own.
- **Fixed: saved games and regions.** PaintTiles, HiddenObjectHunt, LightsOut, AutoScroll, RandomColor and ReadySetGo remember their state. What starts with a channel does not start again after a load (ShockwavePulse, DiceRoll, RandomPicker, PulseGate, ForcedLook, RollOnSignal, ConfettiBurst, ToastMessage, CreditsRoll, TypewriterText, and the gates that such a channel can come from).
- **Fixed: 2D.** ConstantSpeedBall does not drift in levels from above. GravityScale says there that such a level has no gravity. ScrollingPipe jumps back when it is behind the player, so a row of pipes stays a row. Its default `wide` is 24.
- **Fixed: help texts** of KillPlane and TrafficLight.
- **Less code.** `sound()`, `away()` and `any()` are in `Behaviour` now, in place of 226 copies.
- **Removed.** MuffledByWalls, because the component Muffle does this for the whole level. The collector has 299 scripts.
- Scripts that a game took from the collector before do not change. Take them again to get the fixes.
- Checks: `rules()` in `Runtime/tests/collector.cpp` has a small level for each of these rules, also with a saved game. It failed before the fixes.

## 2026-12-24 (115) — Five open points of the roadmap

- **Walkers go around the player.** `Components::steer` counts the player as someone who stands still. Those whose goal is near the player still go to the player. This holds for Agent and for all scripts that walk with `Legs`.
- **Walls muffle sounds.** One object with the new component **Muffle** makes each sound behind a Static body quieter and takes its treble away (`Air::walls`, a filter in `Sounds::mix`). Levels without it sound as before.
- **A story goes to another level.** The step **Object** has the mode **Go to the level of its Exit**. The export packs that level, because the Exit names it.
- **Particles hit the ground.** The fields `solid` and `bounce` of Particles. One ray tells about the next tenth of a second, so 5,000 solid particles take 0.15 ms a step (0.03 ms without).
- **Lights in 2D.** `light` of Camera2D below 1 makes the pictures and the background darker, and the Lamps shine on them (`fs_sprite.sc`, `Camera::light`). At 1 the pictures look as before.
- Checks: `features` and `core` have a check for each of the five. A night picture of the Platformer level is equal on Direct3D 11 and Vulkan, and almost equal on OpenGL.
- Not done: shadows of 2D lamps, sound around corners, solid particles in the preview.

## 2026-12-24 (114) — Tiles that choose their own edges

- **New.** In the **Tiles** panel, choose 3 x 3 tiles and click **Edges**. After that, painting and erasing give each of these tiles the picture for the sides that are open (`TileMap::fitEdges`, field `edges` of Tiles). Slopes count as ground. A level keeps the chosen pictures, so a game does no work for it.
- **New.** **Use the supplied tiles** gives a new map the picture `Runtime/assets/flat/Earth.png`, with edges, slopes, bricks and a plank. It is our own work, drawn by `Scripts/Make2D.py`. The game gets its own copy in `Assets/Textures`.
- **Fixed.** `Make2D.py` wrote the component name `Collect`, which is `CollectibleComponent` now.
- Checks: `features` compares the picture of each side and corner. `Scripts/TestFeatures.ps1` paints with the supplied tiles in a new game.
- Not done: inner corners, and more than one block in a map.

## 2026-12-24 (113) — Slopes and one-way platforms in 2D

- **New.** A map of tiles can have slopes. Choose a tile in the **Tiles** panel and click **Slope up** or **Slope down**. `SolidTiles` in `engine/flat.hpp` says what is solid of a map. The physics and the drawn outlines use it.
- **New component OneWay.** The player jumps through the object from below and stands on it. In 2D, down and jump together go down through it (`Character::drop`). It also works for a tilted board, and in 3D without the way down.
- The 2D player walks along the slope: as fast sideways as on level ground, and without a stop where one tile meets the next.
- Checks: `features` walks up and down a hill of tiles, stands still on it, and goes up and down through a deck and a tilted board. `Scripts/TestFeatures.ps1` sets a slope in the editor.
- Not done: slopes over two tiles, and OneWay for bodies other than the player.

## 2026-12-23 (112) — Script collector with 300 scripts

- **New, asked by Olle.** **Tools > Script collector** has 300 basic scripts in 19 categories, with a search. **+**, a drag or a double-click copies one into `GameScripts`, adds it to the object and builds. They are not in **Add component** before that, and not in the build.
- **Save a script...** keeps a script of the game in the collector, in a category of your own. It asks before it replaces one, and the old file goes to the Recycle Bin.
- The files are in `ScriptCollector/<category>/`. As in `GameScripts`, they have no comments, and each field has a help text.
- **Fixed.** A script that reads the rain or the snow saw none when its object came before the one with the Weather. `air().lastRain` and `lastSnow` have the weather of the step before. `CropGrowthComponent` uses it now.
- A script can set `air().hour`, such as a bed that makes it morning. The Day goes on from there.
- `HealthComponent` counts `deaths`.
- Checks: the new test `collector` runs each script in a small level with a player who walks and presses all keys, and in the same level without the script. It fails when a script stops, changes nothing, or has a field without help. It does not judge if a script feels good to play. `Scripts/TestScripts.ps1` takes, saves and removes a script in the editor.

## 2026-12-23 (111) — Add objects with the right mouse button

- **Changed, asked by Olle.** The rows of pictures above the hierarchy are gone, so the list has more room. Right-click below the list for **Group**, **3D object**, **2D object** (in a 2D level) and **Import a model...**.
- **New.** Right-click an object to add one inside it. The new object starts at the place of its parent and has its normal size, also in a parent that is stretched. Tiles and Player have no parent, so they go next to it.
- There is always one free row below the list, so that a long list has a place to click.
- Checks: `Scripts/TestStudio.ps1`, `TestCreate.ps1`, `TestTabs.ps1` and `TestAssets.ps1` add with the menu. `TestParents.ps1` adds a box inside a table.

## 2026-12-23 (110) — A state mixes its clips by speed

- **New.** A state of a state graph can have more clips, each with the speed that fits it: stand at 0, walk at 1.5 and run at 4 m/s. Between two speeds, AQUA mixes the two clips. One state then does the work of three states and four ways.
- The clips of a mix are always at the same part of their round, so that the left foot of the walk goes with the left foot of the run. When no clip for standing is in the mix, its speed is that of the feet on the ground.
- In the file, a line `mix <meters per second> "<clip>"` comes after its state. Files without it stay the same.
- **Tools > State graph**: select a state and click **Clip for another speed**.
- For scripts: `Components::animate` takes the clips to mix as its last value. Build the scripts again.
- The idea is the one-dimensional blend of other engines. The code is our own.
- The guard in the example States now has one state.
- Checks: core test (part of each clip, speed of the round, the pose at and between two speeds, wrong files), `Scripts/TestFeatures.ps1 -Only States`.

## 2026-12-23 (109) — Scripts build when you save them

- **New.** AQUA looks at `GameScripts` twice each second. When a `.cpp` or `.hpp` file is new, changed or gone, it builds the scripts and loads them. It waits 0.7 seconds first, because a code editor can save more than one file.
- The setting is **Build when a file is saved** in the Editor settings. It is on at the start. `Studio.scripts` keeps it.
- During Play the build runs too. The new scripts load after **Stop**, as before.
- Two open AQUAs do not build at the same time. The second one waits.
- Checks: `Scripts/TestScripts.ps1`: nothing changed, another file changed, a new script, a changed script, and only one build for one change. The compiler is a stand-in in this test. Tests do not build by themselves unless they have the file `Studio.scripts`.

## 2026-12-23 (108) — Three saved games

- **New.** The menu of an exported game has **Saved games**: three places, each with its level and time. A click on another place saves this game and goes on with that one. An empty place begins a new game.
- The first place is the old file `Progress.txt`, so games that players saved before still go on. The others are `Progress 2.txt` and `Progress 3.txt`.
- The next start goes on with the newest file. If this game cannot be saved, the menu does not change to another one, because the player would lose it.
- **New game** still replaces only the game that is played.
- Checks: `Scripts/TestLevels.ps1` walks in the first game, begins a second one, walks to another level there, and goes back, on D3D11, Vulkan and OpenGL. A start with the second file as the newest goes on there. Levels, Regions and Features Settings pass with the real `AQUA.exe`.
- Not checked: the menu with a controller. AQUA itself does not save during Play.

## 2026-12-23 (107) — A copy of a prefab keeps its own changes

- **Fixed.** Before, a change to a part of one placed prefab was gone when the level opened again, and an added object too. Now a copy keeps them: changed fields, added objects and removed parts. In all else it follows the prefab.
- The Inspector lists these changes beside **Changed here**. **Reset to prefab**, in the menu beside the name, removes them. **Apply to prefab** gives them to all copies, and the other copies keep their own changes.
- Levels store them in the optional section `PREFABS`. A level without such changes is written as before.
- When the prefab changes, a part is found again by its name in the file. A part with a new name is found by its place, below the same parent. When a part is removed from the prefab, the objects that you added below it stay.
- Parts keep their place in the list of objects when a prefab is read again. Before, they moved to the end.
- `findDependents` also finds the files that a changed or added part uses, so the Delete dialog lists the level.
- The new example level **Prefabs**: three lamps from one prefab, of which two have changes of their own.
- Checks: `Runtime/tests/core.cpp`, with a prefab that gets another order, a new part and a removed part, in a saved and an open level, while the file is missing, and with parents that would make a circle. `TestFeatures.ps1 -Only Prefabs`: Reset, Undo and Save by mouse, and AQUA and the exported game agree on D3D11, Vulkan and OpenGL. 12 of 12 engine test programs, and the tests Assets, Parents, Studio and Levels pass. A level with 2,000 copies opens as fast as before.
- Open: a list of components counts as one field. Prefabs inside prefabs are not linked. Changes that you make while the prefab file is missing are not marked as changes.

## 2026-12-23 (106) — Characters go around each other

- **New.** Objects with Agent, and those with EnemyAIComponent, CompanionFollowComponent, DayScheduleComponent or FormationSlotComponent, go around each other. Before, they walked through each other and ended in the same place.
- When many have the same goal, they stand around it. The ones behind wait and are quiet, and the `arrived` channel of an Agent is on for them too. The field `avoid` of Agent turns this off.
- A script of your own calls `world->steer(...)`. It tries 35 speeds and directions for each step, against the 8 nearest others. The method follows DetourCrowd of Recast Navigation (zlib license). The code is our own.
- **Fixed.** An enemy with a Static body made a hole in the walkable floor where it stood at the start. `ComponentType::walks` marks scripts that walk.
- 200 characters in one crowd take about 2 ms for each step, together with everything else in that level.
- The new example level **Crowd**: two groups of 12 change places between two pillars.
- Checks: `crowds()` in `Runtime/tests/scripts.cpp`: two that meet in a corridor, 16 with one goal, with and without `avoid`, and five enemies. two groups of 12 that change places between two pillars. `TestFeatures.ps1 -Only Crowd`: AQUA and the exported game agree on D3D11, Vulkan and OpenGL. 12 of 12 engine test programs, and the tests Create, Navigation, Playground and Adventure pass.
- Open: in a gap of 2.5 m two groups of 12 need more than 15 seconds to change places. They do not go around the player. In a 2D level from the side they pass through each other as before.

## 2026-12-23 (105) — Scripts make objects while the game runs

- **New.** A script can ask for one more of an object: `world->copy(object)`. The copy has all below it, its body, its sound and its scripts. It comes hidden, and `made` gets its number. `Regions` makes it between two steps, because it already lets parts of a level come and go.
- SpawnerComponent, WeaponComponent, LootDropComponent, GridPlacementComponent and FoliageScatterComponent have the field `copies`. One tree is now enough for a forest. Without it (0), old levels work as before.
- The progress of the player has the copies, so what the player built is there on the next day. The file has one more line when there are copies. Older files still load.
- **Fixed.** After the player went on in a saved game, everything that a SpawnerComponent or GridPlacementComponent had shown was hidden again: enemies and built walls were gone.
- 1,000 copies of a tree with a body take 21 ms at the start of a level.
- The new example level **Copies** makes 150 trees, 12 balls and up to 200 walls from one of each.
- Checks: `copies()` in `Runtime/tests/scripts.cpp`. It failed for the old error before the fix. `TestFeatures.ps1 -Only Copies`: AQUA and the exported game put all 518 objects in the same places on D3D11, Vulkan and OpenGL. The exported game was closed and went on, and the balls were where they had been. After **Stop** in AQUA the level has only its own objects. 12 of 12 engine test programs, and the tests Create, Developer, Levels, Regions, Actions and Playground pass.
- Open: a script cannot remove an object for good, only hide it. Copies of an object from a Region are not saved.

## 2026-12-23 (104) — Traditional names for the scripts

- All 119 files in `GameScripts` have names like `HealthComponent.cpp`. The component in the Inspector has the same name. Where a script does the same as one on Olle's list of 300, it has that name: Shoot is `WeaponComponent`, Bag is `InventoryComponent`, Rail is `SplineFollowerComponent`.
- Levels that were saved with an old name still open: `Runtime/src/old_names.inl` has each old name and its new one. The next save writes the new name. A script of your own with an old name keeps it.
- `HoverComponent` is the old HoverEngine. The old Hover, which goes up and down, is `BobbingComponent`.
- The entries below this one use the old names.
- The components that are part of the engine, such as Spin, Move and Switch, keep their names.

## 2026-12-23 (103) — Add component at the bottom, 2D view of a 3D level

- **Inspector.** **Add component** stays at the bottom while the fields above it scroll. Sound and the components are now the last sections, below Scene, Lighting and Rendering.
- **2D view.** The **2D** button above the 3D view shows a 3D level without perspective, from the side that the 3D view looks at most: front, back, left, right or above. The level itself does not change. Selection, the gizmo and the grid work in it. Fog is off in it. Sun shadows, ambient occlusion and the hiding of covered objects do not work in it.
- A click in a view without perspective now uses parallel rays (`mouseEye`). Before, it hit the wrong place on objects in front of or behind the target.
- Checks: `TestDeveloper.ps1` clicks an object 62 m behind the target from the front, and one from above.

## 2026-12-23 (102) — Eight findings of the audit fixed

- **Fixed.** Two ChainLightning objects answered each other without end. The second one now stops with a message.
- **Fixed.** Each Power object worked out all nets by itself: 3.5 seconds in one step with 200 poles. Now the first one that shows does it for all.
- **Fixed.** E worked on every object in reach. `Components::use` gives a key to the nearest object only, and `used` tells which one got it. Press with words, Trade, Swing, Zipline, Grapple, Seat, Crop, Note and Carry use it. A Press without words, or for everywhere, always hears its key, as before.
- **Fixed.** Melee hit the vehicle that the player sits in. Build put pieces into each other and into other objects (`Physics::filled`). Two SlowMotion scripts at once lasted too long.
- Less code: Bag, Minimap and Bark use `splitNames`, and seven scripts use `pointers` for `screen`.
- Checks: `many()` in `Runtime/tests/scripts.cpp` has one test for each of the six errors.

## 2026-12-23 (101) — Vehicles, building, stealth and 50 more scripts

- From Olle's list of components 101 to 300. New scripts: Crouch, Glide, Zipline, Swing, Warp, Jetpack, FallDamage, Ice, Seat, Car, Boat, Plane, Ship, Fuel, Turret, Parry, Stagger, SlowMotion, Stealth, Noise, Laser, Mine, Aura, ChainLightning, Need, Boss, Mimic, Director, Ally, Bark, Schedule, Formation, Build, Resource, Factory, Power, Crop, Scatter, Trail, GravityWell, WindZone, Mood, Compass, Crosshair, Tutorial, AimAssist, Achievement, Ghost, Note and Wanted.
- New fields: Enemy `leash` and `marks`, Melee `behind`, Shoot `charge`, Bullet `bounces` and `homing`, Rail `ahead`.
- **New for scripts:** `ride` and `stick` (vehicles), `crouch`, `conceal` and `noise` with `Behaviour::hear` (stealth), `pace` (one object slower or still), `slow` (all), `mood` (light and fog), `Behaviour::blocked` (a hit that `protect` kept off), `Physics::impulse` at a point and `Physics::spin`. `Legs` (walk with Navigation) and `Deal` (what something costs and gives) moved out of Enemy and Trade, so that others use them. Crouch is a key: C, or B on a controller.
- **Fixed.** `Components::pose` gave a child of a dynamic object the place where that object began. Guns, lamps and particles on a vehicle now move with it.
- `Runtime/tests/scripts.cpp` is a new test program. It plays each of these scripts in a small level.
- Not made: all network play, all VR, and what needs objects or meshes that scripts make while playing: voxels, dungeons, cities, cloth, fracture. That is the next step in the engine for such games. Also not made: feet that follow the ground, decals, mirrors, motion blur, a radial menu, a photo mode, languages, and choosing many units with the mouse.
- Checks: 12 of 12 engine test programs, all example levels on D3D11, Vulkan and OpenGL, and the tests of the editor. An exported Playground was driven with real key presses.

## 2026-12-23 (100) — Choose the code editor

- Editor settings has a list of the code editors on this computer, and scripts have **Open with** in their menu. See `Studio/editors.hpp` and [Components](Components.md#choose-the-code-editor).
- Editors that work with folders also get the engine's folder, so that they find the headers.
- In the Add component list, Enter takes the exact name first: Hover, and not HoverEngine.
- The scripts in `GameScripts` and the text of a new script have no comments, by Olle's wish.
- **Fixed.** The hidden games of the tests turned with the real mouse, so their pictures differed at random.

## 2026-12-23 (99) — Thirty-one scripts, and damage between all objects

- Olle gave a list of 100 common components. About half were there already. These are new: Enemy, Melee, LockOn, Zoom, StatusEffect, Knockback, Flash, DamageNumbers, Drop, Lifetime, Item, Bag, Trade, Experience, Dash, Climb, WallRun, EasyJump, Grapple, Water, GravityZone, HoverEngine, Rail, Flee, Flock, Highlight, Tint, Marker, Minimap, Footsteps and Music.
- **Damage.** `Components::hurt(object, amount, from)` hits any object or the player, and each component hears it in `Behaviour::hurt`. Bullet, Shoot, Melee, Explode, Damage, StatusEffect and Enemy use it. Health works for the player or for its own object, with armor, a shield, a bar and points.
- **Shoot** can also hit at once, without bullets, and has spread, more bullets in a shot, a magazine, spare shots and a kick. **Spawner** can bring one wave and tell when it is gone.
- New for scripts: `around`, `bring`, `protect`, `tint`, `label`, `bar`, `turn`, `zoom` and `loudness`, and the keys Dash (Q), Reload (R) and Aim (right mouse button). The player can change them in the Controls menu.
- Not made: everything for playing over a network (replication, prediction, lag compensation, voice), and feet that follow the ground, decals, crouching, behavior trees, cover and durability.
- Checks: a core test uses all of them; new example level Adventure in `TestFeatures.ps1`.

## 2026-12-23 (98) — Eighteen more scripts

- Chosen from the ready-made scripts of other engines: [Unity Playground](https://learn.unity.com/course/unity-playground/tutorial/playground-reference-guide), [GDevelop](https://wiki.gdevelop.io/gdevelop5/extensions/), a [component pack for Godot](https://store.godotengine.org/asset/kossainis/component-pack/), [Comedot](https://github.com/InvadingOctopus/comedot) and the [movement components of Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/movement-components-in-unreal-engine). Only the ideas: all code is our own. None of them counts how often a script is used, so what is in more than one list came first.
- Shoot, Bullet, Spawner, Carry, Wander, Sight, Explode, CameraShake, Conveyor, Ladder, DoubleJump, Stamina, Boost, Counter, Countdown, Appear, Sign and Respawn. See [Components](Components.md#use-a-ready-made-script).
- Bullets and spawned objects are objects of the level that hide and come back. Nothing is made during play.
- New for scripts: `Components::way` and `aim` (where the player goes and looks), `Act::Jump`, `boost`, `carry`, `shake`, and `hint` without a key.
- **Fixed.** A script that moved a static object without components stopped the whole game. Now only that script stops, with a message.
- **Fixed.** Breakable forgot its channel when a saved game went on. A Collect or Breakable that comes back works again.
- Checks: a core test uses all eighteen; new example level Actions in `TestFeatures.ps1` on three APIs.

## 2026-12-23 (97) — Basic scripts, with character movement

- Nine new scripts in `GameScripts/`: CharacterMovement, JumpPad, Teleport, Patrol, Health, Damage, Breakable, FallingPlatform and Magnet. See [Components](Components.md#use-a-ready-made-script).
- **CharacterMovement** makes any object the player of a 3D level. Adding it sets the body to None, **Play** walks at once, and the game begins at the object when there is no `Player start` (`ComponentType::player`).
- New for scripts: `Components::stride` (speed, run, jump and gravity of the player), `launch`, `place` and `middle`. `Components::settle` does what AQUA and Player each did after a step.
- The step of the angle snap showed a wrong sign after the number. It shows ° now.
- Checks: a core test walks through all nine; new example level Movement in `TestFeatures.ps1` on three APIs; Studio, Create, Scripts, Export, Levels, Character and Developer.
- Left: the body of the player has one size, no second jump in the air, and Teleport and Health are for the player only.

## 2026-12-23 (96) — Compressed textures on High and Ultra

- Textures of 2048 and 4096 pixels that have sizes are now stored as BC7 on the graphics card, a quarter of the memory. `Runtime/src/compress.cpp` makes the blocks (mode 6 only, own code from the Khronos Data Format Specification) on all processor cores while the texture loads. A graphics card without BC7 gets them uncompressed.
- Forest level near a stone, Direct3D 11 (Vulkan in brackets), RTX 3050 OEM:

| | High before | High now | Ultra before | Ultra now |
|---|---|---|---|---|
| Texture memory, MB | 116 (128) | 32 (45) | 451 (497) | 116 (128) |
| Longest stop, ms | 7 (15) | 2 (5) | 23 (93) | 8 (21) |
| Time to load all, s | 0.14 | 0.35 | 0.44 | 1.2 |

- The picture up close differs by 0.33 to 0.39 of 255 (over 50 dB).
- Check in DetailTests on three APIs: less than 200 MB on Ultra, and still the same picture.

## 2026-12-23 (95) — Texture sizes

- The four sample textures have seven sizes, 64 to 4096 pixels, in `Runtime/assets/.sizes` (31 MB). `Scripts/MakeTextureSizes.py` makes them. See [Textures.md](Textures.md).
- A quality (Low, Medium, High, Ultra) sets the largest size: **Textures** in the Settings menu of a game, **Texture quality** in the Performance panel of AQUA. Below it, `Lighting::poll` loads the size that the nearest object needs.
- New projects and exported games get the sizes. Equal files are stored one time in `data.pack`.
- The grass blades were 256 pixels. Medium now uses their 1024 version. All other pictures of the Forest level are the same as before.
- Fixed: AQUA changes its working folder when a project opens. A load that had not started yet then looked in the wrong folder. The full path is now set when the load is requested.
- A texture goes to the graphics card without a copy, and one new size is taken in a frame. The longest stop on Ultra went from about 110 to 18 ms on Direct3D 11.
- Checks: DetailTests on three APIs (each quality gives its size; from 300 m the picture is the same with 4 MB as with 32 MB), core test (new project, export and pack have all sizes), TestLevels (the menu saves the choice).
- Not done: two models with the same picture load it two times.

## 2026-12-23 (94) — Soft change in detail groups

- The steps of a detail group (mesh, other mesh, impostor, nothing) now change softly, with the shaders of entry 93. The old form and the new one share the pixels.
- `Object::detailBand` keeps its place in the level file and its default of 10 %, but has a new meaning. Before, a size had to pass the limit by that part before the step changed, so that it did not flicker. Now the change is spread over the same band. Nothing can flicker, so the engine does not remember a step for each object and plant any more (`plantDetails` is gone).
- `pickDetail` gives the step and the part of the pixels that already shows the next one. When the bands of two limits meet, the second change starts after the first one.
- In the editor, **Steadiness** is now **Soft change**.
- Checks: no jump at any size (FeatureTests), and an object in two draws counts one time and has no holes (DetailTests on three APIs). The 57 pictures of the Forest level are the same as after entry 93.

## 2026-12-23 (93) — Soft change from mesh to impostor

- With **Impostor when far**, an object does not jump from mesh to impostor any more. In a band of 15 % before the switch both are drawn, and each pixel belongs to one of them (`fade.sh`, interleaved gradient noise). There is no blending, so depth, ambient occlusion and the order of the draws stay correct.
- The size on the screen alone decides, so there is no time and no state for each plant. `matrix[3]` of an instance has the part of the pixels that the mesh gets.
- Only meshes in the band use the new shaders `vs_manyfade`, `fs_litfade` and `fs_prepassfade`. All others keep the shaders without `discard`.
- Measured on a tree of DetailTests: the switch changed the picture by 0.118 (mean of 255) in one step. Now it is spread over the band, and no step of 1 % of the distance changes more than 0.04, the same as before the band.
- Cost on the Forest level at 1280 x 720, three runs for each: about 0.1 ms of GPU time, and with 10,000 trees up to 0.3 ms on Vulkan. That is near the noise of the measurement.
- New check in DetailTests on three APIs: only the mesh, then both without holes, then only the impostor.

## 2026-12-23 (92) — Less graphics memory for impostors

- An impostor had four maps of 5.8 MB each. For an object without a surface, occlusion or emission texture, two of them were only white. These maps are now not made, and one white pixel takes their place.
- Measured on the Forest level at 1080p, all render targets together:

| Render targets, MB | Before | After |
|---|---|---|
| Direct3D 11 and OpenGL | 115 | 80 |
| Vulkan | 131 | 90 |

- The frame time is the same. All 57 reference pictures of DetailTests are the same byte for byte on the three APIs.
- New check in DetailTests: an object with white textures looks the same as an object without them.
- Tried and left out: pictures in BC7 blocks, made while the level loads. On the Forest level this saves 17 MB (27 to 10), but loading takes 0.27 s instead of 0.06 s, and the ground texture changes a little (40.6 dB). It pays off only for games with many large pictures, and then the blocks must be made at export.

## 2026-12-23 (91) — Faster terrain and shadows

- Terrain is now in fixed vertex buffers. Before, it was in dynamic ones. bgfx makes those with `D3D11_USAGE_DYNAMIC`, so on Direct3D 11 the graphics card read the terrain from the memory of the CPU in each draw, also for each shadow map. A changed part of the terrain gets a new buffer.
- Shadow maps are now only a depth picture. Before, a pixel shader also wrote the same number to a color picture. `fs_depth` is gone.
- Measured: 1080p, RTX 3050, the synthetic forest of DetailTests (1,000 trees and rocks on terrain). The timer of each view (`BGFX_DEBUG_PROFILER`) is on, and 2 point lamps and 2 spots give 14 lamp maps.

| Graphics card, ms | Before | After |
|---|---|---|
| Direct3D 11, full frame | 2.15 | 1.35 |
| Direct3D 11, full frame, 4 lamps | 3.70 | 1.68 |
| Direct3D 11, all shadows, 4 lamps | 1.59 | 0.31 |
| Vulkan, all shadows, 4 lamps | 0.51 | 0.41 |
| OpenGL, all shadows, 4 lamps | 0.31 | 0.25 |

- The Forest level draws plants and not much ground, so it gains less. All its shadows on Direct3D 11: 0.50 to 0.41 ms.
- Passed: all 11 CTest cases, TestStudio, TestDeveloper, TestExport, TestRegions, TestWeather, TestCharacter. The 57 pictures of the Forest test on three graphics APIs have the same bytes as before.
- Not done: lamp maps are still drawn again in each frame. At 0.01 to 0.02 ms for each map this is not worth a cache now. Meshes from `updateMesh` stay dynamic, so on Direct3D 11 they have the cost that terrain had.

## 2026-12-23 (90) — Smaller exported games

- `data.pack` is now compressed with Deflate (miniz, from bimg, MIT license). A file that would not become 10% smaller stays as it is. The format is `AQUAPAK2`. An older exported game has its own program, so it still works. `Scripts/Unpack.ps1` reads the new format only.
- An export copies only the parts of the C++ runtime that `Player.exe` names. `concrt140.dll`, `msvcp140_1.dll`, `msvcp140_atomic_wait.dll` and `msvcp140_codecvt_ids.dll` are not used by it.
- Measured: the pack of a small game: 900 to 229 KB. The full game folder: 8.9 to 7.8 MB. The pack of the Forest level: 7.6 to 6.2 MB, because its models contain PNG pictures.
- To read all files of the Forest pack takes 16 ms, 10 ms as loose files. To write it takes 0.3 s.
- Passed: all 11 CTest cases, TestExport, TestLevels, TestRegions, TestCutscene, TestCharacter, TestWeather, TestCreate, TestParents, TestStudio, TestDeveloper. The core test also reads a damaged pack, which is refused. An exported Forest game looked right.
- TestParents failed once while three other suites ran at the same time: the camera of one game was turned. It passed twice alone. The likely cause is mouse movement that reached the window. Run it alone.
- Not done: smaller pictures (such as BC7 or KTX2), and a check that finds each damaged byte. Most of a small game is the program itself, 6.5 MB.

## 2026-12-23 (89) — Hills hide what is behind them

- Terrain now hides objects, plants, characters and its own far parts. `underTerrain` makes a mesh of 32 x 32 squares that is nowhere above the field, so it hides nothing that the camera can see. It is made again when the heights change.
- It works when the camera is above the field and inside its edges. A field with less than 3 m between its lowest and highest point is skipped, because it hides too little.
- Characters and terrain parts can now also be left out behind walls. Before, only fixed objects and plants were.
- Measured: 1080p, RTX 3050, Direct3D 11, hills of 50 m on a field of 400 m, three camera places. With 1,500 detailed objects: 7.3 to 4.1, 5.5 to 3.6 and 4.1 to 2.5 ms on the graphics card. With 3,586 plants: 12.2 to 8.5, 8.6 to 6.0 and 5.9 to 3.5 ms. The CPU needs 0.4 to 0.7 ms more. Flat land costs nothing more.
- Passed: all 11 CTest cases, TestStudio, TestDeveloper, TestExport, TestRegions, TestWeather, TestCharacter. The core test compares the mesh with fields of three sizes. The GPU test compares pictures with and without hiding from 24 places on three graphics APIs: no pixel differs.
- The detail test now turns hiding off for its synthetic forest. It compares the number of objects at different detail levels, and the hills hide more trees at full detail.
- Not done: shadows of hidden objects are still drawn. A camera outside the edges of a field gets no hiding from that field.

## 2026-12-23 (88) — Far characters use fewer triangles

- A character from a glTF file now gets simpler versions, as other models do. The renderer selects one from the size on the screen. The `detail` setting also applies to characters.
- `withDetail` can now get a point for each vertex that it moves with. For a character this is the middle of its bones (`boneCenters`). Vertices of different bones then stay apart, so an arm does not join the body. Without this, a simple version was wrong by up to 18 cm in a moving pose. With it: 7 cm for the simplest version, 3.5 cm for the first.
- A moving pose shows more error than the pose at rest, up to 2.6 times in the test character. The renderer counts three times the error. The core test checks this limit with the walk and wave clips.
- A job makes the simpler versions. Until it is ready, the full mesh is drawn. On the main thread it took 40 ms for 22,000 triangles.
- Measured: 200 walking characters of 22,000 triangles, 1080p, RTX 3050. Triangles: 4.04 to 0.21 million. Graphics card, Direct3D 11: 17.8 to 3.6 ms. Vulkan: 16.7 to 1.6 ms. OpenGL: 17.5 to 3.3 ms. CPU time did not change. With the small test character (916 triangles) there is almost no gain: 3.5 to 3.4 ms.
- Passed: all 11 CTest cases, TestCharacter, TestCutscene, TestStudio, TestDeveloper, TestExport, TestLevels. 20 characters at different distances in AQUA looked right.
- Not done: no soft change between versions. A character outside the picture casts its shadow with all its triangles. A mesh that the CPU bends always has all its triangles.

## 2026-12-23 (87) — Characters bend on the graphics card

- The GPU now moves the vertices of characters from glTF files. `Lighting::setSkin` uploads a mesh and its weights once. `Lighting::poseMesh` sends only the bones of each frame. Before, the CPU moved each vertex and uploaded the whole mesh in each frame.
- Measured: 50 walking characters of 916 triangles, 1080p, RTX 3050, Direct3D 11. To move them: 3.66 to 0.20 ms. All CPU work of the frame: 5.3 to 1.1 ms. Graphics card: 3.3 to 1.2 ms. The CPU numbers of Vulkan and OpenGL are similar. The graphics card time on Vulkan went from 1.3 to 1.2 ms, and on OpenGL from 1.2 to 1.6 ms.
- The CPU still moves a mesh while one of its shapes is active, such as a face that talks, and a mesh with more than 128 bones.
- The box around a character for culling is now made from its bones. It can be larger than the character, never smaller.
- Passed: all 11 CTest cases. The GPU test draws a character both ways on three graphics APIs: no pixel differs, also not in the shadow. Also TestCharacter, TestCutscene, TestStudio, TestDeveloper, TestExport, TestFeatures. Six characters in AQUA looked right.
- Not done: many equal characters in one draw, shapes on the GPU, fewer triangles for characters that are far away. Characters from text clips (`Skeleton`) still use the CPU.

## 2026-12-23 (86) — Leave out hidden objects

- Detailed objects behind large simple ones are left out of the picture. `Runtime/src/occlusion.cpp` draws the walls into a depth picture on the CPU, 8 x 8 pixels in a cell with a bit for each pixel. The idea is from "Masked Software Occlusion Culling" (Hasselgren, Andersson, Akenine-Moller, 2016). The code is our own, and no library was added.
- Measured: 1080p, RTX 3050, 100 houses and 2,000 props of 5,000 triangles, 1,577 objects in view. Graphics card: 8.1 to 3.0 ms on Direct3D 11, 8.0 to 3.1 on Vulkan, 8.6 to 3.5 on OpenGL. The CPU needs 0.5 ms more. Props with few triangles, and an open field: no change, because the engine does not test there.
- The first version tested every object and was slower in each scene (1.0 to 1.4 ms more CPU time). So only objects with 500 triangles or more are tested, and only when there are 300,000 triangles to test.
- Note for measurements: bgfx gives GPU times on Direct3D 11 more than 20 frames late. After a change, wait 60 frames.
- Passed: all 11 CTest cases. The core test checks 4,800 boxes in 60 scenes with a ray through each pixel: no box that shows was called hidden, and 82% of the hidden boxes were found. The GPU test has identical pictures with it on and off. Also TestStudio, TestDeveloper, TestCreate, TestExport, TestWeather, TestLevels, TestRegions, TestCharacter.
- Not done: terrain and detailed meshes that hide things, shadow maps.

## 2026-12-23 (85) — Lamps on objects

- New component **Lamp**: a point, spot or sun light that sits on an object and moves with it, also in clones and prefabs. It goes out with a hidden object, and with a channel. A script can change it: `world->set(object, "Lamp", "intensity", 5)`.
- A picture has at most 16 lights. The lights of the scene come first, then the lamps nearest to the camera. A scene can have more lamps than that.
- A light from a glTF file is now an object with a Lamp. This replaces `importLights` of log 84, which put the lights in the scene.
- **Lights** in Overlays also shows the lamps.
- Passed: core, features, GPU tests on three graphics APIs (a lamp lights the picture as a scene light does; the nearest of 20 stays), TestStudio, TestDeveloper, TestCreate, TestExport, TestAssets, TestCharacter, TestWeather, TestParents. A moving spot with a shadow looked right in Play and in an exported game.
- Not done: lamps have no fade when a channel changes, lights on animated bones, lamps in the previews of prefabs.

## 2026-12-23 (84) — Lights and cameras from glTF

- `importLights` reads the point, spot and directional lights of a glTF file (KHR_lights_punctual), and AQUA adds them to the scene. For files from Blender, the strength is divided by 683 lumens for each watt.
- A camera of the file is an object that looks along its +Z, also in a file with a character. New in AQUA: **Look from here** in the menu of the hierarchy, and the command `lookfrom`.
- Fixed: the command `spawn` moved only the first part of a file with more parts. Such a file now stays where it was made.
- Fixed: the GPU tests of the graphics APIs wrote the same `reload-check.ppm` at the same time. That was the failure that log 82 left open. Now 12 of 12 runs pass with all three at the same time.
- Passed: core, features, GPU tests, TestStudio, TestDeveloper, TestCreate, TestExport, TestAssets, TestCharacter, TestCutscene. A scene from Blender 5.1 with a point light, a spot light and a camera looks the same in AQUA and in Cycles. For that picture, the colors of the lights were written into the file by hand, because Blender had exported white.
- Not done: the view angle of a camera, lights that follow objects, area lights (glTF has none).

## 2026-12-23 (83) — Tracks in the snow

- The feet of the player, dynamic bodies and bodies that components move leave marks in the snow of **Weather**. Scripts can call `world->track(from, to, radius)`.
- `Tracks` in `studio.hpp` is a map of 64 x 64 m around the player with cells of 6 cm. Each cell has a depth and a height, so a mark on the ground does not show on a table over it. The map goes to the graphics card in tiles, and only the tiles that changed.
- New snow fills the marks. A full snowfall needs 60 seconds for the deepest one.
- `Air::tracks` brings the map to `Lighting`, so the programs that call `Lighting::air` need no change.
- Cost with 1920 x 1080 on an RTX 3050, Direct3D 11: 0.02 ms on the graphics card.
- Passed: core, features, GPU tests on Direct3D 11, Vulkan and OpenGL, TestWeather, TestStudio, TestExport, TestDeveloper, TestLevels. Looked at footprints, a crate that slides and a ball that rolls in an exported game.
- Not done: marks are not saved and are gone farther than 32 m from the player. Characters without a body leave none, except from a script. 2D levels have none.

## 2026-12-23 (82) — Clouds throw shadows

- The clouds of **Weather** throw soft shadows that move over the ground and all objects. The ground reads the same noise as the sky, in the direction of the sun, so it is dark exactly where a cloud covers the sun. The noise is in `Runtime/shaders/clouds.sh`.
- The clouds are now 100 m wide pieces at a fixed place in the world. Before, they went along with the player.
- `clouds` no longer makes all sunlight weaker. The shadow does that: it takes 65 % of the sunlight.
- The shadow leaves out the two finest layers of the noise. That made it 0.07 ms in place of 0.4 ms (1920 x 1080, RTX 3050, Direct3D 11, half of the picture is ground).
- Passed: core, GPU tests on Direct3D 11, Vulkan and OpenGL, TestWeather, TestStudio, TestExport, TestDeveloper. The GPU test compares the ground with the sky at 24 places.
- Open: the OpenGL GPU test failed one time during this work, and passed 25 of 25 times at the end. The cause is not known.
- Not done: no shadows on smoke, pictures and fog.

## 2026-12-23 (81) — The controller vibrates

- New component **Rumble**, and `world->rumble(strong, weak)` for scripts. In each step the strongest request counts.
- `Runtime/host/rumble.hpp` gives it to all controllers with XInput. It loads the file of Windows by name, so there is no new library. It does not ask again for 2 seconds for a controller that is not there, because that is slow.
- Exported games: a new slider **Vibration** in Settings, also for a Slider with the name `setting.vibration`. Nothing vibrates while the player uses the keys, in the menu, or in a test.
- The lever in the example level Keys has a Rumble.
- Passed: core and features tests, TestFeatures for Keys and Settings, TestExport, TestStudio, TestCreate, TestDeveloper, TestLevels, TestColliders. Looked at the Settings menu.
- Not tested: a real controller. None was connected.

## 2026-12-23 (80) — The games have a folder of their own

- By Olle's decision, this repository has only the engine and the editor. Moved to `D:\Github\Engine-My-Games`: Highland, Slipline, Emberline, Firstlight, Canopy, Breakwater, Flux Run, My Project and My Project 1, with their launchers, guides, tests and saved games. All 544 files with progress and results are the same as before.
- `Projects/Examples` stays: its levels are the tests of the engine's features. `Forest.aqua` stays too, because it opens a sample of the engine.
- `examples.cmake` includes `Engine-My-Games/Games.cmake` when that folder is there. `GAME_FOLDER` tells each C++ game where its files are.
- AQUA has the Highland road as a window, so the four headers of the road are in `Studio/highland`. The game uses them from there.
- TestCampaign, TestDirector and TestLaunch use a small course in `Scripts/Data/Flux Run`.
- Passed: both builds, TestWorld, TestSlipline, TestEmberline, TestFirstlight, TestCanopy, TestLaunch, TestCampaign, TestDirector and TestShooter. Breakwater, Flux Run and Canopy opened from the new folder.
- Not tested: a build of the engine without the folder of the games.

## 2026-12-23 (79) — One packed file for a game

- An exported game has `data.pack` and no folder `data`. `readFile` is now the one place where the engine reads levels, models, pictures, sounds, clips, stories, state graphs and shaders. It looks in the open pack first.
- The Player opens the pack and gives it the name of the old folder, so levels and saved games did not change. Capital letters in names do not matter, as in a Windows folder.
- MP3, M4A and FLAC are now decoded from memory. OBJ, glTF and pictures too.
- A cut or damaged pack is refused with a message. `Scripts/Unpack.ps1` takes the files out.
- Passed: core, features and GPU tests, TestExport, TestLevels, TestRegions, TestCutscene, TestCharacter, TestAssets and TestStudio. The games ran on Direct3D 11, Vulkan and OpenGL.
- Not measured: the time to start a large game.

## 2026-12-23 (78) — Scripts load while AQUA is open

- **Before:** the scripts were a part of AQUA.exe, so a change closed AQUA, built it and opened it again.
- **Now:** `build/GameScripts.dll` has the scripts. AQUA loads a copy of it at the start and after each build. The scripts call the engine in AQUA.exe, so there is one engine and one list of types. `Studio/exports.cmake` chooses the 823 engine functions that AQUA.exe shares. It uses `cmake -E __create_def`, which CMake has for its own use, so look here first if a new CMake breaks the build.
- `keepComponents` forgets the types of the old file before it goes away. The swap waits until play stops.
- Exported games still have the scripts in the program. Each script build also makes `Player.exe`, so an export has the same scripts.
- A build after a change in one script takes 6 seconds, from the click to the new files.
- Passed: `Scripts/TestScripts.ps1` (new script, a change during play, an error), a real build while AQUA was open, core and features tests, TestDeveloper, TestStudio, TestCreate, TestLaunch, TestExport, TestColliders.
- Not tested: a click on Build scripts with the real build in one run (the test uses ready files), and the question to close AQUA after a change in the engine.
- Known: if AQUA crashes, a copy of the scripts (60 KB) stays in the temporary folder.

## 2026-12-23 (77) — Wave while walking

- **Engine.** `Motion::parts` play a clip over the others for one bone and those below it. They blend in and out, and the clip for the whole body goes on. `Components::cover` has a `bone`, and `Components::bones` gives the names.
- A bone without keys in the clip keeps the pose of the body. For the whole body it goes back to rest, as before.
- **Fixed.** The characters in the example levels States and Navigation walked backwards, because their meshes did not have the half turn that import gives.
- **AQUA.** The component Clip has a list of bones. **Whole body** is the first choice, and old levels have that.
- The sample `walker.glb` has a new clip `wave`, with keys for one arm. The clips idle and walk did not change. New example level `Wave`.
- Passed: core, features and GPU tests; TestFeatures Wave, Faces, Ragdoll, States and Navigation; TestCharacter, TestCutscene, TestStudio.
- Not tested: a character from another tool, and two Clips on bones where one is below the other. There, the one that began last wins.

## 2026-12-23 (76) — Faces that move

- **Import.** glTF morph targets come in as shapes with their names, also from a file without bones and from sparse data. Such a mesh is now part of a character: it gets an object at the top and Animate. Levels that have the mesh from before still load and do not change.
- **Clips.** A clip can move shapes, and they blend like bones. Compared with the import of Godot 4.5 (MIT): the same start weights and names. No code was copied.
- **Shape.** The component sets one shape by name, always or while a channel is on. Scripts use `world->shape`.
- **Ragdoll.** It looks for the nearest object that moves the bones, so a Shape on a mesh does not hide the clip above it.
- New sample `Runtime/assets/face.glb`, made by `make_face.py`, and the example level `Faces`.
- Passed: core test; TestFeatures Faces (mouse, export, three graphics APIs), Ragdoll and States; the features and GPU tests; TestCharacter, TestCutscene, TestStudio.
- Not tested: a model from Blender or another tool, a model with bones and shapes in one mesh, and the speed with many faces.

## 2026-12-23 (75) — A state graph for characters

- **Engine.** `StateGraph` in `engine/states.hpp` is a `.states` text file with states and ways between them. The component StateGraph runs it. A wrong file, an unknown clip, or Walk on the same object gives an error in the Console.
- **From Godot.** The rules follow `AnimationNodeStateMachine` of Godot 4.5 (MIT), named in the file: more than one way in one step until one that blends, never twice through the same state, and a way at the end begins its blend before the end. The code is written for our components. Different from Godot: conditions are a list to choose from and not text, there is **Any state**, a way can go during a blend, and a clip that repeats also has an end in each round. Left out: groups, travel to a state, curves for the blend.
- **AQUA.** **Tools > State graph**. A new graph takes over the values of Walk. The canvas and the undo of the Story window are now in `Studio/graph.inl`, and both windows use them.
- Walk, Clip and StateGraph share how they measure the speed and the time in the air.
- Example level `States`.
- Passed: core test; TestFeatures States and Story (mouse, export, three graphics APIs); TestCharacter, TestCutscene, TestCreate, TestStudio, TestDeveloper. Looked at in AQUA: a new graph from Walk, both kinds of pull, the frame of the state that plays.
- Not tested: characters with real run, jump and landing clips, because our test character has only two clips. Not looked at: the player's character while it runs and jumps.

## 2026-12-23 (74) — Snow that lies on the ground

- `Air::white` grows in 60 seconds of full snow and falls in 120 seconds, or 30 in rain. The lit shader puts snow on what faces up and lies open: objects, terrain, grass, trees and far pictures of trees. It uses the map from above and the same rules as wet surfaces.
- Graphics card, 1920 x 1080, RTX 3050 OEM, Direct3D 11, the level Street in full snow, 4 runs each: about 0.15 ms (1.11 to 1.27 ms).
- Passed: core test (it grows and melts), GPU tests on three graphics APIs (patches, a whole cover, nothing below a roof), the forest and detail tests before a last change to the color and the patches, TestStudio, TestWeather (rain).
- Looked at in AQUA: the street in patches, full cover and evening; a copy of the level Canopy with patches, full snow, full snow from above, and rain.
- Not looked at: melting in a running game. Not measured: the cost in a forest.

## 2026-12-23 (73) — Wet surfaces

- Rain makes objects, terrain and far pictures of trees wet. Rough things get darker, all get smoother, and flat ground gets pools that mirror the sky and the lamps. `Air::wet` grows in 10 seconds of full rain and falls in 60 seconds. A level that begins with rain begins wet.
- What lies below a roof stays dry. This uses the depth map from above that the rain already had, so there is no new pass while it rains. While things dry after the rain, that map is still drawn.
- The map covers 20 m around the camera. Outside it, all counts as open, also floors in buildings.
- Darker and smoother follows the idea in Sebastien Lagarde's articles about wet surfaces. The code is our own.
- Graphics card, 1920 x 1080, RTX 3050 OEM, Direct3D 11, the level Street, 3 runs each: about 0.06 ms in rain (1.12 to 1.19 ms), no measurable change without rain.
- Passed: all 11 CTest cases, of which the 3 GPU cases ran again after a last change to the edge of the pools; TestWeather in AQUA and in an exported game on three graphics APIs; TestStudio. Day and evening were looked at in AQUA.
- Not looked at: terrain and far trees in the rain, and drying after the rain in a game.

## 2026-12-23 (72) — Clouds

- **Weather** has the field `clouds`, 0 to 1. They move and change with the wind, take the color of the sun and the sky, and hide the sun, the moon and the stars. Old levels have 0 and look the same.
- The sky shader draws them from layers of noise on a flat plane. The code is our own, except the short hash function, which is the known one by Dave Hoskins (MIT).
- Cost at 1920 x 1080 on an RTX 3050 OEM, Direct3D 11, clouds 0.5: 0.24 ms (4 runs each, 0.96 to 1.20 ms for the whole picture). Nothing without clouds.
- Passed: core test, GPU tests on three graphics APIs (more clouds cover more, they move, nothing below the horizon changes), TestWeather with clouds in AQUA and in an exported game, TestStudio. Day, evening, full cover and night were looked at in AQUA.
- Left: no shadows on the ground, not in reflections, and not in a view without perspective.

## 2026-12-23 (71) — A hint for the key

- **Text of Press.** Near the object, the player sees what the key does, such as "E: Open the door". It shows the key or controller button that the player uses. Only the nearest object shows its text, a Press for everywhere comes last, and a cutscene hides it.
- **Scripts.** `world->hint(Act::Use, "Open", distance)` in each step does the same.
- It uses the loose controls that stories use. `part()` moved from the story to `interface.hpp`.
- Passed: core test (key name, nearest, everywhere, nobody near), TestFeatures for Keys, Settings and Story, TestStudio. The hint was looked at in AQUA and in an exported game.
- Not tested: the name of a controller button in the hint, and the hint in a 2D level.

## 2026-12-23 (70) — Levels react to keys

- **Press.** A component that turns a channel on when the player presses Use or Attack near its object, or everywhere. It holds the channel while the key is down, or until the next press. With Move, Clip, Cutscene and the others, a door, a lever or an attack needs no script.
- **Keys.** Use is E or X on the controller. Attack is the left mouse button or the right trigger. Players can change both in the Controls menu of an exported game. The mouse buttons are new names in `Controls.txt`.
- **AQUA.** **Play** also walks from the Player start when a 3D level has a Press, as it did for a story.
- **Scripts.** `world->held(Act::Use)`.
- Fixed in the tests: `TestFeatures.ps1 -Only` with an unknown name passed without a test. It now fails.
- Passed: core test, TestFeatures for the new level Keys (keys and mouse in exported games on three graphics APIs, and E in AQUA), Settings and Story, TestLevels, TestExport, TestStudio, TestDeveloper.
- Not tested: a real controller, a click that becomes a new key in the Controls menu, and Attack with the mouse in AQUA.
- Left: the game shows no hint such as "E: open" at the object.

## 2026-12-23 (69) — More states for characters

- **Clip.** A component that plays a clip over those of Walk or Animate: while a channel is on, or when the player rises, falls or lands. An object can have several. The lowest active one wins, and then Walk or Animate continues. It works as SpriteAnimation does in 2D, so there is no separate graph editor.
- **For scripts.** `world->cover()` plays a clip over the others for one step. `world->clipLength()` gives the seconds of a clip.
- **Inspector.** Walk shows the names of the clips, and None, in place of numbers.
- Passed: core test (one time to the end, with the channel on and off, rise, fall, land, order, wrong values), TestCharacter, TestCutscene and TestStudio. The other suites did not run, because nothing they cover changed.
- Not tested: a character with real fall or landing clips. The sample character only has idle and walk.

## 2026-12-23 (68) — The 33 FPS limit: found and removed

**Status: closed.** Do not search for this limit again. Older entries that call the cause unknown are out of date. The FPS below are from 2026-12-23, so do not compare new results with them. For the current speed, see [Triangle-rendering](Triangle-rendering/README.md).

- Cause: `WaitForInputIdle(GetCurrentProcess(), 16)` in the window loop of bgfx's example code (`examples/common/entry/entry_windows.cpp`). The render thread called it one time per frame. It returns immediately when Windows sees the process as idle. If not, it waits for the full 16 ms. AQUA, the Player, the games and Canopy all use this loop.
- Why 33 FPS: the default Windows timer ticks each 15.6 ms, so a wait of 16 ms takes two ticks, about 31 ms. With a 1 ms timer it takes 16 ms, which gives 60 FPS.
- Why only sometimes: Windows decides the state when the window starts. Windows without focus, and windows that lose the focus to another new window, stay "not idle" most often. The same start can give both results. A resize or a new focus can release it, also in the middle of a run. What exactly in Windows decides this is not known.
- Evidence: a stack sample of an unmodified Canopy.exe in a limited run shows the render thread in this call. That run had 33.8 and 33.9 FPS in two stages, then became free and had 171 and 131. In a small copy of the loop with 4 ms of work, all 9 "not idle" windows took 31.2 ms per frame with the call. The 18 windows without the call took 4.0 ms, also the one that was "not idle".
- One change at a time, with a forced wait of the same length at 1920 x 1080: profiler off is still 33 FPS. Direct3D 12 is also 32 FPS and Vulkan 59. `timeBeginPeriod(1)` gave 60 FPS only in the first stage, then 33. So the timer, the profiler, the driver, Reflex and Present are not the cause.
- The GPU time of a limited run (about 30 ms) was wrong on Direct3D 11: it includes the wait. Direct3D 12 reported 4.3 ms for the same wait.
- Fix: the call is gone. `bgfx::renderFrame()` already waits for the next frame, so the loop does not spin.
- `Scripts/TestCanopy.ps1` fails when Canopy.exe contains this call. It fails with the old program. The FPS limits of the check did not change.
- Verified on an RTX 3050 OEM, Direct3D 11, 10,000 trees, 10 starts per size (hidden, normal and without focus, resize after 0.45 or 2 s): 0 of 30 runs limited. Before, 4 of 10 at 2560 x 1440.

| Size | FPS | 1% low | p95 ms | p99 ms | GPU ms | GPU use |
|---|---|---|---|---|---|---|
| 1280 x 720 | 310.4 | 235.3 | 3.51 | 3.73 | 3.04 | 87% |
| 1920 x 1080 | 181.8 | 149.9 | 5.92 | 6.16 | 5.32 | 90% |
| 2560 x 1440 | 118.6 | 98.0 | 8.85 | 9.46 | 8.25 | 92% |

- Also passed: Canopy on Direct3D 12, Vulkan and OpenGL, TestStudio, TestDeveloper, TestExport, TestSwitch, TestCanopy and CTest.
- Export games again to get the fix: an exported game keeps its old Player.exe.

## 2026-12-23 (67) — Canopy at 1920 x 1080, and a stricter check for limited runs

- `Scripts/TestCanopy.ps1` also fails when Grove is less than 1.05 times as fast as Canopy. One run at 33 FPS passed before, because its last stage stalled. In 153 stored runs, limited runs reached a ratio of 1.04 and sound runs start at 1.06.
- Direct3D 11, 1920 x 1080, RTX 3050 OEM, three valid runs each in turns. Average FPS with the forest meshes from before 98dedea and with the current code: Grove 141 to 231, Woodland 128 to 207, Canopy (10,000 trees) 116 to 185, Full mesh 66 to 130.
- **Solved later, see entry 68: `WaitForInputIdle` in the window loop, removed.** Written before that: not solved: the runs near 33 FPS on Direct3D 11. They did not occur in this test, so the cause is not proven. The old logs show a 60 FPS limit that waits with the 15.6 ms Windows timer (two ticks give 33 FPS, a 1 ms timer gave 60). It also occurs without a window, and one run became free in its last stage.
- These did not cause it in tests: no focus, a covered window, efficiency mode, low priority, a simulated idle user, a second 3D program. The NVIDIA settings have no frame limit.

## 2026-12-23 (66) — Less work for each frame in large levels

- `gather` in `src/lighting.cpp` compares the sphere around an object with the camera, the sun cascades and the reach of each shadow lamp before the exact box test. `radiusOf` gives that sphere, also for skewed objects in stretched groups.
- `drawColor` visits only terrain, changing meshes and meshes that still load (`others`), not each object of the level two times per frame.
- CTest now also runs `DetailTests` with `Forest.level` on each graphics API (`forest-d3d11`, `forest-vk`, `forest-gl`, about 4 seconds each). The short run did not find wrong shadow levels or wrong grass data.
- Measured with 8,000 boxes and spheres at 1280 x 720 on Direct3D 11, middle of 299 frames, old and new in turns, two times: 2.6 to 1.8 ms CPU for each frame, and 4.9 to 2.4 ms with two shadow lamps. The levels of the games were already below 0.3 ms.
- Verified: 19 forest pictures and the two measured pictures are identical before and after. A new RenderTests check for a skewed box at the edge of the view fails with a simple radius. CoreTests, FeatureTests, RenderTests and DetailTests on three graphics APIs, TestStudio, TestDeveloper, TestWeather and TestAssets.

## 2026-12-23 (65) — Cylinders roll again

- The drawn cylinder went from 48 to 20 sides, and its physics body used the same points. It stayed still on slopes of 5 to 12 degrees. A `@cylinder` with equal X and Z scale now gets Jolt's round `CylinderShape` (`primaryShape` in `src/physics.cpp`). With unequal scales, or with the collision shape set to Hull, it still uses the drawn points.
- Core test: a lying cylinder rolls down 5 degrees. It fails without the change.

## 2026-12-22 (64) — Tool windows in the new look

- All tool windows follow the page Tools of the Figma file: Story, Animator, Cutscene, Tiles, Terrain, Scripts, Physics debugger, Asset inspector, Command line, Performance, Scene report, Pixel art, Campaign and sound, Match Designer and Highland.
- Tiles, Scripts, Physics debugger and Asset inspector now open as a tab beside the Inspector. Story, Animator and Cutscene float over the bottom panels and stay inside the window at 150%.
- `look.inl` has the shared parts: `flow` and `atRight` wrap a toolbar, `axes` is the row of three numbers that the Inspector also uses, and `listRow`, `headTrash`, `hint` and `tableHead`.
- New: the right mouse button makes pixels clear in Pixel art, the Asset inspector shows which objects of the level use a file, and the campaign shows a picture of each level and of its menu. A picture is new after each save of the level.
- Performance puts the long tables last. **Back to normal** sets the detail and the textures back.
- `--clicks` has the step `right:<mark>`.
- A review found that a cutscene's length was hidden while an entry was selected, that "Used by" selected the first object with a name, and that a damaged file showed as one without references. These are fixed. TestDeveloper checks the first two.
- Passed: TestStudio, TestTabs, TestParents, TestColliders, TestDeveloper, TestCreate (new: the right mouse button), TestRecovery, TestWeather, TestLaunch, TestAssets, TestDirector, TestCampaign, TestShooter, and TestFeatures for Story and Platformer. A picture of each window was inspected at 100%, and of Story, Cutscene and Campaign at 150%.
- Not done: the play screens of the design. Story, Animator and Cutscene are not docked tabs, because one tab across both bottom panels would move the panels of the user.

## 2026-12-22 (63) — Hub, dialogs and menus in the new look

- `Studio/hub.inl` holds the hub, moved out of `main.cpp`: top bar, banner, list with pictures, empty list, search without a result, and New project with a picture for each template.
- The pictures are real. AQUA loads the first level of each project on a worker and draws it with the renderer that already makes the previews in Content. Nothing is written to the project, and a project is not opened for it. In a test with four projects, all pictures were ready after about 0.7 seconds.
- `look.inl` has two new helpers. `Menu` opens below its button and gives its rows the space of the design. `Dialog` has the title bar, the X and the answers at the right end. All menus and all seven dialogs use them.
- The X and Esc of a dialog do the same as Cancel. Recover autosave has no X and no Cancel, because Discard deletes the file.
- A long folder pushed Create out of New project. TestStudio found this at 125%. The answers now keep their place.
- `Studio.cmake` compiles the editor with `/bigobj`: `main.cpp` includes the whole editor and passed the limit of a normal object file.
- Passed: TestStudio (new: the hub draws a project, also with a missing project in the list), TestTabs, TestParents, TestColliders, TestDeveloper, TestCreate, TestRecovery, TestWeather, TestLaunch, TestAssets, and TestFeatures for Platformer, which also makes the three 2D projects. The hub was inspected at 100% and 150%, and on OpenGL.
- Not done: the tool windows and the play screens still have their old layouts. The hub shows 2D or 3D for the first level only.

## 2026-12-22 (62) — Return to the hub, and the new look of the main editor

- When you open or create a project in the hub, the X of the window closes the project and shows the hub. AQUA asks about each tab with unsaved changes. Cancel keeps the project open. A project from `--project` or a double-click closes AQUA as before. TestStudio covers Save, Don't save and Cancel with two changed tabs.
- The main editor follows the Figma file "AQUA Editor UI": top bar, scene tabs, view bar, object list, Inspector, Content, Console and status bar.
- `Studio/icons.hpp` holds the line icons as paths from the Figma file. `Studio/look.inl` draws them, and holds the shared buttons, rows, sliders, check boxes and section headers. No font or library was added. The heavier letters are the same Roboto file, drawn darker.
- 100% now means letters of 13 pixels, as in the design. Earlier it was 15.
- Prefab actions are in the menu beside the object's name. Save as material and Detach are in the menu of the Material header. PBR maps is a section.
- Log, Profiler and Issues are pages: one shows at a time.
- A section header must not add an item before `CollapsingHeader`, because that takes the `SetNextItemOpen` of the caller. TestColliders found this.
- Passed: TestStudio, TestTabs, TestParents, TestColliders, TestDeveloper, TestCreate, TestRecovery, TestWeather and TestLaunch. Pictures at 100%, 150% and in the big view were inspected.
- Not done: the hub, tool windows, dialogs and menus have the new colors and text size, but not their new layouts. The arrow of a list box and the red, green and blue marks of a color are still those of Dear ImGui.

## 2026-12-22 (61) — Story editor

**Tools > Story** edits a graph of steps, in the way of articy, and games run it.

- **File.** `.story` is a text file with steps and ways between them (`engine/story.hpp`). A wrong file gives an error and is never written over. Steps name objects, as Agent and cutscenes do.
- **Component.** Story runs the graph to the next step that waits. The place in the graph is a kept number (`story <object>`) and is also in the saved state of the component. A graph that never waits stops with an error.
- **Screen.** Dialogue and goals are controls of `Interface`, so the mouse, the keys and a gamepad work in AQUA and in games without new code there. New for that: `Behaviour::screen()` gives controls that belong to no object (`Control::loose`).
- **AQUA.** Our own canvas with ImGui draw lists, without a new library: add, move, connect, delete, zoom, undo, problems in red, and the running step in yellow. Objects and new places are chosen in the 3D or 2D view, and goals show there as rings. The code is in `Studio/story.inl`.
- **Play.** A 3D level with a Story starts with the player at **Player start**. Space also accepts in menus in AQUA, as in games.
- **Tests.** `Runtime/tests/features.cpp`: the file, wrong files, dialogue, an answer, a goal, a checkpoint, saving in the middle, `once`, an endless graph. `Scripts/TestFeatures.ps1`: the level Story is edited with the mouse (a new place, a new step, words, undo), and the exported game is played to the end with the keys and with the mouse.
- Verified: feature and core tests, RenderTests and DetailTests on three graphics APIs, the 15 suites of AQUA, TestColliders, and the ten example levels. The Story window, dialogue, goals and rings were looked at in pictures. A connection was pulled from pin to step with simulated input.
- Not verified: a person using the window or a gamepad, pulling a connection with a real mouse, stories inside a Region, and very large graphs.
- Known limits: no voice file or portrait for a line, no translations, no step to another level, no notes or groups in the graph, one step selected at a time. A renamed object must be chosen again.

## 2026-12-22 (60) — 2D games

**New project** now begins with the choice of a 3D or a 2D game. A 2D level is a normal level with one more optional section, `PLANE` (1: from the side, 2: from above). So undo, prefabs, components, scripts, menus, saving and export are the same code.

- **Pictures.** Sprite and Tiles take the place of the object's model. `Lighting::sprites` draws them by layer, one instanced draw for each run of the same sheet. A 2D view has no perspective (`Camera::ortho`), sky, ambient occlusion or tone curve, so a picture keeps its colors.
- **Tiles.** `TileMap` (`engine/flat.hpp`) keeps the map in the text of the component, up to 262,144 cells. Physics joins solid cells to large boxes, so a body does not catch on the seams.
- **Physics.** Jolt, with dynamic bodies held in the plane. From above there is no gravity.
- **Player.** `FlatPlayer` is used by AQUA and by games: short and high jumps, double jumps, and a jump shortly after an edge or shortly before the ground.
- **AQUA.** A flat view with a grid and the frame of the camera, handles in the plane, a sheet to click pictures in, and the Tiles panel (paint, erase, box, fill, pick) with one undo step for each stroke. The code is in `Studio/flat.inl`.
- **New for all levels.** Hurt and Checkpoint. Collect, Door, Follow and LookAt know 2D levels (`Components::ground`).
- **Starts.** Platformer and From above, made by `Scripts/Make2D.py`. They are also example levels.
- **Tests.** `Runtime/tests/features.cpp` checks maps, movement and the plane, and a bot plays both starts to the end. `Scripts/TestFeatures.ps1` edits, saves and exports both levels, and makes a new project of each kind with the mouse.
- **Forest benchmark** (Direct3D 11, 1280 x 720, the build from before entry 58 and this one, three runs each in mixed order, median frame time at 10,000 trees): 4.99 to 5.03 ms before and 5.06 to 5.17 ms after. That is about 2 % more, close to the difference between runs. The cause was not looked for.
- Verified: feature and core tests, RenderTests and DetailTests on three graphics APIs, the 15 suites of AQUA, TestColliders, and the nine example levels. The places in AQUA and in exported games agree to 0.0000 m, and the three APIs draw the 2D levels alike. The New project window, the Tiles panel, the handles and both games were looked at in pictures.
- Not verified: a person playing with keys or a gamepad, zoom and pan with a real mouse, the Fill and Pick tools, LookAt, Follow and Door in 2D, and the speed of very large maps.
- Known limits: no 2D lights, slopes, platforms to jump through or tiles that choose their own edges. No rain or snow in 2D. Particles are drawn over all sprites. Previews of prefabs do not show sprites. The last picture of a sheet with 64 x 64 pictures cannot be painted.

## 2026-12-22 (59) — Navigation

The last open point of [AQUA-Next-Steps.md](AQUA-Next-Steps.md). The code is our own, without a new library. The method follows Recast (zlib license), and `navigation.hpp` says so.

- **Map.** `WalkMap` (`engine/navigation.hpp`) cuts the triangles of the static bodies into columns of cells. It keeps the floors that are not too steep, have enough room above, and are far enough from walls and edges. Floors above each other work. `Physics::surfaces` gives the triangles, so the map agrees with what collides.
- **Routes.** A* on the cells, then straight lines where the way is free. If the goal cannot be reached, the route ends at the nearest place.
- **Components.** Navigation (the area), Agent (walks to an object or to the player), Obstacle (a door, a lift or a crate that moves) and Link (a jump or a ladder, with a channel). Scripts use `world->navigation()->route(from, to)`.
- **AQUA.** **Show the walkable floor** in the Inspector, or **Developer > Overlays > Walkable floor and routes**. Command `walkable`.
- **Tests.** `Runtime/tests/features.cpp`: a closed doorway and the other way round, a door that opens and closes while the agent walks, a goal that moves, stairs, slopes, a low ceiling, two floors, terrain, a link, a loose crate, the player as goal. `Scripts/TestFeatures.ps1` has the level Navigation.
- **Time** (one run, CPU): an area of 100 x 100 m with 300 blocks and 138,004 cells takes about 0.1 s to build, once at the start. A route across it takes 7 to 14 ms. While the test suites used the computer, the build took 0.22 s.
- Known limits: agents do not avoid each other. The map is built once, so new static bodies need an Obstacle. A Link is crossed in a straight line, without a jump clip. A route search runs in the frame that needs it, at most five times each second for each agent.
- Verified: feature, core, RenderTests and DetailTests (three graphics APIs), the 15 suites of AQUA, TestColliders, and the seven example levels.
- Not verified: many agents at the same time, Navigation inside a Region, and saved progress with an agent under way.

## 2026-12-22 (58) — Physics materials, detail groups, particles, configurable joints, ragdolls and menus

The list is [AQUA-Next-Steps.md](AQUA-Next-Steps.md). Navigation is entry 59. New example levels are in `Projects/Examples`.

- **Physics materials.** `.physics` files with friction and bounce, linked by `Object::physicsFile` (optional section `PHYSICS`).
- **Detail groups.** `Object::details`: up to 7 steps by the height on the screen, each with a mesh, an impostor or nothing, and a band against flicker (section `DETAILS`). Objects without steps use the old settings.
- **Particles.** The component Particles, `Emitter` and `Lighting::particles`. Drawn after the sky as one instanced draw for each texture.
- **Configurable joint.** `BodyJoint::Type::Configurable` with six `JointAxis` (section `AXES`), on Jolt's `SixDOFConstraint`. Each axis is locked, limited or free, and can have a drive. Command `axis`.
- **Ragdoll.** The component Ragdoll and `engine::Ragdoll`, on Jolt's `Ragdoll`. The bodies are hulls of the skin that follows each bone. They start in the pose of the clip.
- **Menus.** `engine/interface.hpp`: Canvas, Image, Text, Button, Slider and Toggle. `Interface` does the layout, the focus and the input, for AQUA and for Player. `Component::text` is new (section `TEXTS`). `Runtime/host/interface.hpp` draws with ImGui, which both programs already had.
- **Tests.** `Runtime/tests/features.cpp` and `Scripts/TestFeatures.ps1`. AQUA has `--clicks`, and Player has `--press`, `--size` and `--poses`, all for tests.
- **Forest benchmark** (Direct3D 11, 1280 x 720, 10,000 trees, original and new build in turns): 5.25 to 5.73 ms before and 5.31 to 5.65 ms after, with the same 68.06 draws and 1,754,910 triangles. Detail groups (`--detail-groups`) draw 9 % fewer triangles (1,596,920) in the same time. Ten clouds with about 4,300 visible particles (`--particles`) cost 0.36 ms and one draw.
- Known limits: AQUA before this version cannot open levels that use the new sections. Particles have no fog, shadow or soft edges. Scripts cannot change the drive of a joint. All bones of a ragdoll have the same limits, and it does not blend back to a clip. Menu parts are placed with numbers in the Inspector.
- Not verified: a gamepad in a menu, menus inside a Region, ragdolls of characters other than `walker.glb`, and the forest benchmark on Vulkan and OpenGL.

## 2026-12-22 (57) — Animator, pixel art, ten shapes, ready-made scripts, a new hierarchy and the logo

- **Ten shapes** (`builtInShapes`): box, sphere, bean, cylinder, cone, pyramid, ramp, ring, circle and square. They are made in code. A new shape stands on the ground beside the others. The command `spawn` knows them all.
- **Animator.** `engine/keyframes.hpp` reads and writes `.anim` files, and the component Animator plays them in AQUA and in exported games. The panel records what the gizmo does. The object's own place in the level does not change.
- **Pixel art.** The panel saves PNG files. A PNG is also a model: each pixel that is not clear becomes a block. This was selected because the shaders cannot leave out clear pixels. Pictures up to 64 pixels are drawn with sharp pixels, also in earlier levels.
- **Nine scripts** in `GameScripts/`: Follow, LookAt, Orbit, Pulse, Shake, Blink, Collect, Door and Timer. **Tools → Scripts** lists them, and dragging one to an object adds it. New for scripts: `Components::position`, `resize` and `walker`.
- **Hierarchy.** A picture for each kind of object, lines from parents to children, a menu with the right button, and the number of components. The code moved to `Studio/hierarchy.inl`.
- **Logo.** `AQUA.exe`, its window, and `.aqua` and `.aqua-proj` files have icons, made by `Scripts/MakeIcons.ps1`. An earlier link gets its icon when AQUA starts.
- New `Scripts/TestCreate.ps1`: does all of this with the mouse, exports the scene, and compares the game on Direct3D 11, Vulkan and OpenGL.
- Verified: core tests, TestCreate, TestLaunch, the 13 other suites of AQUA, RenderTests and DetailTests on the three graphics APIs. Pictures of the panels and of the game were looked at.
- Not verified: how the icons look in Windows Explorer, and the scripts in a real game (each has a core test).
- Known limits: a collision shape does not follow the scale of an animation. A picture used as a texture on a shape shows clear pixels black.

## 2026-12-22 (56) — Cutscenes in games, a player seen from behind, the evening in the editor

- **Cutscene.** A component that plays a `.sequence` file in AQUA and in exported games. It moves and animates the objects that have the names of the actors. Events with a number as name turn on a channel. The player stands still and can skip. The place in the cutscene is part of the saved progress.
- **Avatar.** A component that makes an object the player, with the camera behind it. The camera stays in front of walls (one ray). Walk has a new field `jump` for the clip in the air. `Components::view` gives the camera for all three cases: cutscene, behind, eyes. Studio and Player both use it, so the camera code in each is gone.
- `Runtime/host/film.hpp` draws the words and the black, for the cutscene editor, Play and Player. The words are now at the bottom. They were at the top in the cutscene editor.
- **Time and weather** in Overlays shows the hour of Day and the rain of Weather while nothing plays. It is off at the start, because it is hard to edit in the dark. The level gets its own sun back after each picture.
- New `Scripts/TestCutscene.ps1`.
- Verified: core tests, TestCutscene on Direct3D 11, Vulkan and OpenGL, and the twelve other suites of AQUA. Pictures of the cutscene and of the view from behind were looked at.
- Not verified: how a real jump clip looks, because the sample `walker.glb` has only idle and walk. A controller during a cutscene.
- Known limits: the camera behind the player has no shoulder offset and moves at once when a wall comes between. A cutscene does not leave the player where its actor ended.

## 2026-12-22 (55) — MP3 sounds, characters that walk by themselves, 8,192 objects

- **Sounds.** `loadSound` reads .mp3, .m4a and .flac through Media Foundation, which is part of Windows, so there is no new library. It loads the system's files by name when a sound needs them, so programs also start on Windows N. OGG was left out: its decoder is an optional part of Windows, and a game could be silent on another computer. `chime.mp3` is made for this engine.
- **Walk.** A component that measures how fast its object moves. It selects the stand, walk or run clip, plays it at the speed of the feet, and turns the object. A state ends at a lower speed than it begins, so it does not flicker.
- **8,192 objects** (`maxObjects`) in a level, and in a world with its loaded regions. It was 1,024. Older builds cannot open a larger level.
- Measured with 8,192 objects (820 dynamic boxes, Direct3D 11, hidden window): one frame of AQUA took 13.5 ms, of which 7 ms were rows of the object list that nobody sees. Now the list draws only the rows in view, and the frame takes 4.5 ms. An exported game takes 5.7 ms for each frame, with physics. A save takes 0.14 s.
- Undo keeps fewer steps in scenes with more than 2,048 objects: about 20 in a full scene. 80 steps would need more than 500 MB.
- Verified: core tests, TestStudio, TestAssets, TestExport (its sound is now an MP3), TestDeveloper, TestCharacter (its game now uses Walk), TestParents, TestRecovery, TestRegions, TestTabs, TestLevels, TestWeather and TestPhysics, together with the changes of (54).
- Not verified: Windows N, how the sounds sound (tests are silent), and a pile of thousands of moving bodies.

## 2026-12-22 (54) — Shared objects during Play

Studio and Player now construct components from the physics session. Both use the same live objects for local transforms. The original level stays separate so Stop can restore it. Studio motion preview also uses `placeObjects`. Both applications reuse the matrix array across frames.

For streamed regions, [Components::remove](Components.md#object-state-during-play) now detaches the bodies and delivers contact ends before saving script data and clearing the objects. Code that calls this method directly must omit the earlier call to `Physics::remove`. The level and save formats are unchanged.

The new core test reproduced a stale child transform after `Physics::drive` and passed after the change. It also checks reparenting, save and reload, matrix storage reuse, hiding descendants and restoring a region. Rebuilt Studio and Player. TestParents, TestRegions and TestLevels passed on Direct3D 11, Vulkan and OpenGL.

## 2026-12-22 (53) — Settings and icon for games, solid plants, motors, springs and breaking joints

- **Settings.** Exported games have a Settings menu: sound, mouse speed, field of view, quality, screen's rate, full screen. They are in `Settings.txt` beside the controls. New: `Sounds::volume`.
- **Quality** has two steps. A middle step without ambient occlusion only was tried and removed, because it saved nothing. Median graphics card time in one scene (Long World of TestRegions, Direct3D 11, hidden window): High 0.69 ms, Low 0.52 ms.
- **Icon.** The export puts `Icon.png` of the project's folder into the program as four bitmap sizes (`setIcon` in project.cpp), and the game's window uses it.
- **Solid plants.** `Terrain::Kind::trunk` is a radius. Each plant gets an upright cylinder, in one compound shape with the ground, so contacts and rays report the terrain. The leaves stay soft, which works for all tree models. 100,000 plants take 32 ms when Play starts, and a step with a walking player 0.008 ms. Levels have the optional section TRUNKS.
- **Joints.** The components Motor, Spring and Break use `Physics::motor`, `spring`, `strain` and `unjoin`. As components they have channels, fields, copies and saved progress, and the level format did not change.
- New `Scripts/TestPhysics.ps1`: makes a wood, a motor and a rope that breaks with commands in AQUA, exports, and walks into the wood in the game.
- Verified: core tests, TestPhysics and TestLevels on Direct3D 11, Vulkan and OpenGL, TestDeveloper, and the ten other suites of AQUA.
- Not verified: starting in full screen, and how the volume sounds (tests are silent).

## 2026-12-22 (52) — Exported games save progress

- An exported game goes on where the player stopped: level, place, kept values, and what moved, vanished or was switched, also in regions. The menu has **New game**, with a question first.
- `engine::Progress` (`Runtime/src/progress.cpp`) is a text file, PROGRESS1. It uses what regions already remember: body poses and `Components::Memory`, with `Behaviour::save` and `load`. `Components::memory` gives it without removing the objects.
- `game.txt` has a new last value, a number made from the level files. With other levels, the game begins at the start and keeps only the kept values. A `game.txt` from before does not work with the new program. Each export writes both, so this is only for copies made by hand.
- The file is written next to the old one and then renamed. A damaged file is renamed to `Progress.txt.broken`.
- Objects that stand in a region that is away do not fall after a restart: the file has the ground of each region. The core test fails without this.
- A script whose `load` fails begins anew. Before, it stopped, also in regions.
- **Time.** Writing on the main thread took frames of about 20 ms. A job writes now. In a hidden window on Direct3D 11, 333 objects, one save each second, the worst frame of the program is 2.2 ms with saving and 2.7 ms without.
- Tests with `--screenshot` save only with `--progress`.
- Verified: core test for a world that goes on in new physics, with a region that is away, and for cut files. TestLevels restarts the exported game, uses New game, a damaged file and other levels, on Direct3D 11, Vulkan and OpenGL. A game that was stopped by force kept its last timed save. TestExport, TestRegions, TestParents and TestWeather pass.
- Known limits: one saved place for each game. Characters begin their clips anew. A level that the player left begins anew, as before.

## 2026-12-22 (51) — One scene for editing, playing and games

- Roadmap milestone 1. The rule that places a child under its parent existed twice, in `Level::matrices` and in `Physics::matrices`. Both now use `placeObjects`.
- **Parents.** `reparentObjects` gives objects another parent and keeps their place in the world. Before, the menu offered only objects that were made earlier, and the object jumped. In AQUA: drag rows in the hierarchy, use the menu, or the commands `parent <name|none>` and `duplicate`.
- **References.** `mapReferences` renumbers the parent, joints and plants of an object. Paste, import, prefabs, copies and regions use it. Paste did not renumber joints before, so pasted joints could hold the wrong object.
- **Games in tests do not pause themselves.** A game pauses when another window comes in front. With several tests at once, TestRegions waited forever on OpenGL for this reason. Games with `--screenshot` now go on.
- `Scripts/Picture.ps1` has the picture comparison of TestWeather, now also for TestParents.
- Not done, on purpose: `Level` objects do not become entities of `Scene`. See the roadmap.
- Verified: core test for parents (later parent, parent inside itself, file, physics, joints, components). TestParents drags rows in AQUA, uses the menu, undo and reload, and compares AQUA with an exported game on Direct3D 11, Vulkan and OpenGL. GPU tests on the three APIs and all eleven other suites pass.
- Known limits: a turned object under an unevenly scaled parent can change shape. The paste of joints is tested in the engine, not with the keys in AQUA.

## 2026-12-22 (50) — Day and night, weather, shadows of lamps

- Roadmap milestone 6. The components Day and Weather set `engine::Air`. `Components::light` turns it into the sun, sky, fog and lamps of the moment (`setAir`), in AQUA and in exported games.
- **Lamp shadows.** `Light::shadows` for Point and Spot. The renderer has one atlas of 16 maps, made at the first use. The nearest lights in view get maps.
- **Lights with a channel** are on while the channel is on. Day turns a channel on at night, so lamps and sounds follow it.
- **Sky.** A sky from colors is built for one column and copied around, because it is the same in all directions. One is built at a time, and the last one shows until the next is ready.
- **Rain and snow** are 12,000 drops in a box that repeats around the camera. A shadow map from above keeps them out of buildings. Lamps light them.
- `Level::sunColor`. Levels store lamp shadows, channels and the sun color in an optional section LAMPS. An older build cannot open such a level.
- The sun's shadows had stripes on the ground at a very low sun. The bias grows now below about 14 degrees. Higher suns are not changed.
- Studio command `turn <degrees>`. In route files for `Player.exe --route`, each point has a speed now.
- Measured in a visible window, 1280 x 720, Release, median graphics card time without and with one lamp with shadows and full rain: Direct3D 11 0.57 and 0.72 ms, Vulkan 0.62 and 0.78 ms, OpenGL 1.05 and 1.24 ms. With 900 boxes and all 16 maps, mean, without and with lamp shadows: 0.73 and 1.09 ms, 0.80 and 1.23 ms, 1.27 and 1.76 ms, and about 0.3 to 0.4 ms more for the program.
- OpenGL has one frame of about 80 ms a second after the game starts. It is not known if it is new: milestone 5 also had one slow OpenGL frame (88 ms), but at the start. The cause is not known.
- Verified: core test for a whole day and the file format. GPU tests on the three APIs for lamp shadows in eight directions, rain and snow under a roof, and stars. TestWeather compares pictures of the same night: the three APIs are equal, and AQUA differs by 2 of 255. All ten suites of AQUA pass.
- Not verified: how the sound is heard (tests are silent and count the playing sounds), and weather on a large terrain with many plants.

## 2026-12-22 (49) — Large worlds from regions

- Roadmap milestone 5. The Region component loads the objects of another level while the player is near. `Regions` (`engine/world.hpp`) does it, in AQUA and in exported games.
- `Physics`, `Components` and `Sounds` can add and remove objects while they run. Their constructors use the same code. Object indexes stay the same: places of objects that left become empty groups, and later regions use them again.
- A job reads the level and makes the collision shapes and sounds. Only the last step runs between two frames, for one region in each frame. If the player is too fast, the game waits at half the distance, so nobody falls through the world.
- A region keeps body poses and speeds, hidden objects, channels, and what `Behaviour::save` gives. Spin, Move, Switch and Vanish use it. Objects from elsewhere that stand in a region stop until it is back.
- Measured in a visible window, 1280 x 720, Release, 9 regions of 161 objects with a model and a texture of 1024 x 1024 each: 0.4 to 0.5 ms for most frames. While a region comes or goes 0.6 ms, and at most 2.4 ms, on Direct3D 11, Vulkan and OpenGL. Memory after the trip is the same as before. A region with a terrain of 256 x 256 cells takes one frame of 7.7 ms, because its mesh is made on the main thread. Vulkan had one frame of 183 ms at the start of the game and OpenGL one of 88 ms, not at a region change.
- **Hidden windows.** Windows gives hidden test windows about 40 frames each second, also without VSync. In a visible window the same game had 2,000. Frame times from hidden windows are not valid now, so `TestRegions.ps1 -Visible` measures. (It was thought that this explains the runs of about 33 FPS with Canopy. **Solved later, see entry 68: `WaitForInputIdle` in the window loop, removed.**)
- `Player.exe --route <file>` takes the player from point to point and writes `route.log`.
- Verified: a core test changes a region, unloads it, loads another in its place and comes back. TestRegions plays the world in AQUA and walks 1.8 km in an export on the three APIs. TestLevels, TestStudio, TestTabs, TestExport, TestDeveloper, TestCharacter and TestAssets pass.
- Not verified: regions with animated characters or many plants, and a slow disk.
- Left: characters read their file on the main thread. The state is not saved to a file. Regions have no simple versions for the distance, and the editor shows them only during play.

## 2026-12-22 (48) — Games with several levels

- Roadmap milestone 4. New components: Exit goes to another level, Remember keeps a channel on. `Components::keep` and `kept` hold numbers that go along to the next level.
- A component can now have a file (`Component::file`). Scenes save it in a new last part, `FILES`, only when it is used. Older versions of AQUA cannot open such a scene. Renames, prefabs and asset IDs follow the file like all others.
- In AQUA, walking goes through exits. Stop brings back the open scene with its undo steps. Saving is refused while another level plays.
- Export begins in the startup scene of the project and packs every level that an exit can reach. It refuses an exit to a level without the right start, and names both. Before, the export used the open scene, also in a project.
- `playerStart` in the engine finds the marks. AQUA, the export and the player share it.
- The player's menu has Controls. `Actions` gained `pushed`, `bind` and `text`.
- `AQUA.exe --then <frames> <file>` runs commands later, with play in fixed steps. It is for tests.
- Verified: CoreTests, and the new TestLevels: exits, Stop and saving in AQUA, then a moved export with the project gone, on Direct3D 11, Vulkan and OpenGL: to the second level, a changed key, back with it, the value kept, the key after a restart, and a broken controls file. TestStudio, TestTabs, TestExport, TestDeveloper, TestCharacter, TestAssets, TestDirector and TestRecovery pass.
- Not verified: a computer without AQUA, a controller in the Controls menu, and the level list in the Inspector with real clicks.
- Left: the game does not save progress. A new level loads at once, without a loading screen, so a large one can stop the picture for a moment. Two actions can have the same key.

## 2026-12-22 (47) — Animated characters from glTF

- Roadmap milestone 3. A glTF file with a skin becomes one object with its parts below it. Its parts have the model name `<file>#pose<N>.<P>`, so scenes, prefabs, asset IDs and exports keep working without a new file version.
- `Rig` holds the nodes and clips (linear, step and cubic keys), `RigSkin` the vertices with their bones, and `Animations` makes the meshes for each frame. AQUA, the player and the timeline use the same code. This is separate from `Skeleton`, because glTF bones also move, change size and sit below scaled nodes.
- `Components::animate` blends from what plays now, also in the middle of a blend. The Animate component does it without code, and the Inspector shows the names of the clips.
- A cutscene actor with the name of the object plays the clip of its mark and blends from the clip before it.
- The rule for the endings of asset names is now in one place (`fileEnd`). The export test found that it was in two.
- New sample: Runtime/assets/walker.glb, made by make_walker.py.
- Verified: CoreTests compares the figure with Blender 5.1's import of the same file (0.1 mm) and with the older skinning code, and checks that blends do not jump. The new TestCharacter plays the clips in AQUA, on the timeline and in an exported game on Direct3D 11, Vulkan and OpenGL. TestStudio, TestTabs, TestDirector, TestDeveloper, TestExport, TestAssets and TestRecovery pass.
- Measured: 50 characters of 916 triangles take 4.3 ms on the CPU each frame (Release, Direct3D 11, 1280 x 720).
- Not verified: characters from other tools than make_walker.py, and the Animate menus with real clicks.
- Left: bones move on the CPU, so detailed crowds are slow. Clips without a skin, morph targets and root motion are not imported. Clicking a character while it plays uses its rest pose, and its collision shape does not follow the clip.

## 2026-12-22 (46) — Pictures in Content follow the files

- Roadmap milestone 2. A thumbnail or preview remembers the files it shows and their times (`Sources` in Studio/main.cpp). A row in view checks them once a second and makes the picture again after a change. The old picture stays until the new one is ready. Files that nothing changed are not loaded again.
- A missing texture shows white, and the picture recovers when the file comes back. The open scene already did this.
- Verified: the new TestAssets changes, removes and returns a texture that a material, a prefab and the scene use, on Direct3D 11, Vulkan and OpenGL. It also drags a prefab and a texture from Content, saves and starts again. It fails when the check is off. TestStudio, TestTabs, TestDeveloper, TestRecovery and TestCampaign pass.
- Not verified: a changed model or glTF buffer, and a file dropped from Windows Explorer.
- Left: a .material or .prefab file that another program changes updates its preview, but not the objects in the open scene. An environment file is not loaded again.

## 2026-12-22 (45) — Fixes from the audit of the whole repository

- **Undo.** Opening a scene in the same tab clears the undo steps, so Undo and Save cannot write the earlier scene into the new file. Renaming an asset changes its name in the undo steps of all tabs too, and is no undo step of its own.
- **Campaign and Match Designer.** AQUA asks about unsaved edits before the project list, Build scripts and exit (`settleSettings`). If saving fails at exit, AQUA shows the reason, but the window is already closed and the edits are lost.
- **Firstlight.** A minimized game earns light and saves.
- **Cutscenes.** A line without a speaker is not saved, because loading took its first word as the speaker. An error at exit is shown.
- **Assets.** Delete names the open tabs that use the file. A rename can change only the case of letters. exFAT drives ignore such a rename, so `moveAsset` goes through another name.
- **Removed.** 614 files that nothing used: the samples, test framework, unit tests, performance test, viewer, assets and documents of JoltPhysics, and bin2c, geometryc, geometryv, texturec and texturev. If a later task needs them, take them from commit 9b8fa05.
- Verified: TestTabs has a second run for undo, rename, delete and the campaign question, and TestFirstlight compares a minimized game with a visible one. Both failed without the fixes. CoreTests, TestStudio, TestTabs, TestRecovery, TestDeveloper, TestCampaign, TestDirector, TestShooter, TestLaunch, TestExport and TestFirstlight pass.
- Not verified: the question windows by hand, because tests do not show them, and unsaved Match Designer edits, which use the same code as the campaign.

## 2026-12-22 (44) — Cheaper trees, near and far

- **Impostors.** The scene pass does not light the hidden pixels of an impostor. Its quad stands before the object, so the GPU can reject it early, and `fs_farlit` compares each pixel with a copy of the prepass depth. Lighting them went from about 1 ms to almost nothing.
- **One method.** Another version of this work compared the nearest point of an object with the farthest depth of each 4 × 4 tile. It reached 159 FPS on Direct3D 11 and 140 on Vulkan. The copy of the full depth is faster, so only that one stays. From the other version come `Lighting::impostorOcclusion`, the test that the picture is identical with it on and off, and the new plan in the roadmap.
- **Tangents.** `computeTangents` gives triangles that share a corner the mean tangent. Before, each triangle had its own, so the GPU shaded almost every corner of a full mesh again. The tree has 48,584 corners instead of 79,472. A ball with a normal map differs by at most 11 of 255 from before, without faults.
- Verified on an RTX 3050 OEM at 1280 × 720 with 10,000 trees: 150 to about 200 FPS on Direct3D 11, 130 to about 180 on Vulkan, 157 on OpenGL. In 30 frames on each API, at most 10 pixels of a frame differ by more than 16 of 255 from before. A new core test for the corners. CoreTests, DetailTests and RenderTests on all three APIs, TestStudio, TestDeveloper, TestExport and TestCanopy.
- Tried without gain: a vertex cache order for the triangles.
- Left: 300 FPS needs 3.3 ms, and the passes take about 4.8. The largest are the scene (1.5), the depth prepass (1.3) and the far sun cascade (1.1).

## 2026-12-22 (43) — Earlier impostors, coarser shadow meshes

- An impostor replaces a mesh at twice the earlier size on screen (`stretch` in lighting.cpp). At three times, trees looked blurred.
- A shadow uses the mesh level that fits one texel of its cascade, not only the level that the camera needs.
- Canopy writes `passes.csv` with the GPU time of each pass. TestCanopy fails when Grove is less than 1.3 times as fast as Full mesh, because then something held the run back. The cause of the runs near 33 FPS on Direct3D 11 was not known then. **Solved later, see entry 68: `WaitForInputIdle` in the window loop, removed.**
- Verified on an RTX 3050 OEM at 1280 × 720 with 10,000 trees: 100 to 151 FPS on Direct3D 11, 92 to 130 on Vulkan. In 60 moving frames, 0.6% of the pixels differ by more than 16 of 255 from before. DetailTests and RenderTests on all three graphics APIs, the core tests, TestStudio, TestDeveloper, TestExport and TestCanopy.
- Left: the 300 FPS target. With only impostors and no shadows, the same card reached 270. The shadow level has no test that counts its triangles.

## 2026-12-22 (42) — Forest rendering

The renderer shares identical vertices and reuses positions across seams for rigid depth draws. Each sun cascade skips casters whose projected shadows cannot reach its camera slice. The scene, LOD settings and camera path are unchanged.

All six GPU and detail tests passed on Direct3D 11, Vulkan and OpenGL, including the new offscreen caster and wireframe checks. Canopy frame 735 matched the original Direct3D 11 image outside the live overlay. On an RTX 3050 OEM at 1280 × 720, the paired 10,000-tree Vulkan run went from 49.2 to 88.4 FPS. The paired Direct3D 11 runs stayed near 33 FPS across all loads, so they do not show the speed. **Solved later, see entry 68: `WaitForInputIdle` in the window loop, removed.** The 300 FPS target remains open.

## 2026-12-22 (41) — The other findings of the second review

- **Missing files.** AQUA no longer searches a whole drive for a moved file, and searches a folder once for each level or material file, also when it finds nothing. If the level and the old place share only the drive, it searches the folder of the level.
- **Jump.** `walk` stops the upward speed when the head hits a roof. Before, the player stayed there for 0.3 s.
- **Content search.** Reads the disk once a second, or less often in a large folder, and after a rename or delete. With 3000 files: 6.1 ms for the read, 0.05 ms for the other frames.
- **Delete box.** Builds the list of users once.
- Verified: new core tests for the search and the jump, which fail on the old code. TestStudio, TestDeveloper, TestExport, TestLaunch, TestRecovery, TestTabs and TestCampaign. The other game suites did not run.

## 2026-12-22 (40) — Six fixes from the second review

- **Typed values.** A mass of 0 or an endless position closed AQUA. The sliders now keep typed values inside their limits. A value that a scene cannot have is not kept, and AQUA says why.
- **New scenes.** Each gets a name that no file, autosave or tab has. Before, Save wrote over an earlier `Untitled.level`.
- **Shared materials.** Save writes a material only when it changed, and gives it to the other open tabs, also in their undo steps. When two tabs have different unsaved edits of one material, the last one saved wins.
- **Rename.** An open level or cutscene saves to its new name. Its autosave is renamed too.
- **UTF-8.** AQUA.exe uses UTF-8 paths, as Player.exe did. `readText` also reads earlier files, which have the Western Windows code page.
- **Recover.** Keeps the materials and prefab parts of the autosave: `Level::load(file, true)`.
- Verified: the new TestTabs. With the old behavior put back, it failed for each fix. TestStudio, TestDeveloper, TestExport, TestLaunch, TestRecovery, TestCampaign, the core tests and DetailTests on Direct3D 11. The other game suites did not run.
- Left: a project that an earlier AQUA made from a typed name with å, ä or ö has a folder such as `SpÃ¶ket`. The project list can show it as missing. Rename the folder and add the project again.

## 2026-12-22 (39) — Canopy forest benchmark

Added [Canopy](../../Engine-My-Games/Canopy/README.md), a Studio project with a standalone runner. It shares the forest models and tests three vegetation limits and a full geometry pass. Verified the Direct3D 11 build, AQUA launcher, results screen and both CSV files at 1280 × 720. The checks cover 960 measured frames per run. GPU query availability and frame times vary between runs. Other backends remain untested.

## 2026-12-22 (38) — AQUA links its files by itself

- A double-click on an `.aqua` file asked for a program, because the link needed a click in Settings. AQUA now makes the link when it starts, and repairs it when the linked AQUA.exe is gone. It keeps a link to another program. Automated runs do not touch it.
- Verified: TestLaunch covers a new link, a missing program and another program, under a separate registry key.

## 2026-12-22 (37) — The other findings of the review

- `Project::save` writes a temporary file first, so a save that fails keeps the old project file.
- `assetDependencies` and `findDependents` include `.gltf` models and the `.bin` files with their geometry. Pictures beside a `.gltf` are not included, because the engine cannot read those.
- File types count in upper case too: `extensionOf` replaces the copies of that code.
- The rules of the driving game moved from the engine to `Studio/course.hpp`. The game fields of `Object` stay for now, because saved levels have them. They can go when these objects become components.
- The Player empties the list of contacts after each step. Before, it grew for as long as the game ran.
- `Level::save` and `Level::load` use the shared path helpers.
- Verified: core tests for the project file, upper case and `.gltf` (they fail on the old code), TestStudio, TestDeveloper, TestExport, TestLaunch, TestRecovery and DetailTests on Direct3D 11. The list of contacts has no test. The game suites did not run.

## 2026-12-22 (36) — Seven fixes from a review

- **Autosave.** Opening a level deleted its autosave before AQUA could offer it. Now a project, Open and a tab all offer a newer autosave. Only Save, Don't save, Discard and closing the tab remove it.
- **Physics.** A stack of 500 boxes edge to edge was too much. A full level of 1000 now runs. If physics still fails, AQUA stops play and says why. An exported game shows the reason and closes.
- **Prefabs.** When a changed prefab does not fit a level, the level opens with its saved parts and a warning. Plants that copy a part of a prefab stay.
- **Terrain.** Plants are drawn after a change of terrain size or of scene.
- **Scale.** Moving objects keeps small and large scales, and flattened balls without a body. `allowedScale` has the limits.
- **Rename.** Renaming a file also updates sounds and the other open tabs. `mapFiles(Level&)` visits every file reference.
- Verified: new core tests, a new part of DetailTests and the new TestRecovery. With each engine fix taken out, its test failed. TestStudio, TestDeveloper, TestExport and TestLaunch. DetailTests and RenderTests on all three graphics APIs. The game suites did not run.
- Left: a scene that was never saved writes `Untitled.level.autosave`, and nothing offers it. The Scale fields in the Inspector accept 0.05 to 100 only.

## 2026-12-22 (35) — Sounds in the scene

- **Engine.** `Object::sound` stores a `.wav` file and its settings. Levels save it in an optional `SOUNDS` section, and prefabs, asset IDs, project copies and exports include the file. `Components` reports what starts a sound. `Sounds` reads the files, places them around the camera and mixes them. A limit keeps many loud sounds from distorting.
- **Physics.** `Physics::Contact::speed` is the speed at which two bodies came together.
- **Editor.** A Sound section in the Inspector, Sound in Add component, `.wav` files in Content, and the command `sound`. Exported games play sounds.
- `hum.wav` and `knock.wav` are made for this engine with a short program, so they have no license terms.
- miniaudio was considered. The engine already had an audio output, and the mixer is small, so there is no new dependency. MP3 and OGG would change that.
- Verified: a core test for file formats, distance, direction, pause, hit strength, channels, the limit, and level, prefab and export files. TestStudio, TestDeveloper and TestExport. The other games compile.
- Not verified: nobody has listened to it. Automated runs are silent, so the tests check the mixed numbers and not the speakers.

## 2026-12-22 (34) — AQUA's own file types

- A project file is now `<name>.aqua-proj`. `project.engine` still opens and is converted at that time. `Project::load` takes the folder or the file.
- `.aqua` launchers replace the `.cmd` launchers. `Launch` in the engine reads them, and `Studio/launch.hpp` acts on them before the window opens. `Studio.cmd` is gone: AQUA.exe does the same. The build scripts stay `.cmd`. See [Aqua-files.md](Aqua-files.md).
- Settings has a button that links both types to AQUA.exe for the current Windows user.
- A launcher takes the name of a game only, so a file from another person cannot start any program.
- Verified: core tests, new TestLaunch, TestStudio, TestDeveloper, TestExport, TestCampaign, TestDirector and Test. The Windows link was written to a separate registry key and read back. A real double-click was not tried.

## 2026-12-22 (33) — The editor is AQUA.exe

- The Studio target now builds `AQUA.exe` in the engine folder, in place of `build/cmake/bgfx/Studio.exe`. The window, the top bar and the messages say AQUA. The launchers, `RebuildStudio.cmd` and the tests use the new file.
- Highland inside the editor reads its shaders from `build/cmake/bgfx/shaders`, because they are no longer beside the program. TestStudio found this.
- It finds the engine folder also when it starts from another working folder.
- The source folder, the scripts, the CMake target and files such as `Studio.level` and `Studio.layout.ini` keep their names, so settings stay.
- Verified: TestStudio, TestDeveloper and TestExport, a start from another folder, and a picture. The rebuild from Studio and the suites for Flux Run and Breakwater did not run.

## 2026-12-22 (32) — Games that run without Studio

### Changed

- **Player.** A new program that runs one level in first person, with its physics, components and the scripts of `GameScripts`. Keyboard, mouse and controller, a menu, full screen. It builds with Studio.
- **Engine.** `packLevel` copies the files that a level uses, also the geometry files of a glTF model, and writes a level without links to other files. `exportGame` adds the program, the shaders, the C++ runtime and the licenses. `walk` has the walking step that Studio and the player now share.
- **Studio.** File, Export game..., and the command `export`.

### Verified

- Core test: a packed level still loads after its source files are deleted and the folder is moved. Two files with the same name stay apart. A missing file stops the export.
- New TestExport: exports twice, refuses a folder with other files, moves the game to a folder with Cyrillic and Chinese letters and plays it on Direct3D 11, Vulkan and OpenGL. The game starts at the marker, walks in its direction, runs a script and loads the C++ runtime from its own folder.
- TestStudio and TestDeveloper (walk mode uses the shared step). Pictures of the game and its menu inspected.

### Not verified

- Looking with the mouse, a controller and full screen by hand. The test cannot use the real mouse.
- The folder window behind Export game... The command uses the same code after that step.
- A computer without Visual Studio.

## 2026-12-22 (31) — Plants on terrain and shared draws

### Changed

- **Plants.** A `Terrain` stores kinds of plants and up to 200,000 plants. A kind names an object of the level, which is copied with its children. `plant` obeys the spacing and the slope and gives the same result for the same seed; `clear` removes. Delete, duplicate, copy, paste and prefabs keep the object indexes correct (`mapPlants`).
- **Rendering.** `Lighting` collects each frame once (`gather`) and draws equal meshes with one instanced draw in the depth, color and shadow passes. This also applies to normal objects. New vertex shaders `many` and `manydepth`. Plants are culled by squares of the field, then one by one.
- **Impostors.** One picture instead of three when the impostor is less than about 45 pixels wide. The depth margin is now a fixed small step. The old margin grew with the distance and left single pixels open between far trees.
- **Level format.** An optional `PLANTS` section after `IMPOSTORS`. Other files do not change.
- **Studio.** A PLANTS part in the Terrain window, and the commands `plants`, `plant` and `unplant`.
- **Tests.** TestStudio counts the asset files itself. It failed because the forest commit added four.

### Verified

- Core test: spacing, slope, size limits, the same plants for the same seed, save and load, delete and duplicate, five damaged files.
- DetailTests on Direct3D 11, Vulkan and OpenGL: the same 254 trees as objects and as plants give the same picture (mean difference less than 0.001 of 255). A forest with 94,609 plants takes 72 draws and 12.4 ms GPU on Direct3D 11. No open pixels between trees; the old margin left 2 on Direct3D 11 and 1 on Vulkan.
- Forest.level, Direct3D 11, main compared with this: 1,108 to 76 draws and 1.00 to 0.78 ms to submit. GPU time went up from 13.6 to 14.8 ms, probably because the instanced vertex shader costs more for each triangle (not profiled).
- RenderTests on the three APIs, TestStudio and TestDeveloper pass. TestDeveloper adds a plant with the mouse, paints, removes and undoes. Pictures inspected.

### Not verified

- Painting by hand on a terrain that already has 100,000 plants. Each step copies and sorts all of them.
- Wind on plants. By design they move together.
- The games were not built or run.

## 2026-12-22 — Engine name

The project is now called **AQUA Engine**. AQUA stands for **Axelsson Quantum Unified Architecture**. The CMake target remains `Engine::Runtime`.

## 2026-12-22 (30) — Levels of detail and octahedral impostors

### Changed

- **Engine.** `src/detail.cpp` (`withDetail`) makes up to seven simpler versions of each mesh from a file. `Lighting` picks one for each object from its error on the screen (`Lighting::detail`). `Object::impostor` turns on octahedral impostors in `Lighting::render`. New shaders `bake`, `impostor` and `farpass`; `lit.sh` lights meshes, terrain and impostors with the same code. `Stats` has `triangles` and `impostors`.
- **Level format.** An optional `IMPOSTORS` section at the end. Other files do not change.
- **Studio.** Impostor when far in the Inspector, commands `impostor` and `detail`, and the count in Performance.
- **Library.** Three source files of meshoptimizer 1.3 (MIT), already in the pinned bgfx.

### Verified

- Core test: the levels of a terrain mesh shrink, and their measured distance from the full shape agrees with the reported error. A level with an impostor saves and loads.
- New DetailTests on Direct3D 11, Vulkan and OpenGL: a forest in full, with levels and with impostors. GPU time on Direct3D 11 goes from 11.9 to 3.0 to 1.8 ms. Table in [Distance-detail.md](Distance-detail.md). A changed texture makes the impostor again.
- Pictures inspected from the ground and from above, and normals. The view from above showed half buried rocks that were cut too low, because an impostor was flat in the depth buffer. It now writes real depth.
- RenderTests on the three APIs, TestStudio and TestDeveloper pass. The component check now closes the Transform header first, because the new checkbox moved the button out of the window.

### Not verified

- The change from mesh to impostor while the camera moves, by eye. It does not fade.
- Glowing and metal impostors in a picture. Models from artists with leaf cards.
- The games: no suite ran, by Olle's decision. Their models from files now use levels of detail.

## 2026-12-22 (29) — Firstlight, an incremental game

### Changed

- New client `Firstlight/`: rules, scene, sound and screen. It uses `Lighting`, `AudioStream`, `Actions` and `math.hpp`. The engine did not change.

### Verified

- FirstlightChecks: prices, bulk buying, milestones, surge, time away, dawn, damaged files and the pace of two nights.
- TestFirstlight: a simulated mouse strikes, buys, catches the star and calls the dawn; the saved games have the results. Pictures inspected on Direct3D 11, Vulkan and OpenGL. The test found that only the first click counted; fixed.
- By Olle's decision, only the suite of the game or editor being worked on runs.

### Not verified

- The sound by ear, the balance by a person, and nights after the second.

## 2026-12-21 (28) — Scripts, Inspector and big view

### Changed

- **Engine.** `Script` registers a component type from one global in a source file and never throws; `scriptProblems()` has the reasons. `makeBehaviour<T>` and `scriptTemplate(name)`.
- **Scripts.** `GameScripts/*.cpp` is compiled into Studio. `Scripts/RebuildStudio.cmd` waits for Studio to close, builds it and opens it with the same scene. New option `Studio.exe --open <level>`.
- **Inspector.** One header for each component with a menu, a searchable Add component list with components, scripts and bodies, and a new script from the typed name. Transform is a header. Lighting and Rendering moved to a SCENE part and start closed.
- **Interface size.** 30% to 150% (was 80% to 150%). Panels keep their size in letters, so the 3D view gets the space.
- **Big view.** Small panels at the edges, and a way back to the earlier layout.

### Verified

- Core test: the text of a new script is compiled into the test program and moves an object. A double name is reported, not thrown.
- TestDeveloper finds a component with Enter, removes it, adds the shipped script, makes a new script, saves, and goes into the big view and back.
- RebuildStudio.cmd with a real closing Studio: the new one was open after 9 s and knew the new script. With a broken script, the window showed the file and line and Studio opened again.
- All ten suites and four CTest runs pass. Pictures of the list, the 40% size and the big view inspected on Direct3D 11.

### Not verified

- The Build and reopen button by a person. The test ran the script that it starts.
- The menu entries Copy, Paste, Move up, Move down and Reset, and Ctrl with the wheel.

## 2026-12-21 (27) — Terrain

### Changed

- **Engine.** `Terrain` (`terrain.hpp`) has heights, four layer weights, brushes, noise hills, paint by slope, height lookup and a ray cast. `Object::terrain` holds one, with the model `@terrain`. Levels store it in an optional `TERRAIN` section.
- **Physics.** A terrain body is a Jolt height field. The drawn triangles have the same diagonals, so objects touch the surface that you see.
- **Rendering.** `Lighting` draws the field in parts of 32 x 32 cells and uploads only the parts that changed. `fs_ground` shares its lighting with `fs_lit` through `lit.sh`; the compiled `fs_lit` did not change.
- **Textures.** Image files now get mipmaps. Without them, repeated ground textures flicker at a distance. Distant textures on other objects are smoother too.
- **Studio.** Terrain window with brushes, layers and hills. Commands `terrain`, `sculpt`, `hills`, `slopes` and `layer`.

### Verified

- Core test: height, ray cast, triangles and Jolt agree at 300 points (3 cm for the scaled shape). Brushes, a walking character, a file round trip and refused values.
- GPU tests on Direct3D 11, Vulkan and OpenGL: a hill, paint and a texture change the picture. A partial upload gives the same picture as a full upload.
- TestDeveloper paints and raises with a simulated mouse, and checks undo and the saved file.
- All ten suites and four CTest runs pass. Pictures inspected on the three APIs.
- One stroke on 256 x 256 cells at 1280 x 720: each frame stayed at 16.7 ms (VSync on).

### Not verified

- Sculpting by a person. Layer textures by drag and drop. Very large fields in a game.
- Saving a level with a 256-cell field takes about 0.1 s, also for autosave. This is an estimate from the log times.

## 2026-12-21 (26) — Gameplay components

Next roadmap item. Objects had no behaviour of their own outside time trials.

### Changed

- **Engine.** `Components` runs the behaviours of a level on its `Physics`. A program registers its own types. Ready types: Spin, Move, Switch, Push and Vanish. An error in a behaviour stops that component only, and is logged.
- **Physics.** `Physics::drive` moves a fixed object and carries what stands on it. `Character::floorVelocity` and `touching` let a player ride platforms and work switches.
- **Studio.** A Components section in the Inspector, `component` and `uncomponent` commands. Play, Step and walk mode run them. Hidden objects are not drawn.
- **Files.** An optional `COMPONENTS` section after `JOINTS`.
- **Bug fix.** `Physics::contacts` reported that two bodies separated when they came to rest, because Jolt ends the contact of sleeping bodies. A pair at rest now keeps touching. There is one event for each pair of bodies instead of one for each part of a shape. A body that sleeps against a moved or disabled one wakes.

### Verified

Engine tests 4/4. The core test covers a ball that sleeps on a trigger and a box that sleeps on a solid plate while they hold a lift up, a passenger, the way back, a player who rides, switches and falls through a vanishing platform, a turning group, a throw to its calculated height, a program's own type, errors, files and refused values. All ten script suites passed. A scene with all five types was inspected while editing (D3D11) and after 150 steps (D3D11, Vulkan, OpenGL).

### Left

- Time trials do not run components.
- Studio knows the ready types only. It keeps other types in the file.
- The scripted clicks do not operate the component fields. The commands are tested instead.
- An exact mesh shape can move, but it carries nothing.

## 2026-12-21 (25) — Input actions and controllers

Next roadmap item. Each game had its own table of keys and controller buttons.

### Changed

- **Engine.** `engine::Actions` maps names to keys, buttons, sticks and triggers. It has no device code and no new dependency. `Runtime/host/entry_input.hpp` feeds it from the bgfx entry layer, which reads controllers through XInput.
- **Games.** Slipline and Emberline use it. An optional `Controls.txt` in the game's folder changes the bindings. Hints on the screen name the keys or buttons of the device used last. Start pauses in both games, and Emberline's pause screen and ending accept A.
- **Bug fix.** The entry layer reports stick up as negative. Emberline did not know this, so a controller walked the player backwards and turned the camera the wrong way up and down. The adapter now corrects the sign.
- **Bug fix.** Slipline's engine sound ignored the trigger.

### Verified

Engine tests 4/4, with a new test for values, presses, opposite keys, labels, files and refused files. All ten script suites passed. A temporary build put fake stick, trigger and button values in the entry layer: the hints changed, the car drove, the player walked forward and the camera looked up. Changed and faulty `Controls.txt` files were inspected in both games.

### Left

- Not tested with a physical controller.
- No rebinding screen, mouse buttons, second player or vibration.
- Highland and Studio still read keys directly.

## 2026-12-21 (24) — Joints between bodies

Next roadmap item, for doors, bridges, drawers and hanging objects.

### Changed

- **Engine.** `Object::joints` with five types, built on Jolt's constraints. An object can have several joints, because a bridge must hold at both ends. The type is named `BodyJoint`: `Joint` is a bone in `animation.hpp`. `place` wakes what hangs on a moved body, and `enable` switches its joints off and on. `removeInvalidJoints` cleans up after a body change.
- **Files.** An optional `JOINTS` section after `COLLIDERS`.
- **Studio.** Joint fields, `joint`, `unjoint` and `body` commands, and an overlay with anchors, axes, limits and ropes.

### Verified

Engine tests 4/4. The core test measures a pendulum, a door at its limits, a drawer, a slack and a tight rope on a moving support, a weld and a bridge with two ends. It also checks copies, deletion, prefabs, files and refused values. All ten script suites passed. A scene with a bridge, a door, a drawer and a lamp was inspected while editing (D3D11) and during simulation (Vulkan, OpenGL).

### Left

- No motors, springs or breaking joints.
- Ropes show only in the overlay. They are straight and have no mass.
- The scripted clicks do not operate the joint fields. The commands are tested instead.
- In the worktree without `build/`, a new branch removes the demo data that Git tracks there. Copy `ThirdParty/bgfx/examples/runtime` into `build/cmake/bgfx` and run render.cmd before Test.ps1 and TestSwitch.ps1.

## 2026-12-21 (23) — Collision shapes

Next roadmap item. All models collided as their bounding box, so nobody could walk through an arch or a door.

### Changed

- **Engine.** `Object::collider` selects box, sphere, capsule, convex hull or exact mesh. `colliderEdges` returns the outline of the shape. `Collider::Auto` keeps the old behavior.
- **Files.** An optional `COLLIDERS` section after `LOOK`. Unknown text after the known sections is still an error.
- **Studio.** Shape picker in the Inspector, `collider` command, true outlines in the overlay, and shape errors in the scene report. A change to Dynamic or Trigger replaces the exact mesh with a hull, because Jolt cannot move an exact mesh.

### Verified

Built from an empty build folder in a separate worktree. Engine tests 4/4. TestDeveloper (now sets and saves shapes), TestStudio, TestCourse, TestCampaign, TestDirector, TestWorld, TestSlipline, TestEmberline, Test and TestSwitch passed. A picture with a box, a capsule, a hull and an exact mesh on the same arch was inspected on the three APIs.

### Left

- Each body builds its own shape. Many copies of a detailed model make the start of a simulation slower. This was not measured.
- Mesh triangles are solid from the side that their normals point to.
- The emulated clicks do not operate the shape picker. The `collider` command is tested instead.

## 2026-12-21 (22) — Studio: developer tools and a cutscene editor

Olle asked for the next stage of the editor: more features, capabilities and developer menus. Studio could not yet use fog, cutscenes or the walking character that the engine gained for Emberline.

### Changed

- **Developer menu.** Command line, performance panel with GPU time for each pass, scene report, render views, overlays, simulation speed, walk mode and screenshots. `--run file` runs commands at start.
- **Cutscene editor.** Edits `.sequence` files on a timeline with a preview.
- **Editing.** Fly camera, copy and paste between tabs, drop to floor, repeat.
- **Look saved in the level.** Exposure, bloom, FXAA, ambient occlusion and fog were session settings. `Level::look` stores them in a `LOOK` line after the asset table, only when they differ from the defaults, so existing files do not change.
- **Engine.** `Lighting::show`, `Lighting::mesh`, a distance from `pick`, `PostSettings::validate`, and `Sequence::text`, `sort` and `save`.
- **Guide.** [Studio-developer.md](Studio-developer.md).

### Verified

Engine tests 4/4 (core, D3D11, Vulkan, OpenGL), with new checks for the look, sequence round trips and all ten render views. New TestDeveloper drives the tools with clicks and keys. TestStudio, TestCourse, TestCampaign, TestDirector, TestWorld, TestSlipline, TestEmberline, Test and TestSwitch passed. Pictures were inspected at 1280 x 720, 960 x 600 and 150% scale, and render views on the three APIs.

### Left

- Overlays draw over the scene and are not hidden by it.
- Studio moves actors but does not play their character clips.
- Running the engine's test programs at the same time fails, because they share a temporary file. CTest runs them in sequence by default.

## 2026-12-21 (21) — Emberline, the opening of a story adventure

Olle asked for a 3D story game in the genre of cinematic climbing adventures, starting with one section, and for the engine to gain what the game needs. Characters, story, place and look are original.

### Changed

- **Emberline.** Opening cutscene, a jump, a climbing wall, a bridge that falls behind the player, a light and mirror puzzle, closing cutscene. Checkpoints, subtitles, objectives, keyboard, mouse and gamepad. See [Emberline.md](../../Engine-My-Games/Emberline/README.md).
- **Engine.** Character controller, skeletal animation with reach, cutscene sequences, height fog, an audio stream, textures made in code and meshes that change each frame. Fixed bodies can move or be switched off. All have core tests except the audio stream, fog and textures, which the game's pictures cover.
- **SSAO** fades out from 25 to 60 m. Its half-size depth made stripes on distant surfaces.
- **Silent captures.** Emberline, Slipline and automated Studio runs make no sound when they take pictures. Olle asked for this.

### Verified

Engine tests 4/4 (core, D3D11, Vulkan, OpenGL). TestStudio, TestCourse, TestCampaign, TestDirector, TestWorld, TestSlipline, TestEmberline, Test and TestSwitch passed. The bot finishes the section in 115 s without a fall. It also finishes after a fall with the bridge. Pictures of each part were inspected; the three APIs were each used for some of them. Posted key presses started the game, skipped the cutscene, walked and paused. On this computer at 1280 x 720 with D3D11, the first pictures came about 2 s after start, and frames took 14.3 ms with vertical sync in three places.

### Left

Not tested: a physical gamepad, mouse look by hand, sound by ear, and the feel of the movement with a person.

## 2026-12-21 (20) — Slipline turns harder

Olle found that the car turned too little. Cornering and grip are about 55% higher on asphalt, dirt and ice, and the steering reacts faster. `SliplineChecks` now models key taps of 0.1 s. The higher speeds showed two track problems: the car flew over a checkpoint on Cold Front, and landings after long jumps were too narrow. Both are corrected on Cold Front and Overhang. Records use `SLIPLINE2`, because old input gives a different run. The game ignores older records.

## 2026-12-21 (19) — Slipline, a time-attack racer

Olle asked for a more advanced driving game in the style of an arcade time-attack racer. It is a separate client with its own name, tracks and look. Highland is unchanged.

### Changed

- **Slipline.** Five tracks from text files, with loops, jumps, banks, boosts, dirt and ice. Medals, checkpoints, ghosts, saved records, keyboard and gamepad input, streamed synthesized sound. See [Slipline.md](../../Engine-My-Games/Slipline/README.md).
- **Car model.** A kinematic model on a sampled road frame, at 120 Hz. It does not use Jolt: records are input lists, so each run must replay exactly.
- **Engine.** `Lighting::setMesh` adds meshes made in code. Before, the lit renderer loaded meshes from files only.

### Verified

- `SliplineChecks`: track file errors, loop contact and falling, jumps, surface order, drift, rails, boost, respawn. For each track: no self-crossing, a clean autopilot run, an identical replay, a clean run with keyboard-only steering, and record save, reload and rejection.
- `TestSlipline.ps1`: a finished run with its saved record, and pictures on D3D11, Vulkan and OpenGL.
- Key messages sent to the window: track selection, driving, pause, and the automatic respawn.
- BuildEngine (4 of 4), TestStudio, TestCourse, TestCampaign, TestDirector, TestWorld, TestSwitch and Test pass.

### Left

- Not tested: a physical gamepad, and the sound by ear. The handling needs tuning by a person.
- Ambient occlusion is off in Slipline. Its half-size depth makes stripes on distant surfaces.
- Cars do not touch each other. Records are local.

## 2026-12-21 (18) — Collision layers, triggers, contact events and ray casts

Olle asked to continue the roadmap without changing the UI. Engine work only. The Phase 2 import cache waits: the samples are 267 B to 6.6 KB, so there is no slow import to measure.

### Changed

- **`Object` fields.**
  - `layer` is 0 to 15.
  - `collides` is a 16-bit mask of the layers the object collides with. A pair collides only when each one's mask includes the other's layer.
  - `trigger` makes the object a sensor. A trigger must be a Fixed body; `validate` rejects other bodies.
- **Level format.** LEVEL9 appends `layer collides trigger` to each object record. LEVEL4 to LEVEL8 still load, with the defaults (layer 0, all layers, not a trigger).
- **Physics.**
  - Jolt's table filters were replaced by its mask filters (`ObjectLayerPairFilterMask`, `BroadPhaseLayerInterfaceMask`, `ObjectVsBroadPhaseLayerFilterMask`). Runtime/CMakeLists sets Jolt's `OBJECT_LAYER_BITS 32`: 16 bits for the group and 16 for the mask.
  - A `ContactListener` records begin and end events under a mutex. `Physics::contacts()` drains them. Pairs are ordered `a < b`, with a flag when a trigger is involved.
  - `Physics::raycast(from, direction, length, layers)` uses the narrow-phase query, with a layer filter and a body filter that skips sensors. The normal faces the ray. A zero direction or a bad length throws.

### Verified

- `Scripts\BuildEngine.cmd`: 4 of 4. The new core test builds a floor, a box that lands on it, a box on layer 2 that ignores layer 0 and falls through, and a box that falls through a trigger and lands. It checks:
  - the resting heights;
  - begin events for both landings, and begin and end events for the trigger;
  - no event for the ignored pair, and that `contacts()` drains;
  - ray hits (floor top at distance 3 with an upward normal, the box's left face with a −X normal);
  - misses for a filtered layer and a short ray;
  - the LEVEL9 round trip, and the errors for a zero ray and a Dynamic trigger.
- `Scripts\BuildWorld.cmd`, TestStudio (including play and simulation), TestWorld, Test and TestSwitch pass.

### Not verified

- Behaviour with many bodies; there is one broad-phase layer for all bodies. Studio has no controls for these fields yet. A level saved now (LEVEL9) does not open in older builds.

### Notes for the next session

- Engine-only candidates: capsule, convex hull and mesh colliders; a character controller on the ray and contact API; joints. The Inspector fields for layer, mask and trigger wait until UI work is allowed again.

## 2026-12-21 (17) — Repository layout and typed project folders

### Changed

- **Repository.** The top level now holds only the folders below plus `Studio.cmd`, `Highland.cmd`, `README.md` and `CMakeLists.txt`. Entries before this one use the old paths.

  | New place | Old place |
  |---|---|
  | `Studio/` | `Runtime/editor/` |
  | `Highland/` | `World/` |
  | `ThirdParty/` | `bgfx`, `bx`, `bimg`, `bgfx.cmake`, `tinyrenderer` from the root; `JoltPhysics`, `tinyobjloader` from `Runtime/thirdparty` |
  | `Scripts/` | every build and test script from the root |
  | `Docs/` | `ROADMAP.md`, `DEVELOPMENT_LOG.md` and `Runtime/STUDIO.md` (now `Docs/Studio.md`) |
  | `build/engine` | `build-engine` (removed, rebuilt) |
  | `build/logs` | the old root `*.log` files |

  - `Runtime/assets` and `Runtime/shaders` stay put, because saved levels store paths to them.
  - Scripts now `cd` to the parent of `Scripts/`, and PowerShell scripts use `$EngineRoot`, so they run from any folder.
  - The bgfx.cmake hook includes `../../Runtime`, `Studio/Studio.cmake` and `Highland/Highland.cmake`. `compile.ps1` uses `ThirdParty/bgfx/src`.
- **Projects.** New projects get `Assets/Models`, `Assets/Textures`, `Assets/Materials`, `Assets/Prefabs` and `Levels`. The engine functions:
  - `assetFolder(file)` maps an extension to its folder.
  - `copyAssets(copies)` copies files with their `.meta` IDs and rewrites references between the copies, so the sample prefab points at `../Materials/steel.material`.
  - `starterLevel(models, textures)` takes the two folders. The one-folder overload remains.
- **Test reliability.** Under `--ui-test`, the Delete dialog waits for its user scan. After a cold rebuild the scan was slower than the fixed click frame, so the click hit a disabled button.

### Verified

- `Scripts\build.cmd` (full rebuild from cleared caches: bgfx, demos, CPU renderer, Highland, Studio) and `Scripts\BuildEngine.cmd` (fresh `build/engine`, 4 of 4).
- The core test "Projects" now covers typed folders, ID copies and the rewritten prefab reference.
- TestStudio, TestWorld, Test and TestSwitch pass from `Scripts/`.
- The hub test expects 0 loose files at `Assets` and checks `Assets/Models/beacon.glb`, `Assets/Textures/grid.ppm` and `Assets/Prefabs/crate.prefab`.
- Inspected Content in a new project: Materials/, Models/, Prefabs/, Textures/.

### Not verified

- Old local layouts: a `Studio.layout.ini` or `Highland.scene` in the root is unaffected. External shortcuts to the old script paths will break.

## 2026-12-21 (16) — Projects and the project hub

### Changed

- **Engine (`src/project.cpp`).**
  - `Project` reads and writes `project.engine`: `PROJECT1`, the quoted name, and the quoted start level, which must stay inside the folder.
  - `createProject` refuses folders that are not empty and names with path characters. It makes `Assets/` and `Levels/`. The sample template copies the engine's sample assets, with their `.meta` IDs, and saves the starter scene, so the project stands alone.
  - The recent list (`RECENT1`, folder, name, time) is written atomically through a `.tmp` file.
  - `starterLevel(assets)` moved from Studio to the engine.
- **Studio.**
  - `engineRoot` is the start folder. Shaders, `Studio.layout.ini`, `Studio.projects` and `ui.log` resolve against it. Opening a project makes its folder the working folder, so Content, saving and level paths are the project's.
  - Studio starts in the hub unless `--project <folder>` names one. The hub lists recent projects, newest first, with the time last opened. Missing folders show in red.
  - A row's right-click menu: Open, Show in Explorer, Remove from list. Remove changes only the list.
  - New project...: name, location (Browse... uses `SHBrowseForFolderW`, now linking ole32), and the sample scene or an empty level.
  - The editor's new "Projects" button returns to the hub. It refuses while a tab has unsaved changes and names those tabs.
  - "Continue without a project" (or "Back to editor") keeps the old engine-folder workflow.
- **Fixes on the way.**
  - The start level is loaded after the folder change, so its relative asset paths resolve inside the project. It is restored if loading fails.
  - Content's thumbnail, preview and usage workers now capture absolute paths when they start, and are drained before any folder change.
  - The thumbnail and preview caches are cleared on switch, because their keys are project-relative.
- **Tests.**
  - Core test "Projects": sample and empty templates, start-level paths inside the project, refusals (folder not empty, bad name, missing file, start level outside the project), and the recent list round trip.
  - TestStudio runs a hub schedule (`--hub`): New project "Test Game", Create, Projects, reopen, Projects, right-click, Remove from list. Expected `4 14 0 0 0 0 0,34 10 0 0 1 5 0,46 10 0 0 0 1 1,60 10 0 0 1 5 0,90 10 0 0 0 0 1`. The script also checks the project files, that the level has no `Runtime/assets` paths, and the emptied list.

### Verified

- BuildEngine (4 of 4), BuildWorld, TestStudio, TestWorld, Test and TestSwitch pass. No stray files in the repository or `Runtime/assets`.
- Inspected these frames: the empty hub, the list with one project, the New project dialog, and the editor in the new project (Main.level tab, Content at Assets, textured floor).

### Not verified

- The folder picker, Add existing... and Show in Explorer open native dialogs that automated runs do not click. A non-ASCII project path goes through `std::filesystem::path::string()` in places, which uses the ANSI code page on Windows.

### Notes for the next session

- Possible follow-ups: per-project settings (default level, environment), renaming or deleting a project from the hub. Phase 2: persistent dependency index and import cache.

## 2026-12-21 (15) — Scene tabs

### Changed

- **Studio state.**
  - The active scene stays in Studio's existing members, so every feature works on it unchanged.
  - Other open scenes are `Scene` records holding the level, undo and redo, file, selection, revision counters and camera. `switchTo` stashes the active scene and restores the chosen one, then requests its assets.
- **Tab bar.**
  - The tab bar is the first row of the Toolbar window. The default layout's top split grew from 13% to 19% for it. Existing `Studio.layout.ini` files keep the old height until Reset layout.
  - Tabs show `*` and ImGui's unsaved dot. "+" opens an empty "Untitled N.level". Tabs are disabled during play and while the gizmo drags.
  - ImGui applies a tab selection made in code one frame late. Studio forces the selection for two frames (`selectTab`). Without that, a new tab switched straight back to the old one.
- **Opening and closing.**
  - A `.level` from Content or a dropped `.level` opens in a new tab, or shows its existing tab. Open... still replaces the current tab after the unsaved-changes prompt.
  - Closing a tab (its x, or a middle click) activates it, then runs the usual Save / Don't save / Cancel prompt. Closing the last tab leaves an empty scene.
- **Safety.** Autosave also writes background tabs with unsaved changes to `<file>.autosave`. On exit, Studio stops play and walks every tab with the existing recovery-save and question.
- **UI test.** Five new steps: "+", "+ Box", the Studio.level tab, a middle click on "Untitled 1.level", and Don't save. Expected log lines run through `290 14 1 0 1 0 5`, and the script requires "Closed Untitled 1.level" in Studio.log. The harness can middle-click. The screenshot moved to frame 290.

### Verified

- BuildWorld.cmd, TestStudio (0 objects in the new tab, 1 after + Box, 14 with selection and material links back on Studio.level, closed after the prompt), TestWorld, Test, TestSwitch and BuildEngine (4 of 4) pass.
- Inspected D3D11 (tab row with close button and "+", toolbar below it) and OpenGL in play (tabs shown disabled).

### Not verified

- Exit prompts for several unsaved tabs and background autosave: automated runs skip both. Both reuse the single-scene code, called once per tab.

### Notes for the next session

- Phase 4 remaining: projects (split the engine's resource folder from the project's content root). Phase 2: persistent dependency index and import cache.

## 2026-12-21 (14) — Dependency queries, Delete in Content

### Changed

- **Engine.**
  - `assetDependencies(file)` returns the files that a `.level`, `.prefab` or `.material` refers to directly. An instance refers to its prefab file, not the prefab's parts. An object with a material file refers to that file, not its textures.
  - `findDependents(root, file)` scans levels, prefabs and materials under `root` and returns those that refer to the file. Files that fail to load are skipped with a warning.
- **Studio.** In Content, right-click a file and choose Delete...
  - The dialog finds users on a worker thread. While it searches, it shows "Checking which files use it..." and Delete is disabled.
  - It then lists up to 8 users, one per line, plus "the open level" when it uses the file.
  - Delete moves the file and its `.meta` to the Recycle Bin with `SHFileOperationW` and `FOF_ALLOWUNDO` (Studio now links shell32). Automated runs delete permanently, so tests leave nothing in the bin.
  - The asset's cached thumbnail or preview is released.
- **UI test.** Right-clicks `steel.material`, chooses Delete..., confirms, and expects 0 listed files at frame 245. The script checks that the file and its `.meta` are gone, and that Studio.log names the users: `Runtime/assets/crate.prefab, Studio.level, the open level`.

### Verified

- BuildEngine.cmd: 4 of 4, with a new core test "Dependencies" (prefab instance, material file, reverse lookups).
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass. The repository's sample assets are unchanged.
- Inspected the dialog in extra runs captured at frames 232 (still searching, Delete disabled) and 236 (three users listed as bullets). An earlier single-line list was replaced because it made the dialog too wide.

### Not verified

- The Recycle Bin path itself: automated runs use permanent delete by design. The scan cost on large projects was not measured (one full scan per Delete).

### Notes for the next session

- Phase 4 remaining: multiple scenes and projects. Phase 2: persistent dependency index, import cache.

## 2026-12-21 (13) — Rendered previews, roadmap table repair

### Changed

- **ROADMAP.md repair.** 112 blank lines sat between table rows, so most tables did not render as tables. Removed them, and fixed two stale rows (keyboard shortcuts test, material format).
- **Engine.**
  - `previewLevel(file)` builds a one-asset level: an OBJ, a glTF or GLB file, a prefab, or a material on a sphere. Bodies are off and shadows are off.
  - `previewCamera(level, fov)` frames the visible objects' mesh bounds from above and to the side.
- **Studio.**
  - Content rows for models, prefabs and materials show a rendered 64 px preview, drawn at 32 px. Worker threads build the scenes, at most three at a time.
  - A second `Lighting` instance loads one preview's assets at a time, then renders it once with SSAO and bloom off. Each preview goes into its own framebuffer, at views 200 and up.
  - On backends with a bottom-left origin (OpenGL), the preview is drawn with flipped UVs.
  - Preview framebuffers and the second `Lighting` are destroyed before bgfx shuts down.
- **UI test.** TestStudio requires "Rendered preview crystal.obj" and "Rendered preview steel.material" in Studio.log.

### Verified

- BuildEngine.cmd: 4 of 4, with a new core test "Previews" (OBJ framing, material sphere, prefab and GLB scenes, an image refused).
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass. No new `.meta` files in the repository.
- Inspected D3D11 (steel material sphere), Vulkan and OpenGL (beacon, crate and crystal previews). The OpenGL and Vulkan icons match in orientation, compared zoomed side by side.

### Not verified

- Cost with many models: one preview loads per frame cycle and its framebuffer is never freed, as with image thumbnails (marked `shortcut:`).

### Notes for the next session

- Phase 4 remaining: multiple scenes and projects, delete in Content. Phase 2: dependency graph and import cache.

## 2026-12-21 (12) — Stable asset IDs and rename

### Changed

- **Engine.**
  - `assetId(file)` reads or creates `<file>.meta` (`ASSET1 <32 hex>`, random 128 bits).
  - `findAssets(root)` maps IDs to files, skipping dot folders and stopping after 200,000 entries.
  - `moveAsset(from, to)` moves a file and its sidecar.
- **Formats.**
  - Level saves (LEVEL8, which prefabs also use) and material saves (MATERIAL2) record the ID of every referenced file in a trailing `ASSETS` table.
  - On load, a reference whose file is missing is looked up by ID. The scan starts at the nearest folder that contains both the referencing file and the old path, and is cached per load.
  - The level loader now loads linked material files and rebuilds prefabs after relinking. Older versions still load.
- **Studio.** In Content, right-click a file and choose Rename... The new name must keep the extension. The file moves with its `.meta`, and references in the open level (models, textures, environment, material files, prefabs, glTF `#` keys) point to the new path.
- **Sample assets.** Committed `.meta` files for every file in `Runtime/assets`, so IDs are the same on every clone. Before this, a core test created two of them in the repository on its first run.
- **UI test.** The harness can right-click. New steps: right-click `steel-crate.prefab`, choose Rename..., type `crate.prefab` over the selected name, press Enter, then Ctrl+S. The script checks that the saved level names `Runtime/assets/crate.prefab` and not `steel-crate`, and that the `.meta` moved. The screenshot moved to frame 215.

### Verified

- BuildEngine.cmd: 4 of 4. The core test "Asset IDs" covers:
  - a model moved with `moveAsset` and a texture folder moved by hand, which are found on reload, including through a linked material file;
  - a file whose `.meta` was taken away, which stays unresolved;
  - ID stability, `findAssets` results, and rejection of an invalid sidecar.
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass. After the rename, `crate.prefab.meta` kept the committed ID. Inspected D3D11: "Prefab crate.prefab" on the instance.

### Not verified

- Scan cost on large projects: each load scans at most once per folder, but nothing was measured. Two files with the same ID (a copied .meta) resolve to whichever the scan meets last.

### Notes for the next session

- Saving a level now writes `.meta` files next to every asset it references, including assets outside the project folder.
- Phase 4 remaining: model previews, multiple scenes, delete in Content. Phase 2: dependency graph and import cache.

## 2026-12-21 (11) — Prefabs

### Changed

- **Engine.**
  - `savePrefab(level, root, path)` writes an object and its descendants as a level file, with the root at the origin.
  - `loadPrefab` returns the objects and requires exactly one root. A depth guard stops a prefab that names itself.
  - `Object::prefab` marks an instance root. The level format is now LEVEL7: each record ends with the quoted prefab path. Older versions still load.
  - `refreshPrefabs(level, keepMissing)` rebuilds each instance's parts from its file, and `Level::load` calls it. The root keeps its name, transform and parent and takes everything else from the prefab. Rebuilt parts move to the end of the object list, and nested prefab links are cleared.
- **Studio.**
  - A `.prefab` in Content places an instance at the orbit target.
  - The Inspector shows Apply and Unlink for an instance, and Save as prefab... for any other object. Apply writes the instance to its file and rebuilds every instance in the level.
- **Sample content.** `Runtime/assets/steel-crate.prefab`, a crate and lid that both use `steel.material`.
- **UI test.** Double-clicks the crate in Content (frame 162) and expects 14 objects and 5 objects using steel.material. Earlier log lines now list 6 files. The screenshot moved to frame 175.

### Verified

- BuildEngine.cmd: 4 of 4. The core test "Prefabs" saves a crate, places two instances, edits the prefab and reloads (both lids updated, root positions and the renamed root kept). It also covers the missing-file fallback, the strict mode error and the two-root rejection. The header check now expects LEVEL7.
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass. Inspected D3D11: Apply and Unlink with the prefab name, and "steel.material, 5 objects". The prefab row was reordered after the first capture clipped Unlink.

### Not verified

- Apply and Save as prefab... in the running editor (Apply rewrites a file, and Save as prefab... opens the Windows dialog).

### Notes for the next session

- Phase 4 remaining: model previews, stable asset IDs (also Phase 2), multiple scenes, per-part prefab overrides.

## 2026-12-21 (10) — Reusable material files

### Changed

- **Engine.**
  - `loadMaterial` and `saveMaterial` read and write MATERIAL1 files, with texture paths relative to the file. Loading checks the values with the same rules as a level, plus metallic and roughness in 0..1.
  - `Object::materialFile` links an object to a file. The level format is now LEVEL6: each object record ends with the quoted, level-relative material path. LEVEL1 to LEVEL5 still load.
  - `Level::load` replaces a linked object's material with the file's values. If the file is missing or invalid, it logs a warning and keeps the values stored in the level.
- **Studio.**
  - A `.material` in Content (double click, or drop on the 3D view) links every selected object.
  - The Material section shows the file and how many objects use it, with Detach. Unlinked objects get Save as material..., which writes a file and links the selection.
  - Each frame, the primary object's material is copied to all objects linked to the same file.
  - Save writes each linked material file before the level. Autosave does not write material files, so a crash loses unsaved material edits on recovery: the file's older values win.
- **Sample content.** `Runtime/assets/steel.material`.
- **UI test.** Searches "steel", double-clicks the material to link the three selected objects, and presses Ctrl+S. Every log line has a seventh column, the linked-object count. The script also checks that the saved Studio.level refers to steel.material. The screenshot moved to frame 160.

### Verified

- BuildEngine.cmd: 4 of 4. The core test "Material files" covers the round trip, a level picking up an edited file, the fallback when the file is deleted, and an invalid file being rejected. The old LEVEL5 header check now expects LEVEL6.
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass. Inspected D3D11: "steel.material, 3 objects" and Detach in the Inspector; floor, plinth and crystal render as metal.

### Not verified

- Save as material... (Windows dialog) and Detach have no automated test.

### Notes for the next session

- Phase 4 remaining: prefabs, model previews, stable asset IDs (also Phase 2), multiple scenes. Consider having autosave keep pending material values.

## 2026-12-21 (9) — Content search and thumbnails

### Changed

- **Engine.** `thumbnail(image, size)` in `assets.cpp` returns a box-filtered copy whose longer side is at most `size`.
- **Search.** Content has a search box. A query matches file names case-insensitively in the current folder and below (at most 2,000 results). Results show their path relative to the current folder.
- **Thumbnails.** Image and environment rows show a 64 px thumbnail at 32 px. At most five decodes run at once on worker threads, and only for rows in view. The upload to bgfx happens on the main thread. Textures are destroyed before bgfx shuts down. Each row is one Selectable, with the icon and labels drawn on the window draw list. Moving the cursor after the row raised ImGui's "extend boundaries" error.
- **UI test.** Clicks the search box, types "grid" through entry's character input, and expects one listed file at frame 145. Every log line now ends with the listed-file count.

### Verified

- BuildEngine.cmd: 4 of 4, with a new core test "Thumbnails" (averaging, no upscaling, a tall image keeps its aspect ratio).
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass.
- Inspected D3D11 (search "grid", one row with its thumbnail) and OpenGL (full list, grid.ppm thumbnail). No ImGui warnings.

### Not verified

- Thumbnails for .hdr files: no .hdr file is in the test assets. Behaviour with thousands of images, because the cache has no eviction (marked `shortcut:` in `main.cpp`).

### Notes for the next session

- Phase 4 remaining: prefabs, reusable material assets, stable asset IDs (also Phase 2), multiple scenes, model thumbnails.

## 2026-12-21 (8) — Multiple selection, keyboard input fix

### Changed

- **Keyboard input (bug fix).** bgfx.cmake builds `example-common` without `USE_ENTRY=1`, which upstream's GENie build defines. Without it the ImGui wrapper never forwarded keys, typed characters or modifiers, and left docking off. So Studio's shortcuts (Ctrl+S/Z/Y/D, Delete, Q/W/E/R, F) and text fields such as object names never worked. `bgfx.cmake/cmake/bgfx/examples.cmake` now defines it for the common library, and the docking workaround in Studio is removed.
- **Engine.** `transformObjects`, `removeObjects` and `duplicateObjects` in `scene.cpp` (declared in `studio.hpp`):
  - `transformObjects` applies a world-space change and skips objects whose ancestor is also listed.
  - `removeObjects` re-parents children of a removed object to the nearest kept ancestor and keeps their world pose.
  - `duplicateObjects` links a copied child to its copied parent.
- **Studio.** `selected` is now the primary object, and `selection` holds every selected object. Click selects one, Ctrl toggles, Shift selects a range in the hierarchy, and Ctrl-click in the 3D view adds. Clone and Delete act on the selection. When more than one object is selected, a gizmo drag applies the primary's change, `inverse(old) * new`, to all of them, so the group turns and scales about the primary's pivot. The Inspector shows how many are selected and edits the primary.
- **UI test.** `EditorCheck` presses keys and modifiers through entry's input layer (`inputSetKeyState`; modifiers only count while a key is down, so `Key::None` carries them). New steps: click, Ctrl-click, Ctrl+D, Delete, click, Shift-click, Ctrl-click to remove. The log now has a fifth column, the selection size. The screenshot moved to frame 127.

### Verified

- BuildEngine.cmd: 4 of 4. Core test "Multi-object edits": group move with a listed child, quarter turn, remove of a middle parent keeping the grandchild's world position, duplicate of a parent and child.
- BuildWorld.cmd, TestStudio (expected log through `127 12 1 0 3`), TestWorld, Test and TestSwitch pass.
- Inspected the D3D11 capture: three rows highlighted, "3 selected. Fields edit Crystal." in the Inspector, and the gizmo on the crystal.

### Not verified

- A group gizmo drag in the running editor: only the engine function behind it is tested. Typing into a text field was not exercised, although it now receives characters through the same path as the tested keys.

### Notes for the next session

- Phase 4 remaining: Content thumbnails and search, prefabs, reusable material assets, stable asset IDs (also Phase 2), multiple scenes.

## 2026-12-21 (7) — Dockable Studio, content browser, snapping

### Changed

- **Docking.** Studio's fixed panels are now dockable windows named Scene, Inspector, Toolbar, Content and Console. They dock over a dock space with a transparent centre.
  - `layout()` builds the default layout with DockBuilder when no layout exists, or when the user clicks Reset layout.
  - Layouts persist in `Studio.layout.ini`. Automated runs never read or write it.
  - bgfx's ImGui wrapper sets its config flags only when built with `USE_ENTRY`, so docking was off. Studio now enables `ImGuiConfigFlags_DockingEnable` itself, and `layout()` skips DockBuilder if docking is off. Without that, DockBuilderAddNode dereferenced a null node.
- **Viewport rectangle.** `Lighting::render` takes x and y for the final image. Studio passes the dock centre's rectangle, uses views from 1, and clears the whole window on view 0. Camera aspect, picking rays, orbit panning and the ImGuizmo rectangle use the same rectangle.
- **Content browser.** Shows folders and model, image, environment and level files under the working folder, starting in `Runtime/assets`. Double click imports through the same path as a dropped file. Items drag as a `STUDIO_ASSET` payload: drop on the 3D view to import, or on Material's Texture... button to set the texture.
- **Snapping.** The toolbar's Snap checkbox has move, rotate and scale steps, passed to `ImGuizmo::Manipulate`. Ctrl inverts it while dragging.
- **UI test.** `EditorCheck` no longer clicks fixed coordinates. Studio marks widgets by name (`check.mark`), and the test clicks their recorded centres, so layout changes do not break it. A new step double-clicks `crystal.obj` in Content and expects 12 objects at frame 85. Studio exits three frames after the frame-85 screenshot, so later checks never run.
- **Symbols.** The Studio target now builds with `/Zi` and links with `/DEBUG /OPT:REF /OPT:ICF`, so the bx crash handler prints function names. That is how the docking crash was found.

### Verified

- BuildEngine.cmd: 4 of 4. A new GPU test renders into the right half of a target cleared to black. On D3D11, Vulkan and OpenGL, the left half had 0 lit pixels and the right half had 8,192 of 8,192.
- BuildWorld.cmd, TestStudio (all UI steps including the content import), TestWorld, Test and TestSwitch pass.
- Inspected the D3D11, Vulkan and OpenGL captures. The panels are docked with tabs, and the scene is centred in the viewport rectangle with the correct aspect ratio. The gizmo sits on the selected crystal, and Content lists the four assets with type tags.

### Not verified

- Dragging panels and splitters, persistence of `Studio.layout.ini` across runs, drag-and-drop from Content, and snapping were not exercised by a test (only by code review). The render targets are recreated whenever the viewport size changes, for example during a splitter drag. The cost of that was not measured.

### Notes for the next session

- Phase 4 remaining: multiple selection (selection is one index everywhere), thumbnails and search in Content, prefabs and reusable material assets, stable asset IDs (also Phase 2), multiple scenes.

## 2026-12-21 (6) — Image-based lighting and sky background

### Changed

- **Environment.** New `src/environment.cpp` with `buildEnvironment(file, zenith, horizon, ground)`. The source is a file through the new `readRadiance` in assets.cpp (stb `loadf`; LDR files are converted to linear light), or a procedural gradient sky. It returns:
  - a 9-level equirectangular radiance chain, 256 × 128 down to 1 × 1, where level k is prefiltered for roughness min(k/5, 1) with a Phong lobe of equal GGX width, convolved from a 64 × 32 copy, with only rows inside the lobe visited;
  - irradiance as 9 spherical-harmonic coefficients with the basis and cosine-lobe constants folded in.
  The method follows the split-sum approach (Karis 2013) and Ramamoorthi and Hanrahan (2001). No code was copied.
- **Lighting.** `request` starts the environment build on a job, like other assets. `poll` uploads it as an RGBA16F mip chain. Until it arrives, a flat stand-in matches the old constant ambient. `prepare` waits for it. Failures are reported through `failures()`.
- **Shading.** `fs_lit` replaces `base × 0.095` with SH diffuse plus prefiltered specular, using `texture2DLod` at roughness × 5 and Karis's 2014 analytic environment BRDF. The result is scaled by `Level::ambient` (default 0.4), material AO and SSAO.
- **Sky.** In the HDR path, `vs_sky`/`fs_sky` draw the environment on the far plane (LEQUAL), using bgfx's `u_invViewProj`. `draw` keeps the camera clear color.
- **LEVEL5.** The LEVEL4 header gains ambient, three sky colors and a quoted environment path, relative to the level file. LEVEL1 to LEVEL4 still load.
- **Studio.** Lighting section: environment name, an Ambient slider, Zenith, Horizon and Ground colors, Environment... (a file dialog) and Use sky. Dropping a .hdr file sets the environment. Studio requests a rebuild once no control is active and the settings differ from the last request, which also covers undo and redo.

### Fixed during the session

- **Vulkan stack overflow** (0xC00000FD before any output). The GPU test held about 25 frame captures of 64 KB each as `std::array` values on the stack. Captures are now heap vectors. After the fix, 4 repeated runs per backend passed.
- **OpenGL sky check.** The test read pixel 0 as the top-left. OpenGL reads rows bottom-up, so the test now picks the row by `originBottomLeft`.
- **Link error.** stb is compiled with `STB_IMAGE_STATIC` in assets.cpp, so environment decoding goes through `readRadiance` there.

### Verified

- BuildEngine.cmd: 4 of 4.
  - Core: the default sky gives more than twice the blue irradiance from above as from below, and 9 mips. A uniform RGBE file of 4.0156 (stb's half-step decode) gives irradiance π L within 0.05 and radiance L at levels 0 and 4. A missing file throws. LEVEL5 keeps a relative environment path, ambient and colors.
  - GPU, identical on all three backends within a few pixels: the background is blue. Ambient 0 versus 0.4 changes 3,842 pixels. A grid image as environment changes about 16,170.
- BuildWorld.cmd built Studio, Highland and WorldChecks. TestStudio, TestWorld, Test and TestSwitch pass. Studio saves LEVEL5.
- Inspected the Vulkan and OpenGL captures: the copper spheres reflect the blue sky above and the dark ground below, the background shows the horizon color, and the environment panel labels fit.

### Not verified

- A real HDR photo environment (none is in the repository; licensing for one is still to be decided). Hot reload of the environment file. The Environment... and Use sky buttons were not clicked by a test.

### Notes for the next session

- Earlier pixel counts moved slightly (for example bloom 2,520 → about 7,130) because the background is now a sky gradient instead of a flat color.
- Rendering phase status: frame graph, HDR, bloom, ACES, FXAA, lights, CSM, SSAO and IBL are done. The remaining rendering items are optional polish: clustered lights, local-light shadows, a depth-aware AO blur, TAA. The next phase is probably Phase 4 (editor: docking, asset browser with stable IDs) or Phase 5 (gameplay: components and scripting hooks).

## 2026-12-21 (5) — SSAO through the frame graph

### Changed

- **Frame graph.** A pass may read and write the same resource. That modifies the resource in place and orders the pass after the earlier writer. A second plain writer still throws.
- **SSAO.** `PostSettings::ssao` (on by default), `aoRadius` (0.6 m) and `aoStrength` (1.2). When on, `Lighting::render` adds three passes:
  - A depth prepass with `vs_lit` and an empty fragment shader, so the scene pass can test LEQUAL against identical depth and clear only color.
  - `fs_ssao` at half resolution, which rebuilds view-space positions from depth and normals from their screen derivatives, then takes 12 hemisphere samples rotated per pixel.
  - A 4×4 box blur.
  `fs_lit` multiplies only the ambient term by the AO (`s_ao`, sampler 6; a white texture when off and in `draw`). The approach follows the Crytek and Alchemy AO papers and LearnOpenGL's description. No code was copied.
- **Studio.** The Rendering section has an Ambient occlusion checkbox with radius and strength.
- **Diagnostics.** A graph pass that reads a resource without a texture throws with the pass and resource names.

### Fixed during the session

- A crash in Studio only (`invalid vector subscript`). The SSAO pass callbacks captured block-local variables by reference, but the callbacks run after `compile()`, when those variables no longer exist. The GPU test happened to read stale stack values that still worked. A new GPU test now renders with the default settings (SSAO, bloom and FXAA together).

### Verified

- BuildEngine.cmd: 4 of 4.
  - Core: a modify pass compiles to 2 live passes with separate slots, and a second plain writer throws.
  - GPU on D3D11, Vulkan and OpenGL: SSAO adds 3 passes (6 passes and 8 views without bloom or FXAA). It darkens 323 to 330 pixels and brightens none. The default settings give 14 passes.
- BuildWorld.cmd, TestStudio, TestWorld, Test and TestSwitch pass. I inspected the D3D11 and OpenGL Studio captures: contact darkening at the plinth base and under the objects, and no halos.
- **Cost.** OpenGL Studio went from about 850 to 730 FPS in the hidden 1280 × 720 window, so roughly 0.2 ms. This is a single-frame reading, not a benchmark.

### Not verified

- AO in motion, and at large depth ranges. The Studio AO controls were not clicked by a test.

### Notes for the next session

- Next steps: image-based lighting (a sky or environment cubemap with prefiltered specular, which replaces the constant 0.095 ambient); a depth-aware blur; clustered light culling; point and spot light shadows; stable asset IDs. Rendering is now far enough along that the Phase 4 editor work (dockable panels, asset browser) or Phase 5 gameplay would also be reasonable next.

## 2026-12-21 (4) — Light list, cascaded sun shadows, LEVEL4

### Changed

- **Lights.** `Level::lights` replaces `lamp`, `lampColor` and `brightness`. A `Light` has a type (directional, point or spot), position, direction of travel, color, intensity, range (0 means unlimited; otherwise a smooth inverse-square window as in glTF KHR_lights_punctual and UE4) and inner and outer cone half-angles. At most 16. Validation rejects zero directions, inner > outer and bad numbers. `fs_lit` loops over uniform arrays. `vs_lit` no longer computes the old point light vector.
- **Cascaded shadows.** `Lighting::drawShadows` renders three sun cascades into one 3072 × 1024 atlas (views first to first+2). Split distances mix 75% logarithmic and 25% linear up to `Level::shadowDistance` (default 60 m). Each cascade fits the bounding sphere of its frustum slice, rounded to 1/16 m, and snaps the projection to whole texels so shadows do not shimmer when the camera moves. The shader picks the cascade by view depth and filters 3×3 samples. This follows the common practice described in Microsoft's "Cascaded Shadow Maps" article and Valient's stable CSM talk. No code was copied.
- **Graph.** The cascades are now their own frame graph pass ("Sun cascades", 3 views) that writes an imported atlas, which the scene pass reads. `Lighting::draw` now uses 4 views (3 cascades + color).
- **LEVEL4.** The header has the sun, sun strength, shadow distance, shadow flag and light count, followed by one line per light. LEVEL1 to LEVEL3 still load: their point light becomes the first entry.
- **Studio.** The Lighting section has a shadow distance slider and a light list: type, position, direction, color, intensity, range, cone angles, Remove and + Light. Edits are undoable.

### Verified

- BuildEngine.cmd: 4 of 4. Core: LEVEL4 round trip with a spot light and shadow distance, and three invalid-light cases. GPU on D3D11, Vulkan and OpenGL, identical counts: directional light alone changed 8,951 pixels, a point light 8,820, the same point light with a 0.5 m range 0, wide versus narrow spot cone 8,681, and a 2 m shadow distance removed 372 shadow pixels. Earlier image checks unchanged except physics/shadow (2,090 and 364 versus 2,113 and 376) because the shadow technique changed.
- BuildWorld.cmd built Studio, Highland and WorldChecks. TestStudio, TestWorld, Test and TestSwitch pass. Studio saves LEVEL4. Inspected D3D11 and Vulkan captures: soft sun shadows under the spheres and plinth, point light unchanged, light list visible in the inspector.

### Not verified

- The + Light button and type changes in Studio were not clicked by an automated test. A seam at the cascade splits was not checked from a moving camera. Performance with 16 lights was not measured.

### Notes for the next session

- Studio's draw count now includes one draw per caster per cascade (33 in the starter scene, was 18).
- Next steps: SSAO as a graph pass reading depth; image-based lighting; clustered light culling if light counts grow; point and spot light shadows; stable asset IDs.

## 2026-12-21 (3) — Frame graph and HDR post-processing

### Changed

- **Frame graph.** New `Runtime/include/engine/graph.hpp` and `src/graph.cpp`. Passes declare reads and writes. Each created resource has one writer, declared before its readers. `compile()` keeps passes that an output depends on, keeps declaration order, assigns transient textures to slots that are reused after their last read, and counts bgfx views. The graph is API-independent. `Lighting::render` turns slots into bgfx textures (pooled, recreated only when a slot's size or format changes) and caches framebuffers by attachment set.
- **HDR pipeline.** `Lighting::render(level, poses, camera, w, h, PostSettings, firstView, framebuffer)` runs: shadow and scene into RGBA16F and D32F (2 views), bloom prefilter and up to 4 more downsamples to an 8-pixel minimum, tent upsamples back to half size, ACES tone mapping with exposure and bloom strength, then FXAA. Bloom strength 0 removes the bloom passes. FXAA off makes tone mapping write the output directly. `fs_lit` writes linear light when `u_maps.z` is 1. The HDR clear color inverts ACES and gamma, so the background shows the camera's sRGB clear color at exposure 1. New shaders: vs_screen, fs_bright, fs_down, fs_up, fs_tonemap, fs_fxaa (compile.ps1 builds them).
- **Stats.** Added `passes`, `culledPasses`, `targets` and `views`.
- **Studio.** Draws with `render`. The inspector's Rendering section sets exposure, bloom, threshold and FXAA for the session and shows the graph's pass, texture and view counts.

### Verified

- BuildEngine.cmd: 4 of 4. The core test builds a bloom graph and checks execution order, the culled debug pass, 7 views, 6 slots, the 3-pass graph without bloom, 2-slot ping-pong aliasing and the error for reading an unwritten resource. On D3D11, Vulkan and OpenGL the GPU test renders the beacon through the graph: 10 passes and 11 views with bloom, 3 passes without, 2 without FXAA. Bloom changed 2,520 pixels, exposure ×2 changed all 16,384 and FXAA changed 647, identical on every backend. The sky pixel matched 0x829cc6 within 3.
- BuildWorld.cmd built Studio, Highland and WorldChecks. TestStudio, TestWorld, Test and TestSwitch pass. Inspected the D3D11 and OpenGL Studio captures: ACES contrast, bloom on the highlights and the emissive caps, unchanged sky.
- **Cost.** In the hidden 1280 × 720 test windows Studio went from about 1,900 to 1,000 FPS (D3D11) and 1,550 to 850 FPS (OpenGL). That is roughly 0.5 ms for the HDR, bloom and FXAA chain. These are single-frame counter readings, not a controlled benchmark.

### Not verified

- Window resizing in Studio (targets are recreated when the slot sizes change, but no test resizes). Post settings are not saved in levels.

### Notes for the next session

- **Look.** ACES with exposure 1 is brighter than the old Reinhard path. The starter floor is close to white. Consider exposure about 0.8 or a darker floor when tuning the look.
- **Next steps.** Make the shadow map a graph resource. Multiple directional, point and spot lights (a light list in Level, a LEVEL4 format). Cascaded shadows. SSAO as a graph pass that reads depth. Stable asset IDs are still open.

## 2026-12-21 (2) — Non-blocking loading, portable levels, hot reload, culling

### Changed

- **Background loading.** `Lighting::prepare` is now `request` (start jobs, prune unused assets, return) plus `poll` (upload finished jobs on the render thread, log failures). `pending()` and `failures()` report state. `prepare` waits and throws the first failure for tools and tests. `draw` skips objects whose mesh is not uploaded and counts them in `Stats::loading`. It substitutes the always-resident white and flat-normal textures for images still loading or failed. The parsed-glTF cache is released when a batch finishes. Studio calls `request` on every level change and `poll` each frame, and shows "Loading N assets".
- **Portable levels.** Saving writes LEVEL3, which stores asset paths relative to the level file (glTF `#mesh` and `#image` suffixes and `@` built-ins are kept). Loading LEVEL3 resolves them against the level folder. LEVEL1 and LEVEL2 paths keep their working-folder meaning.
- **Hot reload.** `Lighting` records each asset file's time when its load starts. `reload(level, jobs)` drops changed assets, including failed ones, and requests them again. Studio calls it once per second.
- **Culling.** `Bounds` and `outside` moved from renderer.cpp to src/internal.hpp. `Lighting::draw` culls the color pass against the camera and shadow casters against the sun's orthographic volume. Studio shows the culled count.
- **Tests.** The core test catches exceptions and prints them instead of aborting.

### Verified

- BuildEngine.cmd: 4 of 4. The core test saves a level with absolute paths, checks the file holds `assets/crystal.obj` and `assets/beacon.glb#image0` with no drive letters, renames the folder and loads, reads and decodes from the new place. The GPU tests (D3D11, Vulkan, OpenGL) check that nothing draws before `poll` and all 3 beacon meshes draw after it. A missing model is reported, skipped and makes `prepare` throw. A box behind the camera is culled (queued 4, drawn 3, culled 1). For hot reload, a changed texture reloads, a corrupted one is reported and drawn with the white stand-in, and a fixed one recovers. Earlier pixel counts are unchanged, so culling removed nothing visible.
- BuildWorld.cmd built Studio, Highland and WorldChecks. TestStudio, TestWorld, Test and TestSwitch pass. TestStudio's Vulkan run reloads the LEVEL3 file saved by the D3D11 run. The frame shows the full scene with 0 culled and 18 draws.

### Not verified

- Hot reload and loading indicators in a manual Studio session. GPU time saved by culling. Large asset sets.

### Notes for the next session

- **Drive format.** D: is exFAT. `std::filesystem::equivalent` fails there with "The parameter is incorrect". Compare paths with `absolute(...).lexically_normal()`.
- **Next steps.** Stable asset IDs with sidecar metadata, then the rendering foundation: an HDR target with tone mapping moved out of fs_lit, a small pass graph over bgfx views, then multiple lights and cascaded shadows.

## 2026-12-21 — Core diagnostics, glTF import, material maps, Studio safety

### Changed

- **Core.** New `Runtime/include/engine/log.hpp` and `src/log.cpp`. They add `info`, `warn` and `error` with channels, a 512-entry in-memory history and an optional file sink. `ENGINE_ASSERT` throws `AssertionError`. `ENGINE_PROFILE` scopes publish per-frame totals through `profileFrame()` and `profileResults()`.
- **Transforms.** `engine::decompose(Matrix)` inverts `Transform::matrix()` (bx Euler order). The glTF importer and the Studio gizmo use it.
- **glTF 2.0 and GLB.** `src/gltf.cpp` uses cgltf 1.15 from `bgfx/3rdparty/cgltf` (MIT, already pinned with bgfx). `importGltf(path)` returns objects in parent-before-child order. Model keys are `<file>#mesh<M>.<P>`. Image keys are `<file>#image<I>` for embedded images or a resolved file path for external ones. Multi-primitive meshes become a group with one child per primitive. Nodes without a mesh become groups (empty `model`). glTF is right-handed, so the importer mirrors Z on vertices and node matrices, flips tangent handedness and reverses winding. Parsed files are shared by concurrent jobs. `releaseImports()` clears the cache at the end of `Lighting::prepare` and `Physics` construction.
- **Materials.** `Material` gained `surface` (metallic-roughness), `normal`, `occlusion`, `emission`, `emissive`, `normalScale` and `occlusionStrength`. `LitVertex` gained a tangent. `fs_lit.sc` does TBN normal mapping, multiplies metallic and roughness by the map, applies occlusion to the ambient term and adds emission before tone mapping. The shaders were recompiled for dxbc, spirv and glsl with Runtime/shaders/compile.ps1.
- **Level format.** Saving writes LEVEL2 with the new material fields. LEVEL1 files still load. Scale limits for objects without a body widened to 0.0001–10000 because glTF files commonly use 0.01. Bodies keep 0.05–1000. A group cannot have a body.
- **Studio.** Added Import model (OBJ, glTF, GLB). You can drop models, textures (applied to the selection) and levels on the window. Added shortcuts, the unsaved-change marker and prompt, autosave every 60 s, a recovery prompt on start, an exit prompt, and console and profiler panels. Studio.log is written in the working folder. Studio switched from `entry::processEvents` to `entry::processWindowEvents` to receive dropped files. The starter scene now includes Runtime/assets/beacon.glb.
- **Assets.** `Runtime/assets/make_beacon.py` writes `beacon.gltf` (data URIs) and `beacon.glb` (binary chunk) from the standard library.

### Verified

- BuildEngine.cmd: 4 of 4 CTest cases pass. The core test checks the decompose round trip, both beacon files (hierarchy, quaternion and matrix nodes, 0.01 scale, materials, embedded images, file tangents and computed tangents), out-of-range references, a hand-written LEVEL1 file, a LEVEL2 round trip, logging, assertions and profiling.
- GPU tests on Direct3D 11, Vulkan and OpenGL produce identical pixel counts. Emission changes 866 pixels and the normal map changes 2,359 of 16,384. The existing physics, shadow, light, metal and texture checks are unchanged (2113, 376, 7459, 462 and 8604).
- BuildStudio.cmd and BuildWorld.cmd build without errors. TestStudio.ps1 passes with the updated counts (the starter scene has 10 objects) and checks that the saved level references `beacon.glb#mesh1.0`. TestWorld.ps1, Test.ps1 and TestSwitch.ps1 pass.
- Inspected the Studio captures on all three backends. The beacon renders with checker albedo, bump normals, metal stripes and emissive caps. The console shows import and save messages. Studio reported 1,300–2,800 FPS with 9 objects and 18 draws on the test machine (NVIDIA, 1280 × 720, hidden window).

### Not verified

- Keyboard shortcuts, drag-and-drop, the unsaved-change dialogs, autosave and recovery were not exercised by an automated test or by hand. EditorCheck injects mouse input only.
- No large or third-party glTF files were tested. Khronos sample models are not in the repository.

### Notes for the next session

- **Agent shell.** This agent environment sets `NoDefaultCurrentDirectoryInExePath=1`, so `cmd` does not run `.cmd` or `.exe` files from the current folder. Run `Remove-Item Env:\NoDefaultCurrentDirectoryInExePath` before Test.ps1 and the launchers, and call build scripts by absolute path.
- **Next in dependency order.** Non-blocking `Lighting::prepare` (upload finished jobs each frame and draw what is ready), then persistent asset IDs with project-relative paths. Studio stores absolute paths from the file dialog, which blocks packaging. After that, frustum culling in `Lighting` and an HDR target with post-processing as the first render-graph passes.
