# Code from 100 engines

Asked by Olle on 2026-12-27: go through 100 open C++ engines, copy the code that makes AQUA better where the license permits it, and commit each integration on its own. The list and the prompt are in the vault (`Projects/Engine/AQUA-100-Claude.md`). The sources, licenses and changes of the code that came in are in [Borrowed-code.md](Borrowed-code.md).

**Status words.** *Copied*: source of this engine runs in AQUA, and the entry says if it was changed. *Test only*: a case or a reference from it is in the tests. *Design only*: an idea without source. *Skipped*: nothing suitable, with the reasons. *Blocked* and *Open* still need work.

**Now.** 57 copied, 5 design only, 38 skipped.

**Next action.** None: all 100 entries have a result. 57 have copied source that runs in AQUA (all changed to fit), 5 gave only an idea, 38 were skipped with a reason. Later ideas: fog of war (43 has one for tiles with six sides, so AQUA needs its own code). Not checked by hand: a real controller, IES files of lamp makers, letters from the real BMFont, a real character with spring bones, and how the new sounds sound.

| # | Engine | Revision | Status |
|---|---|---|---|
| 1 | [ezEngine](https://github.com/ezEngine/ezEngine) | `68df33e579` | Copied, changed |
| 2 | [Crown](https://github.com/crownengine/crown) | `df909afc81` | Copied, changed |
| 3 | [rbfx](https://github.com/rbfx/rbfx) | `90357695bb` | Copied, changed |
| 4 | [Open 3D Engine • Atom](https://github.com/o3de/o3de) | `c72d584e1b` | Copied, changed |
| 5 | [Wicked Engine](https://github.com/turanszkij/WickedEngine) | `f6e2196bf7` | Copied, changed |
| 6 | [OGRE-Next](https://github.com/OGRECave/ogre-next) | `eabd215893` | Copied, changed |
| 7 | [Lumix Engine](https://github.com/nem0/LumixEngine) | `b4490031ca` | Copied, changed |
| 8 | [bgfx](https://github.com/bkaradzic/bgfx) | `9c4e632e52` | Skipped |
| 9 | [Panda3D](https://github.com/panda3d/panda3d) | `f6514c6c1d` | Copied, changed |
| 10 | [Urho3D](https://github.com/urho3d/Urho3D) | `e0ce107356` | Copied, changed |
| 11 | [Godot](https://github.com/godotengine/godot) | `1d0a6fe97e` | Copied, changed |
| 12 | [Piccolo](https://github.com/BoomingTech/Piccolo) | `f5053707fe` | Skipped |
| 13 | [MxEngine](https://github.com/ASC-Community/MxEngine) | `599eb5f4e5` | Skipped |
| 14 | [Overload](https://github.com/Overload-Technologies/Overload) | `26efaa5dc9` | Copied, changed |
| 15 | [Torque 2D](https://github.com/GarageGames/Torque2D) | `72c8891f19` | Copied, changed |
| 16 | [Cocos2d-x](https://github.com/cocos2d/cocos2d-x) | `7a5282a301` | Copied, changed |
| 17 | [Axmol](https://github.com/axmolengine/axmol) | `bed2d3554b` | Copied, changed |
| 18 | [GamePlay3D](https://github.com/gameplay3d/gameplay) | `70c90a49df` | Design only |
| 19 | [Magnum](https://github.com/mosra/magnum) | `b45274c9da` | Skipped |
| 20 | [Lumos](https://github.com/jmorton06/Lumos) | `50ac714464` | Copied, changed |
| 21 | [VulkanSceneGraph](https://github.com/vsg-dev/VulkanSceneGraph) | `fc57a20454` | Skipped |
| 22 | [OGRE](https://github.com/OGRECave/ogre) | `8801885cae` | Skipped |
| 23 | [Acid](https://github.com/EQMG/Acid) | `2ff8adee30` | Copied, changed |
| 24 | [Filament](https://github.com/google/filament) | `e617d5e7de` | Copied, changed |
| 25 | [Torque 3D](https://github.com/TorqueGameEngines/Torque3D) | `f4e8f2a22f` | Copied, changed |
| 26 | [The Forge](https://github.com/ConfettiFX/The-Forge) | `8c368427e8` | Skipped |
| 27 | [Diligent Engine](https://github.com/DiligentGraphics/DiligentCore) | `ab0a6e9b75` | Copied, changed |
| 28 | [NVIDIA Donut](https://github.com/NVIDIAGameWorks/Donut) | `6feeeb6614` | Copied, changed |
| 29 | [Microsoft MiniEngine](https://github.com/microsoft/DirectX-Graphics-Samples) | `6cbc15a09b` | Copied, changed |
| 30 | [nCine](https://github.com/nCine/nCine) | `ec524f1691` | Design only |
| 31 | [Atlas Engine](https://github.com/tippesi/Atlas-Engine) | `76e4916e55` | Design only |
| 32 | [Fury3D](https://github.com/sindney/fury3d) | `53fa715dab` | Skipped |
| 33 | [Skylicht Engine](https://github.com/skylicht-lab/skylicht-engine) | `6c2631b61b` | Copied, changed |
| 34 | [Hyperion Engine](https://github.com/HyperionGameTech/HyperionEngine) | `7ca241e2a4` | Copied, changed |
| 35 | [Grit Engine](https://github.com/grit-engine/grit-engine) | `772ec99daf` | Skipped |
| 36 | [Nazara Engine](https://github.com/NazaraEngine/NazaraEngine) | `fe41fa1f15` | Skipped |
| 37 | [Blueshift Engine](https://github.com/PolygonTek/BlueshiftEngine) | `fbc374cbc3` | Skipped |
| 38 | [Hork Engine](https://github.com/Hork-Engine/Hork-Source) | `7aafa023cb` | Copied, changed |
| 39 | [Rayne](https://github.com/uberpixel/Rayne) | `d2f3bd6582` | Skipped |
| 40 | [RaZ](https://github.com/Razakhel/RaZ) | `a7b66134f3` | Copied, changed |
| 41 | [Isetta Engine](https://github.com/Isetta-Team/Isetta-Engine) | `9f9bd0a278` | Copied, changed |
| 42 | [FlexEngine](https://github.com/ajweeks/FlexEngine) | `03aab46224` | Copied, changed |
| 43 | [FOnline](https://github.com/cvet/fonline) | `f0d5a3da76` | Skipped |
| 44 | [XLE](https://github.com/xlgames-inc/XLE) | `69cc4f2aa4` | Skipped |
| 45 | [ÖbEngine](https://github.com/ObEngine/ObEngine) | `932ad92df7` | Copied, changed |
| 46 | [Thunder Engine](https://github.com/thunder-engine/thunder) | `5b58859ff6` | Copied, changed |
| 47 | [NcEngine](https://github.com/NcStudios/NcEngine) | `be32e08ae7` | Skipped |
| 48 | [Yave](https://github.com/gan74/Yave) | `702171e816` | Copied, changed |
| 49 | [Garden](https://github.com/cfnptr/garden) | `f4c1b528cd` | Copied, changed |
| 50 | [MoerEngine](https://github.com/NJUCG/MoerEngine) | `ff9cb79a79` | Copied, changed |
| 51 | [Echo Engine](https://github.com/timi-liuliang/echo) | `ad6a6bcd5a` | Design only |
| 52 | [StereoKit](https://github.com/StereoKit/StereoKit) | `422752b4b2` | Copied, changed |
| 53 | [olcPixelGameEngine](https://github.com/OneLoneCoder/olcPixelGameEngine) | `257469ce0e` | Copied, changed |
| 54 | [LÖVE](https://github.com/love2d/love) | `cd273035e9` | Copied, changed |
| 55 | [Fling Engine](https://github.com/flingengine/FlingEngine) | `aacc9cbe19` | Copied, changed |
| 56 | [Supernova Engine](https://github.com/skaarj1989/SupernovaEngine) | `ed04baf18e` | Skipped |
| 57 | [RavEngine](https://github.com/RavEngine/RavEngine) | `f5853bcb50` | Skipped |
| 58 | [Pragma](https://github.com/Silverlan/pragma) | `5f6ba22452` | Skipped |
| 59 | [Oxylus](https://github.com/oxylusengine/Oxylus) | `a422ecb7c4` | Copied, changed |
| 60 | [Viry3D](https://github.com/stackos/Viry3D) | `a57638c4b8` | Skipped |
| 61 | [Radium Engine](https://github.com/STORM-IRIT/Radium-Engine) | `90a82818d2` | Copied, changed |
| 62 | [pmtech](https://github.com/polymonster/pmtech) | `1c4d681083` | Skipped |
| 63 | [EveryRay](https://github.com/steaklive/EveryRay-Rendering-Engine) | `6b18366c57` | Copied, changed |
| 64 | [Doriax](https://github.com/doriaxengine/doriax) | `ef9be7ac64` | Copied, changed |
| 65 | [Intel OSPRay](https://github.com/RenderKit/ospray) | `a74e267013` | Copied, changed |
| 66 | [Simple Software Graphics Engine](https://github.com/Angelo1211/SoftwareRenderer) | `72413c7de8` | Skipped |
| 67 | [Hybrid Rendering Engine](https://github.com/Angelo1211/HybridRenderingEngine) | `67a03045e7` | Skipped |
| 68 | [pbrt-v4](https://github.com/mmp/pbrt-v4) | `b606ad9939` | Copied, changed |
| 69 | [Mitsuba 3](https://github.com/mitsuba-renderer/mitsuba3) | `a000d03bd0` | Copied, changed |
| 70 | [Intrinsic](https://github.com/begla/Intrinsic) | `bbe988993d` | Copied, changed |
| 71 | [Cycles](https://github.com/blender/cycles) | `7c48cb71e9` | Copied, changed |
| 72 | [appleseed](https://github.com/appleseedhq/appleseed) | `c4ba82893f` | Copied, changed |
| 73 | [LuxCoreRender](https://github.com/luxcorerender/LuxCore) | `e4d5ba5d79` | Copied, changed |
| 74 | [RealEngine](https://github.com/zhaijialong/RealEngine) | `f0d2d6aa64` | Skipped |
| 75 | [Razix](https://github.com/Pikachuxxxx/Razix) | `c25c028814` | Skipped |
| 76 | [Vulkanizer](https://github.com/milkru/vulkanizer) | `a71d60aed9` | Skipped |
| 77 | [Skia](https://github.com/google/skia) | `26927bacbb` | Copied, changed |
| 78 | [ThorVG](https://github.com/thorvg/thorvg) | `e035986caf` | Copied, changed |
| 79 | [Solar2D](https://github.com/coronalabs/corona) | `46c564b598` | Copied, changed |
| 80 | [Simple Render Engine](https://github.com/mortennobel/SimpleRenderEngine) | `fb00a04cb3` | Skipped |
| 81 | [Lugdunum](https://github.com/Lugdunum3D/Lugdunum) | `f40d85998b` | Skipped |
| 82 | [Drag[en]gine](https://github.com/LordOfDragons/dragengine) | `1e03e147e0` | Copied, changed |
| 83 | [3dzavr](https://github.com/vectozavr/3dzavr) | `04cb1e438a` | Skipped |
| 84 | [ScrapEngine](https://github.com/ScrappyCocco/ScrapEngine) | `719c7f5379` | Skipped |
| 85 | [Era Engine](https://github.com/EldarMuradau/EraEngine) | `1feb1eb534` | Skipped |
| 86 | [o2 Engine](https://github.com/o2-engine/o2) | `42e2f90709` | Copied, changed |
| 87 | [Little Engine Vulkan](https://github.com/karnkaul/LittleEngineVk) | `518eab7d3f` | Copied, changed |
| 88 | [Crystal Engine](https://github.com/neilmewada/CrystalEngine) | `5744440c8a` | Skipped |
| 89 | [Flameberry Engine](https://github.com/flameberry/FlameberryEngine) | `00b9563cf6` | Skipped |
| 90 | [Scion2D](https://github.com/dwjclark11/Scion2D) | `40596918d5` | Copied, changed |
| 91 | [Termina](https://github.com/AmelieHeinrich/Termina) | `c3b9efec94` | Skipped |
| 92 | [StarEngine](https://github.com/StarEngine/engine) | `c8ede28ac6` | Skipped |
| 93 | [IceShard Engine](https://github.com/iceshard-engine/engine) | `7586d224a3` | Copied, changed |
| 94 | [Gsage](https://github.com/gsage/engine) | `d1492700d6` | Skipped |
| 95 | [Octave](https://github.com/mholtkamp/octave) | `3a9b562e74` | Skipped |
| 96 | [Arcane Engine](https://github.com/Ershany/Arcane-Engine) | `f407b47923` | Skipped |
| 97 | [Explosion Engine](https://github.com/ExplosionEngine/Explosion) | `23cb10847d` | Design only |
| 98 | [Eagle](https://github.com/IceLuna/Eagle) | `159c91a32b` | Skipped |
| 99 | [GlistEngine](https://github.com/GlistEngine/GlistEngine) | `437d9c090d` | Copied, changed |
| 100 | [ETEngine](https://github.com/Illation/ETEngine) | `8a51e77a59` | Copied, changed |

## The entries

### 1 · ezEngine

[ezEngine/ezEngine](https://github.com/ezEngine/ezEngine/tree/68df33e57949e9fe0a83716d01674750f0012787) at `68df33e57949e9fe0a83716d01674750f0012787`.

**Status.** Copied, changed

**License.** MIT, (c) 2024 ezEngine Project. The file has the name of the engine only.

**Read.** `Code/Editor/EditorFramework/Gizmos/Implementation/SnapProvider.cpp` (whole), `Assets/Implementation/AssetCurator.cpp` (parts), `Code/Engine/Foundation/Math/Implementation/Color.cpp`, `Foundation/CodeUtils/Expression/Implementation/ExpressionParser.cpp`.

**Taken.** `ezSnapProvider::SnapTranslation`: the place itself is rounded, not the way. AQUA rounded only the way of a drag, so an object that began at x 0.1 ended at 0.35. The snap settings have the choice **Move to the grid of the world**. It is off, so nothing changes by itself.

**Left out.** `SnapTranslationInLocalSpace` and the steps for turning and scaling: AQUA has them through ImGuizmo. `ezColor::MakeFromKelvinTemperature`: AQUA has no color temperature for lamps. It would fit, and is an idea for a next round. The expression parser: the one of Godot is smaller, and one is enough. The curator that rebuilds assets: AQUA has its own import cache.

**Test.** `TestEdits.ps1`, run `grid`: an anvil at x 0.1, z 4.1 is dragged and ends on steps of 0.25 along the ways that it moved.

**Commits.** `5e545e3`

### 2 · Crown

[crownengine/crown](https://github.com/crownengine/crown/tree/df909afc81c249c380ae4846f44c82aca140590c) at `df909afc81c249c380ae4846f44c82aca140590c`.

**Status.** Copied, changed

**License.** MIT for the Crown Runtime, by `LICENSE` and the SPDX line of the file, (c) 2012-2026 Daniele Bartolini et al. The tools of Crown are GPL, and nothing was read from them.

**Read.** `src/device/delta_time_filter.cpp` and `.h`, `src/resource/sound_wav.cpp`, `src/resource/expression_language.cpp`, `src/world/sprite_animation_player.cpp`.

**Taken.** `DeltaTimeFilter::filter` runs as `FrameFilter` in `Runtime/include/engine/simulation.hpp`. The Player uses it for the time of each frame, so motion does not jump when the clock of the frames does.

**Left out.** The language for expressions: AQUA has scripts and state graphs. The WAV reader: ours reads more kinds. The animation of sprites: AQUA has it.

**Test.** `CoreTests`: frames of 14.7 and 18.7 ms in turn change by 4 ms from one to the next before, and by less than 0.001 ms after. One frame of 100 ms is made up for, and at the end 4 ms are open. This is a made row of times. The gain on a real screen was not measured. Play in the editor still uses the plain time. `TestExport.ps1` and one level of `TestFeatures.ps1` pass with the new Player. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `0ed5b33`

### 3 · rbfx

[rbfx/rbfx](https://github.com/rbfx/rbfx/tree/90357695bb54a56933b7fee388398103e18e666d) at `90357695bb54a56933b7fee388398103e18e666d`.

**Status.** Copied, changed

**License.** MIT, (c) the rbfx project, on top of Urho3D. Both files have headers of rbfx.

**Read.** `CurlNoise3DInstance.cpp` and `.h`, `PerlinNoise.cpp`, `IKHeadSolver.cpp`, `IKSpineSolver.cpp`, `IKChainSolver.cpp`, `InverseKinematics.cpp`, `Actions/Ease.cpp`, `Replica/TickSynchronizer.cpp`, `Nodes/Circle*`.

**Taken.** Perlin noise and its curl move particles: the fields `curl` and `curl_size` of **Particles** and of the parts of an effect, in `Runtime/src/particles.cpp`. AQUA had wind and one swirl around the middle, but no uneven air. Off by default.

**Left out.** The IK solvers: AQUA has its own for feet, hands and heads. The easing: AQUA has curves and the ways of keyframes. `TickSynchronizer`: `Match` has its own clock. The circle: effects have rings.

**Test.** `FeatureTests`: 400 particles without a speed stay in place without curl. With 2 m/s they move 2 m in a second to all sides, up to 2.9 m up or down, and the cloud as a whole moves 0.4 m. 5,000 particles without curl still take 0.07 ms a step; the cost with curl was not measured. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `dbe5b3d`

### 4 · Open 3D Engine • Atom

[o3de/o3de](https://github.com/o3de/o3de/tree/c72d584e1bf0124cbaa91a8604c72a88fcfdd2fa) at `c72d584e1bf0124cbaa91a8604c72a88fcfdd2fa`.

**Status.** Copied, changed

**License.** O3DE gives a choice of Apache-2.0 or MIT. Taken under MIT, Contributors to the Open 3D Engine Project. `KelvinToRgb.azsli` and the color blends come from others with CC-BY terms: not taken.

**Read.** `HDRColorGradingCommon.azsl`, `LutGeneration.azsl`, `Tonemap.azsli`, `PaniniProjection.azsl`, `LuminanceHeatmap.azsl`, `LightCullingHeatmap.azsl`, `GoboTexture.azsli`, the morph target pass.

**Taken.** `ColorGradeShadowsMidtonesHighlights` runs before the tone curve. White is as before. Levels keep both colors (tag `SPLIT`, only when used).

**Left out.** GPU face shapes: AQUA has the moves of shapes in one texture. Panini projection: only for very wide views. Pictures in lamps (gobo): needs a place for a texture, and the ground uses all 16. The view of the number of lamps: for engine work only.

**Test.** `Tests::splitColors`: dark gets blue (-22), bright gets orange (+21), gray in the middle stays (0). The level round trip is in `FeatureTests`. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass.

**Commits.** `b03edcb`

### 5 · Wicked Engine

[turanszkij/WickedEngine](https://github.com/turanszkij/WickedEngine/tree/f6e2196bf7c28adfbc812c62cede17a019c0125b) at `f6e2196bf7c28adfbc812c62cede17a019c0125b`.

**Status.** Copied, changed

**License.** MIT, Turánszki János.

**Read.** `WickedEngine/wiScene.cpp` L9954-10325 (springs), `WickedEngine/wiPrimitive.cpp` L327-420 (spheres and capsules). The rendering files: see below.

**Taken.** The push out of capsules and the limit of the angle from `Scene::UpdateSpringsTopDownRecursive` run in `SpringBone::update` in `Runtime/src/ragdoll.cpp`. Hair, a tail or a cape went through the body before. AQUA makes the capsules from the skin of the character, so nobody has to place them.

**Left out.** Bones that stretch and wind on springs.

**Test.** `FeatureTests limbs`: an arm that hangs loose came 5 mm near the spine, and stays 38 mm away now. A limit of 20 degrees holds at 20.0. Not checked: a character with real hair or a cape, and a tail that goes through a thin part within one frame.

## Rendering

**License.** MIT, Turánszki János.

**Read.** `shaders/fogHF.hlsli`, `volumetricCloud_renderCS.hlsl`, `tonemapCS.hlsl`, `crt_screenCS.hlsl`, `lensFlarePS.hlsl`, `temporalaaCS.hlsl`, `underwaterCS.hlsl`, `chromatic_aberrationCS.hlsl`, `wiRenderer.cpp`.

**Taken.** `startDistanceFalloff` of `GetFogAmount` (L18, L40) in `Runtime/shaders/fog.sh`: fog that begins at a distance. 0 is as before. Levels keep it (tag `FOGSTART`, only when used).

**Left out.** Clouds in cameras of their own: AQUA has no such second view. The old television: its shader has a source on Shadertoy without a license, so Acid (23) is used. Lens flare, tone curve: AQUA has them.

**Test.** `Tests::fogStart`: with fog from 20 m on, a near box is as without fog (15, and 70 with fog from the eye on), and a far one is hidden as before (152). The level round trip is in `FeatureTests`. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass.

**Commits.** `3b7e034`, `1629d37`

### 6 · OGRE-Next

[OGRECave/ogre-next](https://github.com/OGRECave/ogre-next/tree/eabd215893a091d8e5ae5203aea1af4b8f9991a9) at `eabd215893a091d8e5ae5203aea1af4b8f9991a9`.

**Status.** Copied, changed

**License.** MIT, Torus Knot Software Ltd.

**Read.** `OgreIesLoader.cpp`, `OgreLightProfiles.cpp`, `OgrePlanarReflections.cpp`.

**Taken.** `loadFromString` and `convertToImage1D` as `loadBeam`. The picture, the mist, particles and the baked light in rooms use it, also with more than 16 lamps. The file is a field of the component Lamp, so the Inspector, scripts and the export know it as they know other files.

**Left out.** Which mirrors to update: AQUA makes one mirror for the water. The other planes of an IES file: upstream uses only the first one too, so a lamp that is not round is not exact.

**Test.** `Tests::beams`: a file with a ring makes the middle dark (218 to 47) and the ring brighter than the middle (142), on 0 and 20 other lamps, Point and Spot. Four bad files are refused. `FeatureTests growth`: the component reads a file, and a missing file leaves the lamp as it was. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass. Not checked: files of real makers, and picking a file by hand in the editor.

**Commits.** `9e31ea5`

### 7 · Lumix Engine

[nem0/LumixEngine](https://github.com/nem0/LumixEngine/tree/b4490031ca9b5e39463a2d86599fec187c60eaff) at `b4490031ca9b5e39463a2d86599fec187c60eaff`.

**Status.** Copied, changed

**License.** MIT, Mikulas Florek. In `composite_texture.cpp` the nodes for wave noise, cellular noise and their hash come from Shadertoy, where works are CC BY-NC-SA when nothing else is said. They are **not** copied. The gradient noise names an MIT source.

**Read.** `src/renderer/editor/composite_texture.cpp`, `src/renderer/editor/procedural_mesh.cpp`, `src/renderer/culling_system.cpp`, `src/core/geometry.cpp`, `src/editor/spline_editor.cpp`, `data/shaders/curve_decal.hlsl`, `ribbon.hlsl`, `parallax.shd`, `impostor.hlsl`.

**Taken.** `WarpNode` runs in `textures::make` in `Runtime/src/make.cpp`. The Texture maker has the slider **Bend**: crooked lines for walls and floors made by hand, for all five patterns. Before this run, AQUA already took the call stack of a crash, the clip for each direction and the outline from Lumix (commit `9077640`, see the older part of `Docs/Borrowed-code.md`).

**Left out.** Culling by cells: AQUA culls with a tree and SIMD. The spline editor: Road and Mover have points in the scene. A graph of nodes for textures: the maker with sliders does the same with less to learn. `parallax.shd` goes to the rendering entries.

**Test.** `FeatureTests makers`: with and without Bend each pattern fits at its seams, is the same each time and goes through its text. A recipe from before Bend opens with the right numbers. The pictures were looked at. `TestCreate.ps1` saves a material and opens it again with its sliders.

**Commits.** `5235658`

### 8 · bgfx

[bkaradzic/bgfx](https://github.com/bkaradzic/bgfx/tree/9c4e632e52d4b6691807b917c790f43a7a362e6e) at `9c4e632e52d4b6691807b917c790f43a7a362e6e`.

**Status.** Skipped

**License.** BSD 2-Clause, Branimir Karadzic. The example is by Preetish Kakkar, after hextile-demo by Morten S. Mikkelsen (MIT).

**Read.** `examples/49-hextile/fs_hextile.sc`, `examples/53-sky2/hextile.sh`, `examples/37-gpudrivenrendering`, `examples/45-bokeh/bokeh_dof.sh`, `examples/43-denoise/fs_denoise_txaa.sc`.

**Left out.** Tiles with six sides for ground without repeats: built and taken out again. It kept 93 % of the contrast, and the method of AQUA keeps 92 %. It cut spots at the edges of the tiles, and it reads each texture three times, not two. Plants chosen on the graphics card: AQUA has this (`cs_plants`, `cs_orders`). Bokeh: AQUA has depth of field. Denoise: AQUA has Steady edges.

**Test.** The contrast was measured in the GPU test with both shaders on Direct3D 11, on one texture with dark squares, and the pictures were looked at. No code was changed.

### 9 · Panda3D

[panda3d/panda3d](https://github.com/panda3d/panda3d/tree/f6514c6c1d74ed12f1bd7549ae35498263a94aaf) at `f6514c6c1d74ed12f1bd7549ae35498263a94aaf`.

**Status.** Copied, changed

**License.** BSD with 3 clauses, (c) 2008 Carnegie Mellon University.

**Read.** `wavAudioCursor.cxx` (tables L20-88, reading L430-450), `ringEmitter`, `tangentRingEmitter`, `boxEmitter`, `lineEmitter`, `linearNoiseForce`, `linearCylinderVortexForce`, `curveFitter`, `pnmBrush`, `pursue`, `evade`, `obstacleAvoidance`.

**Taken.** The tables for A-law and µ-law: `loadSound` in `Runtime/src/audio.cpp` reads such `.wav` files, as telephones, old recorders and speech archives make. Before, it refused them.

**Left out.** The emitters and forces: effects have rings, boxes and swirl, and curl comes from rbfx. The steering of `contrib/src/ai`: `Agent` and `Brain` do it with paths. The brushes and the curve fitter: AQUA has them.

**Test.** `CoreTests`: for both kinds, the loudest value, the most quiet one and one between come out within 2 of 32768. No file from a real recorder was tried. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `dc775ef`

### 10 · Urho3D

[urho3d/Urho3D](https://github.com/urho3d/Urho3D/tree/e0ce107356b255bf2e24d94a41d00b512b9ce633) at `e0ce107356b255bf2e24d94a41d00b512b9ce633`.

**Status.** Copied, changed

**License.** MIT, (c) 2008-2023 the Urho3D project. The license is in `licenses/urho3d/LICENSE`, and the file says the same.

**Read.** `TmxFile2D.cpp`: `TmxTileLayer2D::Load` (L76-196), `StoreObject` (L228-303), `LoadTileSet` (L599-760), `EndLoad`; `ParticleEffect2D.cpp`, `SpriteSheet2D.cpp`.

**Taken.** The reading of layers (XML, CSV and Base64), tile sets with their first number, and objects: `importTiled` in `Runtime/src/tiled.cpp`. Drop a `.tmx` file on the view: layers become **Tiles**, picture objects **Sprites**, rectangles triggers. AQUA could not read maps of another program.

**Left out.** Isometric, staggered and hexagonal maps: Tiles has squares only. One picture for each tile: Tiles needs a sheet. Shapes for the bodies of single tiles, polygons and image layers: no place for them yet. The particle files of Particle Designer: they need a table of blend modes, and AQUA has its own effects. The XML reader is a small one of our own, because AQUA has none.

**Test.** `FeatureTests`: the same map in XML, Base64 and Base64 with zlib gives the same cells, bodies and places. A map that is cut at 1 of 7 places never crashes, and 8 wrong maps say why. `TestDeveloper.ps1` puts a map in a level with `spawn`. Not tried: a large map from Tiled itself. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `13ece64`

### 11 · Godot

[godotengine/godot](https://github.com/godotengine/godot/tree/1d0a6fe97e8e19781f4915dafa6f745f795ce73e) at `1d0a6fe97e8e19781f4915dafa6f745f795ce73e`.

**Status.** Copied, changed

**License.** MIT, (c) 2014-present Godot Engine contributors, (c) 2007-2014 Juan Linietsky, Ariel Manzur. All four files have this header. None of them is in `COPYRIGHT.txt` as code of others, and none is in `thirdparty/`.

**Read.** `core/string/fuzzy_search.cpp` with its header and its test, `core/math/expression.cpp`, `platform/windows/display_server_windows.cpp` (clipboard, cursor, windows), `platform/windows/drop_target_windows.cpp`, `editor/gui/editor_spin_slider.cpp`, `scene/gui/color_picker.cpp`, `core/math/color.cpp`, `core/math/color_names.inc`, `scene/resources/gradient.cpp`.

**Taken.** 1. The search with a few letters (`FuzzySearch`): `searchScore` in `Runtime/src/typed.cpp`, for Ctrl+K with commands, objects and files. 2. `Expression::_get_token` and `_parse_expression` for sums in number fields: `calculate`. 3. `clipboard_set` and `clipboard_get`: ImGui had no clipboard of Windows, so text could not go to another program. 4. `handle_hdrop_format`: only the first of several files was taken.

**Left out.** The names of functions, texts and vectors of `Expression`: a number field needs numbers only. The color picker: that of ImGui does the same. OLE drop targets: `WM_DROPFILES` is enough for files. Following a change of the DPI: it could not be tried, the screen here has 96 dpi. The place of the IME window: no way to try it here.

**Test.** `FeatureTests` `searching` and `sums`. `HostTests` `clipboard` and `drops`, in a window station of their own, so the clipboard of the user stays as it is. `TestFields.ps1`: `(2+0.5)*2` in the mass gives 5.

**Commits.** `e834a08`, `c92c729`, `5ec53b9`, `aae3e6b`

### 12 · Piccolo

[BoomingTech/Piccolo](https://github.com/BoomingTech/Piccolo/tree/f5053707fed4d3f94d270a436fb0d3a8ae54e3e5) at `f5053707fed4d3f94d270a436fb0d3a8ae54e3e5`.

**Status.** Skipped

**License.** MIT for Piccolo itself.

**Read.** `motor_component.cpp`, `camera_component.cpp`, `character_controller.cpp`, `animation_system.cpp`, `skeleton.cpp`, `particle_manager.cpp`.

**Taken.** Nothing.

**Left out.** All are small examples for a course. The character stops when it would overlap something, where AQUA slides, climbs and steps. The jump is faked at the height 0. The three cameras: AQUA has them with collision. Clips with a mask for bones: `Clip` has it. The particles run in the renderer, and AQUA has its own on the graphics card.

**Test.** None, no code changed.

### 13 · MxEngine

[ASC-Community/MxEngine](https://github.com/ASC-Community/MxEngine/tree/599eb5f4e55c5039a04ff5fe548bfc8d43a3d58a) at `599eb5f4e55c5039a04ff5fe548bfc8d43a3d58a`.

**Status.** Skipped

**License.** BSD with 3 clauses, (c) 2019-2020 #Momo.

**Read.** `NoiseGenerator.cpp`, `Primitives.cpp`, `CharacterController.cpp`, `InputController.cpp`, `ParticleSystem.cpp`, `Random.cpp`.

**Taken.** Nothing.

**Left out.** The noise is one random number for each pixel. The shapes: AQUA has all of them and more. The character is a body with a ray to the ground, simpler than ours. The shapes for particles are the ones of our effects, except a cross and three axes, which nobody asked for.

**Test.** None, no code changed.

### 14 · Overload

[Overload-Technologies/Overload](https://github.com/Overload-Technologies/Overload/tree/26efaa5dc92b09195913edb4a2cb0e3cb8783f59) at `26efaa5dc92b09195913edb4a2cb0e3cb8783f59`.

**Status.** Copied, changed

**License.** MIT, (c) 2020 Overload Tech. The file has only this notice.

**Read.** `OvTools/Utils/String.cpp`, `OvTools/Utils/SystemCalls.cpp`, `OvEditor/Core/EditorActions.cpp` (`FindDuplicatedActorUniqueName`, `DuplicateActor`), `Core/CameraController.cpp`, `Core/GizmoBehaviour.cpp`, `Panels/Hierarchy.cpp`, `ItemPicker.cpp`, `AssetBrowser.cpp`, `Inspector.cpp`, `Console.cpp`, `Rendering/GridRenderPass.cpp`.

**Taken.** `String::GenerateUnique`, for Clone and Repeat. AQUA gave **Box copy copy** to a copy of a copy, and Repeat gave one name to all copies, so commands that take a name found only the first. Now: **Box copy**, **Box copy (1)**.

**Left out.** The icon of an exported program: AQUA sets it already. The camera and the gizmo: AQUA has ImGuizmo, viewpoints and focus. A picker with a search: AQUA has one.

**Test.** `FeatureTests` `copyNames`: copies, copies of copies, names with a number of their own, and several at once. Objects that the Place tool puts down keep one name, as that tool finds them by it.

**Commits.** `740326f`

### 15 · Torque 2D

[GarageGames/Torque2D](https://github.com/GarageGames/Torque2D/tree/72c8891f192b44d58a8bd5ec2b293a3b48a818f4) at `72c8891f192b44d58a8bd5ec2b293a3b48a818f4`.

**Status.** Copied, changed

**License.** MIT, (c) 2012 GarageGames, LLC, in the header of the file.

**Read.** `engine/source/gui/editor/guiEditCtrl.cc` (`justifySelection`), `gui/editor/guiGraphCtrl.cc`, `gui/guiTextEditCtrl.cc`, `gui/guiTreeViewCtrl.cc` (parts), `gui/guiColorPicker.cc`, `collection/undo.cc`, `platformWin32/winInput.cc`, `winStrings.cc`, `graphics/color.cc`.

**Taken.** The spacing of `GuiEditCtrl::justifySelection`, as **Equal gaps** in Arrange and as `spread x gaps`. **Space evenly** makes equal steps between the middles, so a large object comes close to its neighbor.

**Left out.** Undo, text fields and the color picker: ImGui and the history of AQUA do more. The left and right sides: from Torque 3D, see there.

**Test.** `TestFields.ps1`, run `gaps`: boxes of 1, 1 and 2 m on X end at -4, -0.75 and 3, with 2.25 m between them.

**Commits.** `6b8d480`

### 16 · Cocos2d-x

[cocos2d/cocos2d-x](https://github.com/cocos2d/cocos2d-x/tree/7a5282a301a13e467bdcc3466d3cd3883862aadf) at `7a5282a301a13e467bdcc3466d3cd3883862aadf`.

**Status.** Copied, changed

**License.** MIT, (c) Ricardo Quesada, cocos2d-x.org, Zynga, Chukong and Xiamen Yaji.

**Read.** `CCAutoPolygon.cpp`: `trace`, `getSquareValue`, `marchSquare`, `rdp`, `reduce`, `expand`, `triangulate`; `CCProgressTimer.cpp`, `CCTweenFunction.cpp`.

**Taken.** The walk around the parts of a picture that are not clear, and the way to fewer points: `pictureOutlines` in `Runtime/src/flat.cpp`. A **Sprite** with the shape **Exact mesh** or **Convex hull** now has the body of its picture. Before, it had the flat square.

**Left out.** `expand` and `triangulate`: they need Clipper and poly2tri, and a body needs no triangles. The round progress bar: Image has no such look yet, a later candidate. The easing: AQUA has it.

**Test.** `FeatureTests`: balls lie on both sides of a drawn hill and in its dent, within 5 cm, also when the Sprite is mirrored. A lone pixel gives no body, and an absent picture gives the old shape. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `a47e2e1`

### 17 · Axmol

[axmolengine/axmol](https://github.com/axmolengine/axmol/tree/bed2d3554b3f74a2d77bda00aad9902c14529bb7) at `bed2d3554b3f74a2d77bda00aad9902c14529bb7`.

**Status.** Copied, changed

**License.** MIT, (c) 2019-present Simdsoft Limited and other Axmol contributors. The file also names Ricardo Quesada, cocos2d-x.org, Zynga, Chukong and Xiamen Yaji.

**Read.** `axmol/2d/Sprite.cpp`: `updatePoly` (L461-697) and `setCenterRectNormalized`, `Scale9Sprite.cpp`, `NinePatchImageParser.cpp`, `TMXXMLParser.cpp`, `FastTMXLayer.cpp`, `TweenFunction.cpp`, `AutoPolygon.cpp`.

**Taken.** The part SLICE9 of `updatePoly`: the field `border` of **Image** in a menu keeps the corners of a picture at their size, and only the middle stretches. In `Runtime/src/interface.cpp`, drawn by `Runtime/host/interface.hpp`. AQUA stretched the whole picture.

**Left out.** Turned and mirrored pictures: a menu has none. The reader for the lines in `.9.png` files: one number does it here. The reader for TMX: taken from Urho3D, see 10. The easing: AQUA has it.

**Test.** `FeatureTests`: a frame of 400 x 100 from a picture of 32 x 16 has nine parts that fill it without a gap, with corners of 4. A box that is too narrow has two halves. `TestInterface.ps1` passes. A picture of 48 x 48 with border 16 was looked at in the editor on Direct3D 11: the corners stay round and in place. At their edge a pixel of a corner can smear a little into the stretched side. The tests ran on the tree with all changes of this batch, not on each commit. An exported game shows a bar, a dial and a round picture at 65 % on Direct3D 11, Vulkan and OpenGL. An empty dial left a thin line. That is fixed, with a test in `screens`.

**Commits.** `f07e3d1`, `58d409e`

### 18 · GamePlay3D

[gameplay3d/gameplay](https://github.com/gameplay3d/gameplay/tree/70c90a49dffda3b287487d261ada9c7f889c8eb0) at `70c90a49dffda3b287487d261ada9c7f889c8eb0`.

**Status.** Design only

**License.** Apache-2.0 by the sentence in `README.md`. There is no license file and no notice in the source files at this revision, so no code was copied.

**Read.** `PhysicsVehicle.cpp`: `applyDownforce` (L346-355), `getSteering`, `getBraking`; `Curve.cpp`, `RacerGame.cpp`, `NormalMapGenerator.cpp`.

**Taken.** The idea that the air presses a fast car on the road: the field `downforce` of **Vehicle**, in `Runtime/src/surface.cpp`. The line is our own, from the common formula with the square of the speed, and counted in the weight of the car. Off by default.

**Left out.** Steering that gets less with speed: Drive has it. The curves: AQUA has its own. The maker of normal maps: AQUA makes them in the shader and in the surface graph.

**Test.** `FeatureTests`: with downforce 2 a car at 45 m/s lies 11 cm lower and gets 58 m to the side in a bend where it got 15 m. At rest nothing changes. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `70d72b3`

### 19 · Magnum

[mosra/magnum](https://github.com/mosra/magnum/tree/b45274c9da47bd549e24146731fdadd69a700fa0) at `b45274c9da47bd549e24146731fdadd69a700fa0`.

**Status.** Skipped

**License.** MIT, Vladimír Vondruš. `ColorMap.cpp` has tables of others with their own terms.

**Read.** `MeshTools/BoundingVolume.cpp`, `MeshTools/Tipsify.cpp`, `DebugTools/ColorMap.cpp`, the list of `Math` and `MeshTools`.

**Left out.** Tight balls around a mesh (`boundingSphereBouncingBubble`): AQUA uses a ball only for a quick first check, and the turned box decides. `Tipsify`: meshoptimizer, which AQUA has, does the same better. Color maps: AQUA has no view that shows a number as a color.

**Test.** No code was changed.

### 20 · Lumos

[jmorton06/Lumos](https://github.com/jmorton06/Lumos/tree/50ac714464ee0576a6b741c31ac607231edc5a2c) at `50ac714464ee0576a6b741c31ac607231edc5a2c`.

**Status.** Copied, changed

**License.** MIT, Joseph Morton.

**Read.** `LuminanceAverage.comp`, `ToneMapping.frag`, `Debanding.frag`, `FilmicGrain.frag`, `TAA.frag`, `SSR.frag`, `ContactShadows.frag`, `VolumetricFog.frag`, `LightCulling.comp`, `Maths/Frustum.cpp`, `Graphics/MeshOptimiser.cpp`.

**Taken.** The mean of the histogram without its ends, in `fs_adapt.sc`. This changes the exposure of levels that have the adapting eye on: it repairs a fault, so it has no switch.

**Left out.** Order of triangles for the cache of the graphics card (`MeshOptimiser.cpp`): AQUA has meshoptimizer and does not use this part. A candidate for later, with a measurement. The fast test of a box and the view: AQUA tests a ball first, then the turned box.

**Test.** `Tests` for the eye: a room has brightness 132 without a lamp. With a small bright lamp it was 110 with the old shader and is 132 now. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass.

**Commits.** `cdfe09d`

### 21 · VulkanSceneGraph

[vsg-dev/VulkanSceneGraph](https://github.com/vsg-dev/VulkanSceneGraph/tree/fc57a20454e597cb254e2b2a978c4b1a12575806) at `fc57a20454e597cb254e2b2a978c4b1a12575806`.

**Status.** Skipped

**License.** MIT, Robert Osfield. The Vulkan headers have a license of their own.

**Read.** `app/RecordTraversal.cpp`, `lighting/PercentageCloserSoftShadows.cpp`, `lighting/ShadowSettings.h`, `state/ViewDependentState.cpp`, `utils/shaders/pbr_ShaderSet.cpp`, `animation/CameraSampler.cpp`, `text/CpuLayoutTechnique.h`.

**Left out.** Skipping hidden groups early: AQUA leaves out hidden objects before it draws, and it has no tree of groups to walk. Shadows that get softer with distance: AQUA has them (`sunShadow` in `lit.sh`, High). Path of a camera: AQUA has cutscenes. Where to split the shadows (`Cpractical`): AQUA has the same formula.

**Test.** No code was changed.

### 22 · OGRE

[OGRECave/ogre](https://github.com/OGRECave/ogre/tree/8801885caec9b48614ef6d35b3df042c93d08019) at `8801885caec9b48614ef6d35b3df042c93d08019`.

**Status.** Skipped

**License.** MIT, Torus Knot Software Ltd. Some samples come from others.

**Read.** `OgreShadowCameraSetupPSSM.cpp`, `Focused`, `LiSPSM`, `Media/RTShaderLib/SGXLib_WBOIT.glsl`, `SGXLib_DualQuaternion.glsl`, `OgreLodCollapseCostCurvature.cpp`, the screen effects `OldTV`, `OldMovie`, `Halftone`, `NightVision`, `ASCII`, `HeatBlur`, `Radial_Blur`.

**Left out.** Where to split the shadows (`calculateSplitPoints`): AQUA has the same formula, 75 % logarithmic. LiSPSM: the edges of shadows would move with the view, and AQUA keeps them still. See-through things in any order (WBOIT): needs two more targets and a second form of all see-through shaders. Bones as dual quaternions: they do not carry the scale of a bone. Screen effects: they need pictures of the samples, or Acid (23) has them. Fewer triangles by curvature: AQUA uses meshoptimizer.

**Test.** No code was changed.

### 23 · Acid

[EQMG/Acid](https://github.com/EQMG/Acid/tree/2ff8adee30cfb571d27a1d937689608ccea12734) at `2ff8adee30cfb571d27a1d937689608ccea12734`.

**Status.** Copied, changed

**License.** MIT, Matthew Albrecht.

**Read.** `Resources/Shaders/Post`: `Crt`, `Pixel`, `Tiltshift`, `Wobble`, `Lensflare`, and `CrtFilter.cpp`, `Sources/Shadows/ShadowBox.cpp`.

**Taken.** `Crt.frag` and `Pixel.frag`, in the pass of the tone curve. Off at the start. Menus and texts stay sharp. Levels keep both values (tag `SCREEN`, only when used).

**Left out.** `ShadowBox`: AQUA has a tighter fit now (27). `Lensflare` and `Tiltshift`: AQUA has a lens flare and depth of field. `Wobble`: AQUA has the view under water.

**Test.** `Tests::oldScreens`: with 16 rows, each square of 8 x 8 pixels has one color. The corner of an old television is black. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass. Pictures of both were looked at.

**Commits.** `46cb6b1`

### 24 · Filament

[google/filament](https://github.com/google/filament/tree/e617d5e7de692885c60b940c521f4a9c4eb25e39) at `e617d5e7de692885c60b940c521f4a9c4eb25e39`.

**Status.** Copied, changed

**License.** Apache License 2.0, The Android Open Source Project. The repository has no NOTICE file at its root.

**Read.** `filament/src/details/ColorGrading.cpp`, `ToneMapper.cpp`, `ColorSpaceUtils.h`, `ShadowMap.cpp`, the bloom materials, `shaders/src/surface_fog.fs`, `surface_light_punctual.fs`.

**Taken.** `adaptationTransform` (`ColorGrading.cpp` L462-472) makes the matrix that `fs_tonemap.sc` uses before the tone curve. 0 is as before. Levels keep both values (tag `WHITE`, only when used).

**Left out.** Stable texels of the shadow map, the soft knee of the bloom and the tone curves: AQUA has them or its own form. Channel mixer, curves and vibrance: more sliders for little.

**Test.** `Tests::whites` in the GPU test: gray gets warm, cool, green and pink, and 0 changes nothing. The level round trip is in `FeatureTests`. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass.

**Commits.** `e147f65`

### 25 · Torque 3D

[TorqueGameEngines/Torque3D](https://github.com/TorqueGameEngines/Torque3D/tree/f4e8f2a22f764c444afc74535b36ebec672faf80) at `f4e8f2a22f764c444afc74535b36ebec672faf80`.

**Status.** Copied, changed

**License.** MIT, (c) 2012-2016 GarageGames, LLC. `LICENSE.md` of the project also names a tool for lamp profiles and code of the Ray project; both are in other files. The notice in AQUA has the text of the engine only.

**Read.** `Engine/source/gui/worldEditor/worldEditor.cpp` (`alignByBounds`, `alignByAxis`, `dropSelection`, `softSnapSelection`), `gui/worldEditor/gizmo.cpp`, `T3D/decal/decalManager.cpp`, `platformWin32/winInput.cpp`, `winDInputDevice.cpp`, `windowManager/win32/win32Window.cpp`, `math/mathUtils.cpp`.

**Taken.** `WorldEditor::alignByBounds`, as **Align low sides** and **Align high sides** in Arrange and as `align y low`. AQUA aligned only the middles.

**Left out.** The clipboard: ANSI text only, that of Godot is better. The soft snap to other objects: AQUA has the corners with V, and Drop to floor.

**Test.** `TestFields.ps1`, runs `low` and `high`: boxes of 1, 2 and 1 m stand on one floor, or end at one height.

**Commits.** `18c4b7b`

### 26 · The Forge

[ConfettiFX/The-Forge](https://github.com/ConfettiFX/The-Forge/tree/8c368427e83831b380bfd75a785f8a9d01d81e03) at `8c368427e83831b380bfd75a785f8a9d01d81e03`.

**Status.** Skipped

**License.** Apache License 2.0, The Forge Interactive Inc. The header of each file names a NOTICE file, and there is none at the root.

**Read.** `VisibilityBuffer/Shaders/FSL/TriangleFiltering.h.fsl`, `09_LightShadowPlayground`: `ScreenSpaceShadowsGenerate.comp.fsl`, `visibilityBufferShade.frag.fsl`, `Renderer/ParticleSystem/ParticleSystem.cpp`, the list of `06_MaterialPlayground` (hair) and `15a_VisibilityBufferOIT`.

**Left out.** Leaving out single triangles before drawing: made for a renderer that writes triangle numbers, and bgfx has no such draw. Short shadows in the picture: AQUA has contact shadows. Shadow tiles that are kept (`ASM`): thousands of lines. Hair: needs hair models and nine compute passes.

**Test.** No code was changed.

### 27 · Diligent Engine

[DiligentGraphics/DiligentCore](https://github.com/DiligentGraphics/DiligentCore/tree/ab0a6e9b75b36e63bda103871cd5e983701ddd38) at `ab0a6e9b75b36e63bda103871cd5e983701ddd38`.

**Status.** Copied, changed

**License.** Apache License 2.0, Diligent Graphics LLC and Egor Yusov. The repository has no NOTICE file for the engine.

**Read.** `Common/interface/AdvancedMath.hpp`, `FilteringTools.hpp`, `Graphics/GraphicsTools/src/DynamicBuffer.cpp`.

**Taken.** `GetFrustumMinimumBoundingSphere` replaces the ball around the mean of the eight corners in `cascades`.

**Left out.** `DynamicBuffer` (a buffer that grows and keeps its content): bgfx has buffers that grow. `FilteringTools`: bgfx filters.

**Test.** `Tests::shadowEdges` counts the pixels between dark and light at a long edge: 1218 to 1112 with a view of 30 degrees, and 909 to 859 with 60 degrees (Direct3D 11). OpenGL: 1237 to 1128, and 980 to 930. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass.

**Commits.** `0ba546a`

### 28 · NVIDIA Donut

[NVIDIAGameWorks/Donut](https://github.com/NVIDIAGameWorks/Donut/tree/6feeeb6614e82397e0386b8c205bd6cb86ba67b4) at `6feeeb6614e82397e0386b8c205bd6cb86ba67b4`.

**Status.** Copied, changed

**License.** MIT, NVIDIA Corporation.

**Read.** `src/render/CascadedShadowMap.cpp`, `PlanarShadowMap.cpp`, `src/engine/BindingCache.cpp`, `shaders/passes` (exposure, histogram, tone mapping, TAA, bloom), `shaders/ies_profile_cs.hlsl`, `include/donut/shaders/sky.hlsli`, `shadows.hlsli`, `brdf.hlsli`.

**Taken.** The way in which `SetupForPlanarViewStable` uses `lightSpaceZUp` (L214). AQUA had a fixed 60 m.

**Left out.** The histogram for the exposure: taken from Lumos (20). IES files: taken from OGRE-Next (6). `BindingCache`: bgfx does this. The sky: AQUA has its own.

**Test.** `Tests::towerShadow`: 0 pixels in the shadow of a far tower before, 13458 after. With a caster 300 m up, a small scene does not change (0 pixels). `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass. Not checked: a dome for the sky that is an object with a shadow. It is skipped only when the eye is in it.

**Commits.** `4aee8fe`

### 29 · Microsoft MiniEngine

[microsoft/DirectX-Graphics-Samples](https://github.com/microsoft/DirectX-Graphics-Samples/tree/6cbc15a09be3cfda26a02791e9f9321ba5e62b4e) at `6cbc15a09be3cfda26a02791e9f9321ba5e62b4e`.

**Status.** Copied, changed

**License.** MIT, Microsoft.

**Read.** `MiniEngine/Core/MotionBlur.cpp`, `CameraMotionBlurPrePassCS`, `MotionBlurPrePassCS`, `MotionBlurFinalPassPS`, `CameraVelocityCS`, `TemporalBlendCS`, `GenerateHistogramCS`, `AdaptExposureCS`, `SharpenTAACS`, `ToneMappingUtility`.

**Taken.** The weights of `GetSampleData` and the division of the final pass, in `fs_motion.sc`.

**Left out.** The picture of half size: more passes. The test of temporal motion: `fs_steady.sc` has its own. The histogram: taken from Lumos (20).

**Test.** `Tests::cleanBlur`: a red box that stands still before a moving wall covers 780 pixels with the old shader and 676 with the new one. It has 676 when all stands still. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass. The time on the graphics card was not measured: it reads one more texture for each of the 12 samples, and nothing where the picture stands still.

**Commits.** `5ddfa15`

### 30 · nCine

[nCine/nCine](https://github.com/nCine/nCine/tree/ec524f1691a4eba9f01ac143a39c4851a57aa847) at `ec524f1691a4eba9f01ac143a39c4851a57aa847`.

**Status.** Design only

**License.** MIT, (c) Angelo Theodorou. Nothing was copied.

**Read.** `RectAnimation.cpp`: `updateFrame` (L20-68); `ParticleAffectors.cpp`, `ImageLoaderQoi.cpp`, `TextureLoaderDds.cpp`, `FrameTimer.cpp`.

**Taken.** The idea of `RewindMode::BACKWARD`: `loop` of **SpriteAnimation** can go back and forth. AQUA finds the picture from the time, so the state of nCine did not fit, and the line is our own.

**Left out.** The affectors: effects have curves for size, color, opacity and speed. QOI and DDS: AQUA packs its pictures itself, and drawing programs save PNG.

**Test.** `FeatureTests`: pictures 1 to 3 show as 1 2 3 2 1 2 3 2 1. Old levels keep their loop: 0 is once and 1 is again and again. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `602edaf`

### 31 · Atlas Engine

[tippesi/Atlas-Engine](https://github.com/tippesi/Atlas-Engine/tree/76e4916e55706c0f6eac971d17d65bd8feacf70e) at `76e4916e55706c0f6eac971d17d65bd8feacf70e`.

**Status.** Design only

**License.** MIT, Simon Tippe.

**Read.** `ddgi.hsh`, `probeUpdate.csh`, `probeState.csh`, `IrradianceVolume.cpp`, `TerrainTool.cpp`, `ocean/caustics.csh`, `ocean/underwater.csh`, `clouds/*`, `wind.hsh`, `Path.cpp`, `Piecewise.cpp`. Second look: `AudioVolumeComponent.cpp`, `AABB.cpp`.

**Taken.** An idea, no code: a sound that fills a box and counts the distance to its nearest side (`AudioVolumeComponent`). In AQUA: `box` of **ExtraSound**, in `Runtime/src/audio.cpp`. The box can be turned, and it goes with the ways of sound around walls.

**Left out.** Light points that see walls by distance (`GetLocalIrradianceFromCascade`): needs ray tracing on the graphics card for each frame. AQUA makes the light in rooms on the processor and keeps the distance to the wall on six sides of each point, which stops the light behind a thin wall. Points that move out of walls: AQUA fills a point in a wall from those beside it, and the walls around it stop what is wrong. The light patterns under water come from Shadertoy, without a license that we could check. Clouds, wind and brushes for the ground: AQUA has them.

**Test.** `CoreTests wideSounds`: as loud at the end of the box as in the middle, less outside, nothing past its reach, and a turned box counts as turned. The tests for walls, echo, headphones and many sounds pass. Nobody listened to it.

**Commits.** `c3f01de`

### 32 · Fury3D

[sindney/fury3d](https://github.com/sindney/fury3d/tree/53fa715dabfb63c57345dac3a8b4346eb7915555) at `53fa715dabfb63c57345dac3a8b4346eb7915555`.

**Status.** Skipped

**License.** MIT, sindney.

**Read.** `ProbePlacement.cpp`, `ProbeTracer.cpp`, `BuoyancyComponent.cpp`, `WaveSampler.cpp`, `AnimationUtil.cpp`, `StaticMeshMerger.cpp`, `CRT.glsl`, the list of `engine/Fury`.

**Left out.** More light points near walls (`BuildProbePlacement`): it needs a second texture that says where each group of points is, and the box of a Room light with its `spacing` gives most of this. Fewer keys in a clip (`OptimizeAnimClip`): it compares the direction of quaternions without their last number, so it can lose turns. The limit on the drag of thin floating planks: calculated for AQUA. Its factor is 1.47 at the highest drag, and it gets unstable only above 2. Old television: entry 23. Joining of meshes: AQUA has it.

**Test.** No code was changed.

### 33 · Skylicht Engine

[skylicht-lab/skylicht-engine](https://github.com/skylicht-lab/skylicht-engine/tree/6c2631b61b9158c53dedba4721d1d16ee90e97d2) at `6c2631b61b9158c53dedba4721d1d16ee90e97d2`.

**Status.** Copied, changed

**License.** MIT, Skylicht Technology CO., LTD.

**Read.** `CLightProbes.cpp`, `CLathe.cpp` and the files of `LatheMesh`, `CParticleTrail.cpp`, `CPolyLine.cpp`, `CInterpolator.cpp`, `CPath.cpp`, `CKDTree3f.cpp`, the lists of `Engine/Utils`, `Tween`, `Motion` and the screen shaders.

**Taken.** The lathe: an outline turned around an axis (`CLatheMesh::initLatheMesh`). The component **Lathe** makes a vase, a column, a bowl, a barrel, a bottle, or a shape from an outline of your own. It shows while editing and in games, and it is solid with a Static body.

**Left out.** Light points of `CLightProbes`: Room light of AQUA keeps the light with the points and finds walls. Trails, tweens and paths: AQUA has them.

**Limits.** The outline is text, there is no curve to draw with the mouse. A body that moves is a box or a hull, as for Stairs.

**Test.** `FeatureTests`: a cylinder from four points has the right volume and normals; all five shapes are closed with their sides out; a ball lies on one. Looked at in the editor on Direct3D 11.

**Commits.** `3c3bebf`

### 34 · Hyperion Engine

[HyperionGameTech/HyperionEngine](https://github.com/HyperionGameTech/HyperionEngine/tree/7ca241e2a46b5eb2da38a5992235c36f85baf323) at `7ca241e2a46b5eb2da38a5992235c36f85baf323`.

**Status.** Copied, changed

**License.** MIT, (c) 2026 Andrew J. MacDonald. The files say "The Hyperion Contributors". `THIRD_PARTY_NOTICES.md` names nothing for these files.

**Read.** `TerrainNoise.cpp` and `.hpp` (all), `TerrainGenerator.cpp`: `SampleProceduralBaseHeight` (L658-705), `TerrainGenerationParams`, `TerrainBrush.cpp`, `PLYModelLoader.cpp`.

**Taken.** Simplex noise, its sum over octaves, its ridged sum, and the way the generator puts hills, mountain regions and ridges together run as `Terrain::mountains` in `Runtime/src/terrain.cpp`. AQUA had rolling hills only. Called by the button **Make mountains** in the Terrain window and by the command `mountains`.

**Left out.** The loader for PLY: it reads points only, without faces. The brushes: AQUA has the same ones and more. The erosion and the cells of an endless terrain: AQUA has `erode`, and one field for each terrain.

**Test.** `FeatureTests`: a field of 1 km with mountains of 200 m goes from -12 to 183 m, 31 percent of it is low land, and the same seed gives the same heights. `TestDeveloper.ps1` runs the command in the editor. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `4b613ab`

### 35 · Grit Engine

[grit-engine/grit-engine](https://github.com/grit-engine/grit-engine/tree/772ec99daffccc99d9b67bd78deacf856cc8d1f9) at `772ec99daffccc99d9b67bd78deacf856cc8d1f9`.

**Status.** Skipped

**License.** MIT, (c) The Grit Game Engine authors 2016.

**Read.** `streamer.cpp`, `input_filter.cpp`, `physical_material.cpp`, `clutter.cpp`, and the lists of `audio` and `navigation`.

**Taken.** Nothing.

**Left out.** The streamer: `Regions` loads and frees parts of a level around all players, also without its fade for near and far ones, which the detail steps do. The filter for keys: AQUA has actions, menus that take the input, and own keys. The table for pairs of materials: friction of both sides is mixed by Jolt, and no level asked for more. Clutter: the plants of the terrain and Scatter. Navigation is Recast and Detour with changes; AQUA has its own.

**Test.** None, no code changed.

### 36 · Nazara Engine

[NazaraEngine/NazaraEngine](https://github.com/NazaraEngine/NazaraEngine/tree/fe41fa1f158690916dfdd5b76849e0b1ffb61f4b) at `fe41fa1f158690916dfdd5b76849e0b1ffb61f4b`.

**Status.** Skipped

**License.** MIT, (c) Jérôme Leclercq. `DDSLoader.cpp` also names Cruden BV.

**Read.** `GIFLoader.cpp`, `DDSLoader.cpp`, `MD5MeshLoader.cpp`, `AnimationBlender.cpp`, `PidController.inl`, `ENetPeer.cpp`.

**Taken.** Nothing.

**Left out.** GIF: stb, which AQUA has, can read moving GIF files too, so an import should use that and not a second reader. DDS: drawing programs save PNG, and AQUA packs for the graphics card itself. MD5: an old format, and glTF and FBX cover characters. The blender for clips by speed: `StateGraph` mixes by speed and direction. The controller: ten lines without a place that needs it. `SimulateNetwork`: `Match` has loss, delay and vary with a seed.

**Test.** None, no code changed.

### 37 · Blueshift Engine

[PolygonTek/BlueshiftEngine](https://github.com/PolygonTek/BlueshiftEngine/tree/fbc374cbc391e1147c744649f405a66a27c35d89) at `fbc374cbc391e1147c744649f405a66a27c35d89`.

**Status.** Skipped

**License.** Apache-2.0. No NOTICE file.

**Read.** `ComCharacterJoint.cpp`, `AnimBlendTree.cpp`, `ComSpline.cpp`, `ComCharacterController.cpp`, `ComVehicleWheel.cpp`, `tween.lua`.

**Taken.** Nothing.

**Left out.** Joints with limits for each axis, blend trees, splines, wheels and tweens: AQUA has all of them, and the files are thin layers over Bullet and its own engine types.

**Test.** None: no code was added.

### 38 · Hork Engine

[Hork-Engine/Hork-Source](https://github.com/Hork-Engine/Hork-Source/tree/7aafa023cb19ab63ef528c888a3e59bea6982da9) at `7aafa023cb19ab63ef528c888a3e59bea6982da9`.

**Status.** Copied, changed

**License.** MIT, (c) 2017-2025 Alexander Samusev.

**Read.** `MapParser.cpp`, `MapGeometry.cpp`, `ConvexHull.cpp`, `ConvexDecomposition.cpp`, `Freeverb.cpp`, `AudioMixer.cpp`, `NodeMotion.cpp`, `ProceduralMesh.cpp`, `IkLookAtComponent.cpp`, `BehaviorTree.cpp`, the sample with water.

**Taken.** Maps of Quake and TrenchBroom: `importQuake` in `Runtime/src/quake.cpp`. Drop a `.map` file on the view. Brushes become one **HandShape** with a body and a material for each texture, triggers and `clip` brushes become bodies that nobody sees, lights become Lamps, and other entities keep their names and places. The clipping of a plane by all others and the joining of corners are from Hork. The reader is our own.

**Left out.** `CalcTextureVecs`: a HandShape lays its pictures by itself, so shift, turn and size of a picture are lost, and the guide says so. Curved patches and the planes of Doom 3: they stay out with a message. The reverb, IK and behavior trees: AQUA has them.

**Test.** `FeatureTests` `quakeMaps`: a box and half a cube give 48 m3 and 14 corners in a closed shape, a ball lies on it and another one rolls down the slope, and the door, trigger, lamp and start have the right places. Four files that are cut or wrong are refused. In the editor a room was imported and looked at on Direct3D 11. Not tried: a large map of a real game. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `8226dad`

### 39 · Rayne

[uberpixel/Rayne](https://github.com/uberpixel/Rayne/tree/d2f3bd65826a4aa8f1a55692a0482bcb77cc56bc) at `d2f3bd65826a4aa8f1a55692a0482bcb77cc56bc`.

**Status.** Skipped

**License.** MIT by `LICENSE.md`, (c) 2020 Nils Daumann and Sidney Just. But the six files looked at, also in the Jolt module, say "All rights reserved. Unauthorized use is punishable" at their top. So all of it was for comparison only.

**Read.** `RNJoltKinematicController.cpp`, `RNVoxelEntity.cpp`, `RNParticleEmitter.cpp`, `RNRandom.cpp`, `RNSplashShape.cpp`, `RNUILabel.cpp`.

**Taken.** Nothing.

**Left out.** Voxels, particles, random numbers, soft edges of shapes and labels: AQUA has these. No code was copied.

**Test.** None: no code was added.

### 40 · RaZ

[Razakhel/RaZ](https://github.com/Razakhel/RaZ/tree/a7b66134f32a089fabce62f3234132914e4cc264) at `a7b66134f32a089fabce62f3234132914e4cc264`.

**Status.** Copied, changed

**License.** MIT, (c) 2016-2026 Romain Milbert.

**Read.** `BvhFormat.cpp` (all), `MarchingSquares.cpp`, `MarchingCubes.cpp`, `Microphone.cpp`, `Overlay.cpp`, `ObjSave.cpp`, `PerlinNoise.cpp`, `SoundEffect.cpp`.

**Taken.** The reading of the joints of a motion capture file: `loadJoint` in `Runtime/src/bvh.cpp`. The button **Clips of another character** and the command `borrow` now take `.bvh` files. RaZ reads the bones only ("TODO: import animation"). The motion, other joint names (LeftKnee for LeftLeg), the place on the ground and the GLB are our own.

**Left out.** Marching squares and cubes: AQUA has both. The microphone: only calls of OpenAL, and AQUA uses another library. The overlay: a wrapper of Dear ImGui. Writing OBJ and noise: AQUA has them.

**Test.** `FeatureTests` `limbs`: a file with turns about two axes in the order Z, X, Y moves the leg of the example character to the right direction within 0.01, its hips go as far as the legs are long, and the clip starts at the place of the character. A file that promises 9,000,000 frames is refused. In the editor `borrow kick.bvh` gave the clip. Not tried: a long recording from a real studio. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `767edf1`

### 41 · Isetta Engine

[Isetta-Team/Isetta-Engine](https://github.com/Isetta-Team/Isetta-Engine/tree/9f9bd0a2785ee7d944c4e251127ff57970f25754) at `9f9bd0a2785ee7d944c4e251127ff57970f25754`.

**Status.** Copied, changed

**License.** MIT, (c) 2018 The-Engine-Process.

**Read.** `Isetta/IsettaEngine/Input/InputModule.cpp`, `Core/Filesystem.cpp`, `Core/Debug/DebugDraw.cpp`, `Core/Debug/Logger.cpp`, `Core/Config/Config.cpp`, `Core/DataStructures/Trie.cpp`, `Components/Editor/Console.cpp`, `Core/Math/Util.cpp`, `Graphics/GUI.cpp`.

**Taken.** `InputModule::DeadZoneOptimize`, as `stickOf`. AQUA cut the dead zone from each axis alone: a stick a little beside an axis went exactly along it, and the movement began with a jump to 24%.

**Left out.** The console with completion: AQUA has it. Debug lines: AQUA has them. The file module reads at once and in threads of Windows, which AQUA does with its jobs.

**Test.** `HostTests` `sticks`: the direction stays the same, 0 inside of the zone, slow at its edge, full at the end. Not tried with a real controller.

**Commits.** `f483559`

### 42 · FlexEngine

[ajweeks/FlexEngine](https://github.com/ajweeks/FlexEngine/tree/03aab462249bd2332673021e07f5809e9a3639ba) at `03aab462249bd2332673021e07f5809e9a3639ba`.

**Status.** Copied, changed

**License.** MIT, AJ Weeks. The two files have no other notice. The noise filter by Paul Kellet and the filters of the RBJ cookbook in them are published formulas.

**Read.** `FlexEngine/src/Audio/SoundRecipes.cpp` and `SoundSynth.cpp` with their headers (whole), `src/GameSounds.cpp` (playing), `src/Scene/Objects/Road.cpp` L187-300, `src/Scene/Objects/GerstnerWave.cpp` (list of functions), `src/Cameras/VehicleCamera.cpp`.

**Taken.** Both sound files are `Runtime/src/nature.cpp`: 43 sounds from numbers, with 124 variants. The Sound maker had only short game sounds (coin, laser). Now its list has steps on seven grounds, landings, digging, animals, wind, waves, crickets, a campfire and calm music. They are saved as WAV files, and open again in the maker.

**Left out.** The road: AQUA has a Road with banks and its own ground. Gerstner waves: Water has its own sum of waves. The camera of a vehicle: the vehicles of AQUA have one. The cache of sounds: one sound takes a few milliseconds.

**Test.** `FeatureTests makers`: all 43 are loud enough and do not clip, variants differ, the seam of each loop has no step. `TestCreate.ps1` chooses a step with the mouse, takes the next variant and saves it. Nobody listened to them with ears yet.

**Commits.** `3a89e76`

### 43 · FOnline

[cvet/fonline](https://github.com/cvet/fonline/tree/f0d5a3da766318b500b87eb0fdaf38d032473141) at `f0d5a3da766318b500b87eb0fdaf38d032473141`.

**Status.** Skipped

**License.** MIT, (c) 2004-2026 FOnline Community.

**Read.** `ModelCut.cpp` (in parts, again in the second look), `FogOfWar.cpp`, `LineTracer.cpp`, `ImageRecipe.cpp`, `ImageTransforms.cpp`, `SpriteMeshing.cpp`, `Movement.cpp`, `AnimationMovement.cpp`.

**Taken.** Nothing.

**Left out.** `ModelCut` takes the part of a body away that is inside a box or a round shape, so that it does not show through clothes. It is good code, but 613 lines. It is only of use when a character can put on clothes that follow the bones of another model, and nothing of that kind was found in AQUA. The maker of a model with fixed clothes deletes the hidden skin before the export. Clothes that share a skeleton must come first; then this file is worth another look. The fog of war and the lines belong to hexagons and to messages of its server. Outlines of sprites came with 16 Cocos2d-x.

**Test.** None: no code was added.

### 44 · XLE

[xlgames-inc/XLE](https://github.com/xlgames-inc/XLE/tree/69cc4f2aa4faf12ed15bb4291c6992c83597899c) at `69cc4f2aa4faf12ed15bb4291c6992c83597899c`.

**Status.** Skipped

**License.** MIT, (c) 2015 XLGAMES Inc.

**Read.** `VegetationSpawn.cpp`, `Erosion.cpp`, `SunFlare.cpp`, `Rain.cpp`, `Noise.cpp`, `AnimationDecisionTree.h`, `StringFormatTime.cpp`.

**Taken.** Nothing.

**Left out.** Plants, erosion, the flare of the sun, rain and noise: AQUA has them. The rest of these files are calls of its own layer for Direct3D 11.

**Test.** None: no code was added.

### 45 · ÖbEngine

[ObEngine/ObEngine](https://github.com/ObEngine/ObEngine/tree/932ad92df724caf202c0cf89d1f6dd393c1ff192) at `932ad92df724caf202c0cf89d1f6dd393c1ff192`.

**Status.** Copied, changed

**License.** MIT, (c) 2016-2021 ObEngine. The file has no header of its own.

**Read.** `src/Core/Graphics/Color.cpp`, `src/Core/Graphics/NinePatch.cpp`, `src/Core/System/MountablePath.cpp`, `Path.cpp`, `Cursor.cpp`, `src/Core/Utils/MathUtils.cpp`, `StringUtils.cpp`, `src/Core/Input/InputButtonMonitor.cpp`.

**Taken.** The table of color names and the reading of a name or `#rgb`, as `readColor`. A color field takes them when you paste. Before, only `#rrggbb` and three numbers worked.

**Left out.** Pictures with nine parts: AQUA has none, but no part of its menus asks for one yet. Paths with mounts: they need a second way to find files. Cursor: see Yave.

**Test.** `FeatureTests` `colors`: names in any case, both short and long numbers, and nine wrong texts. The right-click menu in the editor was not run for it: it calls the same function.

**Commits.** `fd56c61`

### 46 · Thunder Engine

[thunder-engine/thunder](https://github.com/thunder-engine/thunder/tree/5b58859ff62c14d71fe79c7790b9232931d03002) at `5b58859ff62c14d71fe79c7790b9232931d03002`.

**Status.** Copied, changed

**License.** Apache-2.0, (c) Evgeniy Prikazchikov. No NOTICE file.

**Read.** `modules/editor/tiledimporter/converter/tiledmapconverter.cpp` and `tiledsetconverter.cpp`, `editor/src/viewport/cameracontroller.cpp`, `handles.cpp`, `editor/src/editor/undostack.cpp`, `editor/src/converters/prefabconverter.cpp`, `modules/editor/texturetools/editor/tools/spritetool.cpp`.

**Taken.** How `ProgressBar::draw` shows a part of a picture: it cuts the region of the picture by the value. In AQUA an **Image** of a Canvas gets `filled_by`, `full` and `filled` in `Runtime/src/interface.cpp`: a bar, a tank or a heart that fills with a kept number.

**Left out.** The import of maps from Tiled would be of use, but this code does not work as it is: it gives base64 text to the unpacking without decoding it, puts four bytes before zlib data that do not belong there, goes on forever after an error in it, reads no CSV, and takes the first number of the last tile set for all layers. It also needs pugixml, which AQUA does not have. What would stay is a list of attributes. The camera, the handles, undo and sprite cutting: AQUA has each of them.

**Test.** `FeatureTests screens`: five numbers, below 0 to above full, from the left and from the bottom, after saving and loading. `TestInterface` passes. Looked at in the editor on Direct3D 11.

**Commits.** `dc34525`

### 47 · NcEngine

[NcStudios/NcEngine](https://github.com/NcStudios/NcEngine/tree/be32e08ae771cfc31039eb674f447f0ef64d43ed) at `be32e08ae771cfc31039eb674f447f0ef64d43ed`.

**Status.** Skipped

**License.** MIT, (c) 2019-2026 Jaremie Romer and McCallister Romer.

**Read.** `Vehicle.cpp`, `EmitterState.cpp`, `CollisionQuery.cpp`, `Config.cpp`, `GeometryAnalysis.cpp`. Second look, in parts: the mixing in `AudioSource.cpp` and `NcAudioImpl.cpp`, the changes of state in `SkeletalAnimationController.cpp`, `GizmoToolbar.cpp`, `SpawnPropertyGenerator.h`, the function list of `Random.h`.

**Taken.** Nothing.

**Left out.** The vehicle and the queries are short calls of Jolt, which AQUA makes too. Its particles have fewer settings than ours. Sound is a volume for each ear by the direction, the states of clips change on a condition, and the handles are those of ImGuizmo: AQUA has more of each.

**Test.** None: no code was added.

### 48 · Yave

[gan74/Yave](https://github.com/gan74/Yave/tree/702171e8168cf6683dc613eb28da02dde7dbc267) at `702171e8168cf6683dc613eb28da02dde7dbc267`.

**Status.** Copied, changed

**License.** MIT, (c) 2016-2026 Grégoire Angerand, in the headers.

**Read.** `editor/ImGuiPlatform.cpp`, `yave/window/Win32Window.cpp`, `editor/utils/StringMatcher.cpp`, `editor/utils/CameraController.cpp`, `editor/utils/crashhandler.cpp`, `editor/widgets/Gizmo.cpp`, `EngineView.cpp`, `Outliner.cpp`, `editor/systems/UndoRedoSystem.cpp`.

**Taken.** `to_cursor_shape`, `to_windows_cursor_icon` and `set_cursor_shape`. The pointer in AQUA was always an arrow. Now it shows what a drag at the edge of a panel does, and a line over text.

**Left out.** The search for words in any order: the one of Godot does this too. The crash handler: that of AQUA tells more. Gizmo and undo: AQUA has them.

**Test.** `HostTests` `cursors`: the shape that the window sets for each part. The pointer over real panels was not looked at, as a picture of the editor does not have it.

**Commits.** `81f7f1f`

### 49 · Garden

[cfnptr/garden](https://github.com/cfnptr/garden/tree/f4c1b528cdebb7a57582497dc1d7d563c0f4e1c7) at `f4c1b528cdebb7a57582497dc1d7d563c0f4e1c7`.

**Status.** Copied, changed

**License.** Apache-2.0, (c) 2022-2026 Nikita Fediuchin, in the header. No NOTICE file.

**Read.** `source/editor/system/hierarchy.cpp`, `log.cpp`, `transform.cpp`, `render/mesh-gizmos.cpp`, `source/system/file-watcher.cpp`, `locale.cpp`, `settings.cpp`, `input.cpp`, `ui/input.cpp`.

**Taken.** The part of `HierarchyEditorSystem::preUiRender` that scrolls the list while something is dragged at its upper or lower edge. In AQUA, an object could not go to a place that was out of view.

**Left out.** The log with a search and levels: AQUA has it. Watching files, languages and settings: AQUA has them.

**Test.** `TestEdits.ps1`, runs `near` and `far`: with 100 objects, a drag to the lower edge ends in O21, and one that waits there ends in O27, which was out of view.

**Commits.** `3ed358b`

### 50 · MoerEngine

[NJUCG/MoerEngine](https://github.com/NJUCG/MoerEngine/tree/ff9cb79a79f6e4405fed026057c6fd7deb6cc9e2) at `ff9cb79a79f6e4405fed026057c6fd7deb6cc9e2`.

**Status.** Copied, changed

**License.** Apache-2.0, (c) 2023-2025 The MoerEngine Contributors. No NOTICE file for the engine: those in the project belong to libraries under `3rdparty`.

**Read.** `source/runtime/core/source/platform/Windows/WindowsCrashDiagnostics.cpp` (whole).

**Taken.** `CreateUniqueArtifactPair` and the order of `WritePreDumpMetadata` and `AppendCompletionMetadata`. In AQUA, two programs that stopped in one second wrote one report, and there was no text when the dump failed.

**Left out.** The thread that waits for a fault from the start of the program and its fixed memory: AQUA makes the thread at the fault. This is weaker when no memory is left. It would be a second system for the same task.

**Test.** `TestRecovery.ps1`: three AQUA that crash at the same time leave three texts and three dumps. The program before the change did not pass: one of the three did not end in time. Why it hung was not found out. The dump that fails was not made to happen.

**Commits.** `0cba55d`

### 51 · Echo Engine

[timi-liuliang/echo](https://github.com/timi-liuliang/echo/tree/ad6a6bcd5ad28d2dacdd8f421525799cd2575b64) at `ad6a6bcd5ad28d2dacdd8f421525799cd2575b64`.

**Status.** Design only

**License.** MIT, (c) 2018 Liang Liu. No code was copied.

**Read.** `engine/core/input/input.cpp` (the queue of events). Most of the `editor` folder is Qt, with licenses that do not fit, and was not opened.

**Taken.** The idea that input stays in its order until the game has seen it. The code in `processEvents` of `Runtime/host/window.cpp` is our own: the second change of a key in one call, and a mouse move after a click, wait for the next frame. Before, a short press between two slow frames was lost, and a click counted at the wrong place.

**Left out.** Other parts of the engine: not looked at in depth.

**Test.** `HostTests` `quick`: key, click and move between two frames. It failed before the change and passes now.

**Commits.** `722c84b`

### 52 · StereoKit

[StereoKit/StereoKit](https://github.com/StereoKit/StereoKit/tree/422752b4b2ec02b2933ae7959acb687b71f17f20) at `422752b4b2ec02b2933ae7959acb687b71f17f20`.

**Status.** Copied, changed

**License.** MIT, (c) 2019 Nick Klingensmith. The file has the same notice.

**Read.** `StereoKitC/asset_types/model_stl.cpp`, `model_ply.cpp`, `StereoKitC/systems/input_keyboard.cpp`, `StereoKitC/platforms/win32.cpp`, `platform_common_win.cpp`, `StereoKitC/color.cpp`, `StereoKit/Util/Gradient.cs`.

**Taken.** The import of STL, text and binary, as `readStl`. AQUA had no way to open files from CAD programs and for 3D printing.

**Left out.** PLY: rare for games. Gradients: AQUA has none, and no value in it takes one yet. The smooth way to read STL: faces of CAD models look right with flat ones.

**Test.** `FeatureTests` `stlFiles`: the same shape as text and binary, upright, not mirrored, with its size, and a file that is cut off.

**Commits.** `ed0e615`

### 53 · olcPixelGameEngine

[OneLoneCoder/olcPixelGameEngine](https://github.com/OneLoneCoder/olcPixelGameEngine/tree/257469ce0ed7342034f865c7eec6cea0c87aea75) at `257469ce0ed7342034f865c7eec6cea0c87aea75`.

**Status.** Copied, changed

**License.** OLC-3 (three clauses like BSD), OneLoneCoder.com. The file has the license and the copyright in its header.

**Read.** `utilities/olcUTIL_Camera2D.h` (whole), `olcPixelGameEngine.h` (sprites, layers, decals), the lists of `extensions/` and `utilities/`.

**Taken.** The ways EdgeMove, FixedScreens and SlideScreens of the camera run in `Camera2D::target` in `Runtime/src/flat.cpp`. The component **Camera2D** has the setting `way`: all the time, when the object leaves a box, or screen by screen. `smooth` makes the slide, at 0 it jumps. AQUA could only follow all the time.

**Changed.** The original cuts numbers toward zero, so the screens left of 0 and below 0 were wrong. Here they are rounded down. Screens start at the edges `left` and `bottom` when those are used.

**Left out.** Drawing to the screen by pixel, the sound extension and the window: AQUA has bgfx, its own mixer and its own window.

**Test.** `FeatureTests flatLevels`: a player walks left, stands and walks right, and the view is on the right screen each time, or two meters behind with a box. `TestFeatures.ps1`: all 24 example levels, in AQUA and exported, on Direct3D 11, Vulkan and OpenGL.

**Commits.** `a6e56b1`

### 54 · LÖVE

[love2d/love](https://github.com/love2d/love/tree/cd273035e9b06cc3d5e2e73a3df0deaada25443d) at `cd273035e9b06cc3d5e2e73a3df0deaada25443d`.

**Status.** Copied, changed

**License.** zlib for LÖVE, (c) 2006-2026 LOVE Development Team. `license.txt` names the licenses of the parts from others; nothing from those was read.

**Read.** `BMFontRasterizer.cpp`, `ImageRasterizer.cpp`, `Polyline.cpp`, `BezierCurve.cpp`, `ParticleSystem.cpp`, `MathModule.cpp`, `Joystick.cpp`, `Effect.cpp`.

**Taken.** `BMFontLine` and the loop of `parseConfig` read the text form of BMFont in `Runtime/src/picturefont.cpp`. A **Canvas** has a file for it, and all words below it use those letters. The drawing (`Runtime/host/picture_font.hpp`) is a font loader of Dear ImGui, written by us, so wrapping and fitting stay the same code. Packages, exports and the list of what a file uses know the picture of the font.

**Left out.** Kerning: Dear ImGui has none. The forms XML and binary of BMFont. `ImageRasterizer.cpp` needs a list of the letters beside the picture. Particles, curves, triangles and rumble: AQUA has them. Audio effects belong to OpenAL. Lines with corners have no user here.

**Test.** `FeatureTests pictureFonts`: a file is read, å is there, a letter grows by one and a half, the picture goes along in a packed level, and damaged files are refused. Seen in pictures: the editor and an exported game with å, a Russian and a Chinese letter from the normal font; a damaged .fnt and a missing picture with an error in the console and the normal font; a file that was damaged and made good again while AQUA was open; a package that was let in elsewhere. The tests without gpu, `TestInterface`, `TestExport` and `TestPackages` passed on this commit.

**Commits.** `8e4cf34`

### 55 · Fling Engine

[flingengine/FlingEngine](https://github.com/flingengine/FlingEngine/tree/aacc9cbe1943f5a5f6ea0c3bf5d2b45bdef7a632) at `aacc9cbe1943f5a5f6ea0c3bf5d2b45bdef7a632`.

**Status.** Copied, changed

**License.** MIT, (c) 2019 Ben Hoffman.

**Read.** `Language.cpp` (all), `DisplayText.cpp`, `CrashHandler.cpp`, `SimMath`, `InputRecording.cpp`, `TickLimiter.cpp`.

**Taken.** The rules for words that change with a number: `pluralCategory` in `Runtime/src/words.cpp`. A text can say `{coins} {coins|coin|coins}`, and a translation has as many forms as its language needs. AQUA had one text for all numbers.

**Left out.** Arabic and Hebrew: the texts of AQUA cannot show them. Numbers and dates in the way of a language: no text of a game has shown a need yet, a later candidate. The recording of input: AQUA has the record of a play. The crash reports: AQUA has them.

**Test.** `FeatureTests` `words`: English, Polish, French, Japanese and Swedish texts in a table, and single numbers in six more languages. No person who speaks them read the texts. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `8bf3e85`

### 56 · Supernova Engine

[skaarj1989/SupernovaEngine](https://github.com/skaarj1989/SupernovaEngine/tree/ed04baf18e4f722b0f67c75d11c08f02b960a777) at `ed04baf18e4f722b0f67c75d11c08f02b960a777`.

**Status.** Skipped

**License.** MIT, (c) 2023-2024 Dawid Kurek.

**Read.** `ShapeCreatorWidget.cpp`, `CharacterVirtual.cpp`, `OutlineRenderer.cpp`, `tween.lua`, `CharacterController.lua`.

**Taken.** Nothing.

**Left out.** Bodies of several shapes, a character of Jolt, outlines and tweens: AQUA has them.

**Test.** None: no code was added.

### 57 · RavEngine

[RavEngine/RavEngine](https://github.com/RavEngine/RavEngine/tree/f5853bcb50a5b80f79fcfae515f06cc2c7a4db48) at `f5853bcb50a5b80f79fcfae515f06cc2c7a4db48`.

**Status.** Skipped

**License.** Apache-2.0.

**Read.** `AudioPlayer.cpp`, `InputManager.cpp`, `PhysicsSolver.cpp`, `Tween.hpp`, `NavMeshComponent.cpp`. Second look, in parts: `AudioSpace.cpp`, `AudioSpaceBoxReverbation.cpp`, the layers in `AnimatorComponent.cpp`, the function lists of `Light.cpp`, `GUI.cpp`, `VirtualFileSystem.cpp` and `AudioSource.cpp`.

**Taken.** Nothing.

**Left out.** Its rooms with sound are calls of Steam Audio and Resonance Audio, two large libraries. Its layers of clips are calls of ozz-animation. Navigation is a sample of Recast, and AQUA has its own. The rest is thin code over PhysX, SDL, RmlUi and a tween library.

**Test.** None: no code was added.

### 58 · Pragma

[Silverlan/pragma](https://github.com/Silverlan/pragma/tree/5f6ba22452dae3c03bea7c21316d8bcfe910b3bc) at `5f6ba22452dae3c03bea7c21316d8bcfe910b3bc`.

**Status.** Skipped

**License.** MIT (c) 2019 Silverlan, with SPDX lines in the files. `buss_ik` is the work of Samuel Buss with its own notice.

**Read.** Console with completion and history (`gui/console.cpp`, `gui/command_line_entry.cpp`, `lua_run_autocomplete.cpp`, `line_noise.cpp`, `convar.cpp`), windows that snap (`gui/transformable.cpp`), fire (`base_flammable.cpp`), eyes (`eye_util.cpp`, only its beginning). The water surface simulator was only seen as a list of functions.

**Taken.** Nothing.

**Left out.** The console, the snapping windows and fire are in AQUA already, and go as far or further. The file for eyes is tied to the eye data of its own model format, which AQUA has not. The task of the guide, acoustic probes, needs a baked sound system that AQUA has not.

**Test.** None. Nothing was changed.

### 59 · Oxylus

[oxylusengine/Oxylus](https://github.com/oxylusengine/Oxylus/tree/a422ecb7c4dadb4f64c67c81c004d31b210a12d6) at `a422ecb7c4dadb4f64c67c81c004d31b210a12d6`.

**Status.** Copied, changed

**License.** Apache-2.0, (c) 2026 Hatrickek. No NOTICE file, and no header in the source file. The comment at the code says that it was changed.

**Read.** `SpecularGlossiness.cpp` (all), `VertexSnap.cpp`, `RuntimeConsole.cpp`, `terrain_generate` shader, `Cinematic`.

**Taken.** The change of old glTF materials with specular and glossiness to base color, metal and roughness, for single values and for each point of the pictures: `toMetallicBaseColor` and `converted` in `Runtime/src/gltf.cpp`. Before, such a model came in white and dull. A file that also has the newer values stays as it was.

**Left out.** Vertex snapping, the console, the terrain and the cinematics: AQUA has its own.

**Test.** `FeatureTests` `oldMaterials`: a red metal and a dull gray in two pictures of other sizes come back within 2 of 255, gold without a picture gets metal 1, plastic with a picture keeps that picture, and an exported game takes the source pictures along. The time for large pictures was not measured; the result is kept after the first time. The tests ran on the tree with all changes of this batch, not on each commit.

**Commits.** `8cc0b53`

### 60 · Viry3D

[stackos/Viry3D](https://github.com/stackos/Viry3D/tree/a57638c4b807faa7cbaa11f2019cab47029ca5ba) at `a57638c4b807faa7cbaa11f2019cab47029ca5ba`.

**Status.** Skipped

**License.** Apache License 2.0, Stack. Two parts look like ports of other work without its notice. `SpringBone.cpp` has the same names and steps as the script SpringBone of Unity-chan, which has a license of its own with limits. `Navigation2D.cpp` and `NavigationPolygon.cpp` have the design and the names of Godot's Navigation2D (MIT). Neither was copied.

**Read.** `lib/src/animation/AnimationCurve.cpp`, `lib/src/physics/SpringBone.cpp`, `lib/src/2d/Navigation2D.cpp`, `lib/src/ui/LineView.cpp`, `lib/src/graphics/CubeMapToSphericalPolynomialTools.cpp`, and the list of all files.

**Why nothing.** The tangents of `AnimationCurve::Evaluate` are the cubic Hermite curve that AQUA has for imported animations (`Track::cubic`), and keys made in AQUA have two handles. AQUA has light from the sky by its own way, a navigation mesh, lists that scroll in menus, and its own spring bones. The other files are the renderer Filament, FFmpeg and VMA from others, under their own licenses.

### 61 · Radium Engine

[STORM-IRIT/Radium-Engine](https://github.com/STORM-IRIT/Radium-Engine/tree/90a82818d28318a900666dea5995986d1544941f) at `90a82818d28318a900666dea5995986d1544941f`.

**Status.** Copied, changed

**License.** Apache License 2.0, the Radium-Engine contributors. There is no NOTICE file, and the file has no own header.

**Read.** `src/Core/Geometry/CatmullClarkSubdivider.cpp` (whole), `LoopSubdivider.cpp`, `MeshPrimitives.cpp`, `src/Core/Animation/DualQuaternionSkinning.cpp`.

**Taken.** Catmull-Clark subdivision as `HandShape::subdivide` in `Runtime/src/handshape.cpp`: the middles of faces, the middles of edges, the new places of old corners, the rule for the rim of a hole. The button **Round** of Edit shape and the command `shape round` call it. AQUA could only bevel, so a round shape by hand was not possible.

**Left out.** The operations that are kept to apply the steps again to a moved mesh, and the triangles at the end: a shape by hand keeps faces with four corners. Loop subdivision: it is for triangles only. Dual quaternion skinning: open, a second look comes with the rendering entries.

**Test.** `FeatureTests handShapes`: the numbers of corners and faces, exact places after one step, and the volume after three steps against an own calculation in Python (2.66462). An open box keeps its rim. Fifty random shapes stay closed. `TestShapes.ps1` presses the button twice and finds 96 faces in the saved level.

**Commits.** `36aed38`

### 62 · pmtech

[polymonster/pmtech](https://github.com/polymonster/pmtech/tree/1c4d6810836f6da2b8d9f4955aead7b9048e0b83) at `1c4d6810836f6da2b8d9f4955aead7b9048e0b83`.

**Status.** Skipped

**License.** MIT, Alex Dixon. `volume_generator.cpp` uses `sdf_gen`, which is by others and was not checked.

**Read.** The scalar tests of `core/put/source/ecs/ecs_cull.cpp`, the start of `volume_generator.cpp` and of the tool `mesh_opt.cpp`, and the list of functions in `post_process.pmfx` and `ray_march.pmfx`.

**Left out.** Culling of many boxes at once: AQUA tests a ball and then the box of each object, and the graphics card tests the plants. Nothing showed that this is slow, and it was not measured. Volumes from a scene: AQUA has no renderer that would show them. The old television, depth of field and steady edges: AQUA has them.

**Test.** None. No code was changed, and nothing was measured.

### 63 · EveryRay

[steaklive/EveryRay-Rendering-Engine](https://github.com/steaklive/EveryRay-Rendering-Engine/tree/6b18366c57b370aeaf21774233c91095ebb1d309) at `6b18366c57b370aeaf21774233c91095ebb1d309`.

**Status.** Copied, changed

**License.** MIT, Gen Afanasev.

**Read.** `content/shaders/FurShell.hlsl`, `ER_FurShellMaterial.cpp`.

**Taken.** `VSMain` and `PSMain` (L54-122): 4 to 16 layers, and none where the hairs are thinner than a pixel. 0 at the start: then the old shaders run, and their compiled files did not change.

**Left out.** Pictures for the height, the mask and the color of the hairs, and wind. Fur has no shadow of its own, and there is none on cloth, terrain, impostors, far copies that fade, plants that the graphics card picks, and surfaces of your own.

**Test.** `Tests::fur`: hairs stand out of a ball and of the same ball with bones, longer ones more, and far away nothing is drawn. `Tests::materials` takes the new value too. `gpu-d3d11`, `gpu-d3d12`, `gpu-vk` and `gpu-gl` pass. Time of the graphics card at 1920 x 1080 on Direct3D 11, median of 90 frames, two rounds: a character that fills the height of the picture 1.25 to 3.2 ms, a carpet that fills most of the picture 1.6 to 9.7 ms, the same things 14 m away 1.1 to 1.25 ms. With 24 layers the carpet took 13.3 ms and looked the same. Pictures of a character, a carpet and a ball were looked at. Not checked: the flicker of thin hairs in motion.

**Commits.** `31c5752`

### 64 · Doriax

[doriaxengine/doriax](https://github.com/doriaxengine/doriax/tree/ef9be7ac64d448f3476195cddecebadaf7e4ecb2) at `ef9be7ac64d448f3476195cddecebadaf7e4ecb2`.

**Status.** Copied, changed

**License.** MIT, Eduardo Doria and contributors. The file has its own SPDX line. Nothing from others is in the function.

**Read.** `editor/util/TerrainErosion.cpp`: `hydraulic` (L55-196) and `thermal` (L198-242), `editor/util/TerrainErosion.h`.

**Taken.** `TerrainErosion::thermal` runs as `Terrain::slump` in `Runtime/src/terrain.cpp`. AQUA had rain only, so a steep wall of a raised hill stayed a wall. Called by the button **Let it slide** in the Terrain window and by the command `slump`.

**Left out.** `hydraulic`: AQUA has the same method (`Terrain::erode`), and it works on slopes of the whole field. The region and the falloff of a brush: no brush uses it yet.

**Test.** `FeatureTests`: a pillar of 12 m on cells of 1 m becomes a heap. The steepest step goes from 12 m to 1 m at 45 degrees, no soil is lost, both sides are the same. `TestDeveloper.ps1` runs the command in the editor, and `TestExport.ps1` finds the notice in an exported game.

**Commits.** `ac7aa13`

### 65 · Intel OSPRay

[RenderKit/ospray](https://github.com/RenderKit/ospray/tree/a74e2670136d664eb1bf185b95c80829e2f859d7) at `a74e2670136d664eb1bf185b95c80829e2f859d7`.

**Status.** Copied, changed

**License.** Apache License 2.0, Copyright 2009 Intel Corporation. No NOTICE file was found in the list of files.

**Read.** `modules/cpu/camera/PanoramicCamera.ispc`.

**Taken.** The angles of `PanoramicCamera_initRay`. The game draws six sides that overlap by 15 %, three frames each, and makes one PNG from them. Bloom, dark corners, fringes, flare, grain, contact shadows, mirrors in the picture, god rays, blur and the adapting eye are off in it.

**Left out.** Stereo, a part of the round, and data in the file that says it is a 360 degree picture. Some pages need to be told.

**Test.** `CoreTests`: six painted sides give the right color for every way, also at the seams, for a wide and for a high window. `TestCharacter.ps1`: size and the two ends on Direct3D 11, Vulkan and OpenGL (0.41 of 255). Seams in a level with 24 boxes, shadows and ambient occlusion: the mean step to the next pixel is 1.9 of 255 at a side seam and 1.0 beside it, and 1.2 and 1.3 at the seams to above and below. The largest one is about 5, from ambient occlusion on a dark box close to the camera. Not checked: particles, which face the camera and can show a step, water, and a viewer for such pictures.

**Commits.** `24c6615`

### 66 · Simple Software Graphics Engine

[Angelo1211/SoftwareRenderer](https://github.com/Angelo1211/SoftwareRenderer/tree/72413c7de8b1ea820e21938761cd1318700412da) at `72413c7de8b1ea820e21938761cd1318700412da`.

**Status.** Skipped

**License.** MIT, Angel Ortiz.

**Read.** `src/rasterizer.cpp` (lines and triangles). `camera.cpp`, `softwareRenderer.cpp`, `objParser.cpp` and `include/shader.h` were fetched, but not read in full.

**Left out.** A renderer on the processor: AQUA draws on the graphics card, and a second renderer has no use there. The reader for OBJ: AQUA has tinyobjloader. The rules for edges of triangles: the graphics card has them.

**Test.** None. No code was changed, and nothing was measured.

### 67 · Hybrid Rendering Engine

[Angelo1211/HybridRenderingEngine](https://github.com/Angelo1211/HybridRenderingEngine/tree/67a03045e7a96df491b3b0f21ef52c453798eafb) at `67a03045e7a96df491b3b0f21ef52c453798eafb`.

**Status.** Skipped

**License.** MIT, Angel Ortiz.

**Read.** `clusterCullLightShader.comp`, the first half of `PBRClusteredShader.frag`, and the list of functions in `src/renderManager.cpp` and `src/scene.cpp`.

**Left out.** Lists of lamps for each part of the view: AQUA has its own lists of lamps (`lamps.sh`). Shadows of point lights in a cube: AQUA has maps for them in one picture. Light from the surroundings: AQUA has it.

**Test.** None. No code was changed, and nothing was measured.

### 68 · pbrt-v4

[mmp/pbrt-v4](https://github.com/mmp/pbrt-v4/tree/b606ad9939ba076952c99e3a1a3e0a5d10f37fd9) at `b606ad9939ba076952c99e3a1a3e0a5d10f37fd9`.

**Status.** Copied, changed

**License.** Apache License 2.0, Matt Pharr, Wenzel Jakob and Greg Humphreys. The sky data in `src/ext/skymodel` has a license of its own (BSD).

**Read.** `src/pbrt/cpu/aggregates.cpp` (build and intersect), `src/pbrt/lightsamplers.cpp`, the list of `util/`.

**Taken.** The split of `BVHAggregate::buildRecursive` by the surface area heuristic, and the order near child first of `BVHAggregate::Intersect`, in `Scenery::split` and `Scenery::cast` in `Runtime/src/bounce.cpp`. This is the tree of the light in rooms (the component RoomLight). It split in the middle before.

**Measured.** A closed room with 260 spheres and rings, 4,608 points, best of 3, three runs each, on this computer with other work on it: 5023, 4947 and 4458 ms before, 2467, 2383 and 2190 ms after. The sum over all points is the same to six digits.

**Left out.** Choosing lights by chance (`PowerLightSampler`, `BVHLightSampler`): the light in a room takes all lamps with the same rays each time, so it has no noise. Building in parallel: the light runs on a job already.

**Test.** `FeatureTests rooms` passes as before. The measurement is not in the tests.

**Commits.** `d58483d`

### 69 · Mitsuba 3

[mitsuba-renderer/mitsuba3](https://github.com/mitsuba-renderer/mitsuba3/tree/a000d03bd0a5c2efb0faf085b784ffc5cc488b98) at `a000d03bd0a5c2efb0faf085b784ffc5cc488b98`.

**Status.** Copied, changed

**License.** BSD-3-Clause, Wenzel Jakob.

**Read.** `src/bsdfs/thindielectric.cpp` as a whole.

**Taken.** The sum of the light that goes around between the two faces of a pane, from `ThinDielectric::sample`, in the glass part of `Runtime/shaders/lit.sh`. AQUA mirrored at the front face only, so glass was too dark in front of dark things.

**Measured.** A clear pane before a black wall, under a white sky: 58 of 255 before, 90 after, the same on Direct3D 11 and 12, Vulkan and OpenGL. Without the pane it is 8.

**Changed for users.** All glass mirrors about twice as much when you look straight at it. There is no switch: this is what glass does.

**Left out.** Choosing a ray by chance and the polarized parts: AQUA draws both at once.

**Test.** `RenderTests`, `twoFaces`.

**Commits.** `9909cd2`

### 70 · Intrinsic

[begla/Intrinsic](https://github.com/begla/Intrinsic/tree/bbe988993d09cb282a6629db412d764d0daa2e06) at `bbe988993d09cb282a6629db412d764d0daa2e06`.

**Status.** Copied, changed

**License.** Apache License 2.0, Copyright 2017 Benjamin Glatzel. The repository has no NOTICE file at its root.

**Read.** `IntrinsicCoreComponentsPostEffectVolume.cpp`, `IntrinsicCoreResourcesPostEffect.h`, the swarm, the decal, the camera controller and the player.

**Taken.** The blend factor of `blendPostEffects` (L62-115), as new fields of a component that AQUA has. `GameScripts` has no comments, so the source is only named in the docs.

**Left out.** A file for a look: the fields are enough. The sun and the sky by place: the light would jump in shadows.

**Test.** `ScriptTests`: outside, on the way in and inside, and the values of the level count too. The older test of `light`, `fog`, `reach` and `fade` passes without a change. `CollectorTests` pass. A picture from an exported game was looked at: little color and dark corners. With two such places at once, their looks are multiplied. This was not tested.

**Commits.** `9183deb`

### 71 · Cycles

[blender/cycles](https://github.com/blender/cycles/tree/7c48cb71e997a022595910549ab6c5a8bb6c0e8d) at `7c48cb71e997a022595910549ab6c5a8bb6c0e8d`.

**Status.** Copied, changed

**License.** Apache License 2.0, Blender Foundation (`src/kernel/svm/math_util.h` and `src/kernel/tables.h` say so themselves). The LICENSE file lists other licenses for `third_party`.

**Read.** `src/kernel/svm/math_util.h`, `src/kernel/svm/blackbody.h`, `src/kernel/tables.h`, `src/util/ies.cpp`, the lists of `src/kernel/svm` and `src/util`.

**Taken.** `svm_math_blackbody_color_rec709` with its three tables, as `warmth` in `Runtime/src/shading.cpp`. A right-click on the name of any color in the Inspector has **Warmth** with eight lights from a candle to a blue sky. Scripts can call `warmth(kelvin)`.

**Left out.** Files with the light of real lamps (`ies.cpp`): each lamp would need a texture in the shader of the lamps, and its 16 places are full. The nodes for materials: AQUA has a graph for surfaces with noise, bricks and waves.

**Test.** `FeatureTests makers`: a candle is red, 6500 K is almost white, and there is no step anywhere between 100 and 20000 K. `TestFields.ps1` sets the sun to a light bulb with the mouse and reads the saved level.

**Commits.** `5b8d716`

### 72 · appleseed

[appleseedhq/appleseed](https://github.com/appleseedhq/appleseed/tree/c4ba82893febd711befb194f905e955d3ee143a3) at `c4ba82893febd711befb194f905e955d3ee143a3`.

**Status.** Copied, changed

**License.** MIT, Francois Beaune, Jupiter Jazz Limited, The appleseedhq Organization. The table of the Hosek sky has a license of its own and was not used.

**Read.** `preethamenvironmentedf.cpp`, `sunlight.cpp`, `tonemapapplier.cpp`, the lists of `foundation/math` and `renderer/modeling`.

**Taken.** The sky of Preetham and the light of the sun through the air, as `realSky` in `Runtime/src/environment.cpp`. **Lighting** has **Haze** and **Real sky**: the sun, the zenith and the horizon get their colors from nature for where the sun stands. Command `sky <haze>`.

**Left out.** The tone curves: AQUA has three, and one of theirs comes from Shadertoy. The bounding trees: entry 68 did this for the light in rooms.

**Limits.** The sky of a level is the same to all sides, so the horizon is the mean of 32 directions. The colors stay when the sun moves later: select **Real sky** again. The component Day has colors of its own.

**Test.** `FeatureTests makers`: blue above at noon, red light and a warm horizon in the evening, paler with haze. `TestFields.ps1` selects the button and reads the saved level. Looked at in the editor at three heights of the sun with two hazes, on Direct3D 11.

**Commits.** `fc0a590`

### 73 · LuxCoreRender

[luxcorerender/LuxCore](https://github.com/luxcorerender/LuxCore/tree/e4d5ba5d7943b5b9d2a71bc2e0aeb9ab256456bb) at `e4d5ba5d7943b5b9d2a71bc2e0aeb9ab256456bb`.

**Status.** Copied, changed

**License.** Apache License 2.0, the LuxCoreRender authors. `deps/` and the sky data have licenses of their own.

**Read.** `src/slg/film/convtest/filmconvtest.cpp` (whole), the list of `src/slg/film/imagepipeline/plugins/`.

**Taken.** The test of `FilmConvTest::Test`: compare with the pass before, take the largest change, stop when no value changes more than a threshold. In `lightRoom` in `Runtime/src/bounce.cpp`. The light in rooms had four bounces always, so bright rooms were too dark. Now it stops when it hardly changes, after 12 bounces at most.

**What a user sees.** Rooms with bright walls are brighter than before. In the grey room of the measurement for entry 68 it is 20% more light, after 9 bounces. Levels with RoomLight can need a lower `strength` when they were set by eye.

**Left out.** The pictures of the camera pipeline: AQUA has its own film looks. The denoisers: the light in rooms has no noise.

**Test.** `FeatureTests rooms`: a closed box whose walls glow. With a reflectance of 0.6 the light must be 2.5 times that of black walls, within 2%. Four bounces give 2.18. All 15 test groups pass on Direct3D 11, Direct3D 12, Vulkan and OpenGL.

**Commits.** `f424a76`

### 74 · RealEngine

[zhaijialong/RealEngine](https://github.com/zhaijialong/RealEngine/tree/f0d2d6aa64b0b964361ff39803a9435bbdf3f082) at `f0d2d6aa64b0b964361ff39803a9435bbdf3f082`.

**Status.** Skipped

**License.** MIT, Jialong Zhai. `dof_common.hlsli` points to code by others.

**Read.** `shaders/motion_blur/reconstruction_filter.hlsl`, `source/world/animation.cpp`, a part of `source/renderer/lighting/gi_denoiser.cpp`.

**Left out.** The motion blur with tiles: it needs three more passes, and AQUA got its weights from MiniEngine (29). The noise filter for traced light: AQUA traces no rays in a picture. Clips: AQUA has more. The hair light with its table was seen in the list of files, but not read.

**Test.** None. No code was changed, and nothing was measured.

### 75 · Razix

[Pikachuxxxx/Razix](https://github.com/Pikachuxxxx/Razix/tree/c25c028814125c1b5cda4a57a76a89739cee8861) at `c25c028814125c1b5cda4a57a76a89739cee8861`.

**Status.** Skipped

**License.** Apache License 2.0. Some shaders (the clouds and the sky) name Shadertoy as their source, so they were left out at once.

**Read.** `WinCrashDumpHandler.cpp`. The sound engine, `RZColorUtilities.cpp`, the decals and the color shader were fetched, but only searched for notes on licenses.

**Left out.** The crash dump: its two functions are empty, and AQUA writes crash dumps. Decals: AQUA has them. Clouds and sky: the license is not clear.

**Test.** None. No code was changed, and nothing was measured.

### 76 · Vulkanizer

[milkru/vulkanizer](https://github.com/milkru/vulkanizer/tree/a71d60aed98a79a302c612eaa558044b4aa073bf) at `a71d60aed98a79a302c612eaa558044b4aa073bf`.

**Status.** Skipped

**License.** MIT, milkru.

**Read.** `src/frame_pacing.cpp`, `src/shaders/generate_draws.comp`. `gpu_profiler.cpp`, `draw.cpp` and `hzb_downsample` were fetched, but not read in full.

**Left out.** Frame pacing: it only makes the semaphores of Vulkan, which bgfx does. Hidden objects tested against a small depth picture: AQUA leaves out hidden objects, and picks plants on the graphics card. Times of the graphics card: the Profiler shows them.

**Test.** None. No code was changed, and nothing was measured.

### 77 · Skia

[google/skia](https://github.com/google/skia/tree/26927bacbb64eeaa051923d8a912b8d9073d4d54) at `26927bacbb64eeaa051923d8a912b8d9073d4d54`.

**Status.** Copied, changed

**License.** BSD 3-Clause, (c) 2011 Google Inc. Both files name (c) 2019 Google LLC and point to this license.

**Read.** `modules/skottie/src/effects/LinearWipeEffect.cpp`, `VenetianBlindsEffect.cpp`, `RadialWipeEffect.cpp`, `src/effects/SkHighContrastFilter.cpp` with its shader and test, `modules/skottie/src/layers/shapelayer/Polystar.cpp`. `SkCubicMap.cpp`, `SkCornerPathEffect.cpp`, `SkDashPathEffect.cpp`, `SkContourMeasure.cpp`, `SkStroke.cpp` and `SkMagnifierImageFilter.cpp` were fetched and not read closely.

**Taken.** `onMakeMask` of the linear wipe and of the blinds: the black of a cutscene comes **From the left** or **In strips**. It is the same word after `fade` as the circle of Solar2D.

**Left out.** The wipe like the hand of a clock: three shapes are enough. The high contrast filter: AQUA has a setting for the contrast of a level and for players who see few colors. Curves like in CSS: the Animator has them. Dashes and strokes: AQUA draws no such lines in a game.

**Test.** `FeatureTests` `blackShapes`: the sweep covers and uncovers from the left, nothing shows at its start, and twelve strips are together as black as they should be, within 3 parts of 100. Its picture was seen for the circle and for these two in AQUA, on Direct3D 11.

**Commits.** `592724f`

### 78 · ThorVG

[thorvg/thorvg](https://github.com/thorvg/thorvg/tree/e035986caf7ea9a792f5d65ab947aaa648e50d63) at `e035986caf7ea9a792f5d65ab947aaa648e50d63`.

**Status.** Copied, changed

**License.** MIT, ThorVG project. The encoder is based on `gif.h` by Charlie Tangora, public domain, and names it. `src/modules/lottie/jerryscript` (Apache-2.0) was not touched.

**Read.** `src/modules/gif/save/tvgGifEncoder.cpp` (whole), `tvgGifEncoder.h`, `tvgGifSaver.cpp`, `src/renderer/cpu_engine/tvgSwStroke.cpp` `_borderArcTo`.

**Taken.** The whole encoder is `Runtime/src/gif.cpp` and `gif.hpp`. `Movie` uses it for a file with the name `.gif`. AQUA wrote only MP4, which many pages and chats do not play by themselves. Reached with **GIF** in Developer > Recorded play and the command `movie 3 gif`.

**Left out.** Round joins of strokes: ImGui draws the lines of the editor well enough, and a second drawing of lines is no gain. The SVG and Lottie loaders: large, and with their own renderer.

**Test.** `TestMovie.ps1`: AQUA makes a GIF of 1 s, and Windows reads 20 pictures of 640 x 360 with 5/100 s each and 244 colors in the last one. The picture was looked at. `TestFilm.ps1` still passes for MP4.

**Commits.** `e3fdf6f`

### 79 · Solar2D

[coronalabs/corona](https://github.com/coronalabs/corona/tree/46c564b5988e938018cd0df79a82c566e49858dc) at `46c564b5988e938018cd0df79a82c566e49858dc`.

**Status.** Copied, changed

**License.** MIT, (c) 2020-2021 Solar2D.

**Read.** `librtt/Display/Shader/kernel_filter_iris_gl.lua`, `kernel_filter_radialWipe_gl.lua`, `kernel_filter_linearWipe_gl.lua`. `Rtt_PhysicsJoint.cpp`, `Rtt_InputAxisDescriptor.cpp` and three more shaders were fetched and not read closely.

**Taken.** The edges of the iris shader: the black of a cutscene closes and opens **As a circle**. A word after the numbers of `fade` says it. Files without the word are as before.

**Left out.** The other wipes: those of Skia have soft edges at both ends. The width of paths, the task of the guide: AQUA draws no such paths in a game.

**Test.** `FeatureTests` `blackShapes`: the circle gets smaller all the time, is gone at the end and opens as it closed; a wrong word is refused. `TestEdits.ps1`, run `shape`: chosen with the mouse, and in the saved file. Its picture was looked at. The exported game uses the same function to draw, and was not looked at.

**Commits.** `f9b936f`

### 80 · Simple Render Engine

[mortennobel/SimpleRenderEngine](https://github.com/mortennobel/SimpleRenderEngine/tree/fb00a04cb38e2227adf4bdb17e1b38ec160632c2) at `fb00a04cb38e2227adf4bdb17e1b38ec160632c2`.

**Status.** Skipped

**License.** MIT (c) 2017 Morten Nobel-Jørgensen.

**Read.** `Mesh.cpp` (sphere, torus, cube, quad), `Inspector.cpp` (its sections), `Camera.cpp` (ray through a point of the screen). `RenderPass.cpp` and `SpriteAtlas.cpp` were fetched and not read closely.

**Taken.** Nothing.

**Left out.** AQUA has a ring, a sphere, a box and a square, rays from the mouse, and a profiler. The inspector shows draw calls and memory of the engine's own renderer.

**Test.** None. Nothing was changed.

### 81 · Lugdunum

[Lugdunum3D/Lugdunum](https://github.com/Lugdunum3D/Lugdunum/tree/f40d85998b39e639a547b1c06ced09c3a71778ed) at `f40d85998b39e639a547b1c06ced09c3a71778ed`.

**Status.** Skipped

**License.** MIT, Lugdunum3D.

**Read.** `src/lug/Graphics/Render/ShadowCascade.cpp`, the start of `src/lug/Core/Input/ActionMap.cpp`, `MemoryMarker.hpp`. The bloom, `Frustum.inl` and the forward shader were fetched, but not read.

**Left out.** Shadow maps: AQUA moves them in whole pixels, and takes the height of the casters from Donut (28). Lugdunum also keeps half a pixel free at the edge of the map. AQUA does not. It is one pixel in 1024, and no fault was seen, so nothing was changed. Files with keys for actions: AQUA has actions with keys that the player changes. Marks in memory: the debug build of Visual C++ has them.

**Test.** None. No code was changed, and nothing was measured.

### 82 · Drag[en]gine

[LordOfDragons/dragengine](https://github.com/LordOfDragons/dragengine/tree/1e03e147e0020fb8ac6f9c1746b311d199d2ecb0) at `1e03e147e0020fb8ac6f9c1746b311d199d2ecb0`.

**Status.** Copied, changed

**License.** MIT, DragonDreams GmbH. Code by others is in `extern/licenses`.

**Read.** `ceSpeechAnimation.cpp` in the conversation editor, `reCreateRigShape.cpp`, `aeWakeboard.cpp`, `projDownSizer.cpp`, `deoalSoundLevelMeter.cpp`. Second look: `debpForceField.cpp`, `debpFFVortex.cpp` and the forces in `debpParticleEmitterInstanceType.cpp`.

**Taken.** The force field that acts on particles, from `debpParticleEmitterInstanceType::ApplyForceField`: `pull`, `pull_reach` and `pull_fade` of **Particles** and of the parts of an effect, in `Runtime/src/particles.cpp`. AQUA particles could swirl and whirl, but nothing drew them to a point.

**Left out.** Mouths with a shape for each sound of a word: the best find. It needs a list of the sounds of each word, made by hand, and a face with one shape for each sound. **Lips** opens the mouth with the loudness and needs neither. This stays an idea for later. Shapes of a rig, the board that tilts for a test of feet, smaller pictures at the export and the meter for sounds: they are thin parts around the own classes of that engine. Of the force field: the one with a single direction (AQUA has wind), the change by chance, and the forces by surface, mass and speed. The vortices only count their time there.

**Test.** `FeatureTests particles`: 200 particles at rest stay without a pull. With one they come nearer, less with `pull_fade`, go away when it is below 0, and those outside of the reach stay. `TestEffects` passes. Looked at in the editor on Direct3D 11. Not looked at: a pull in a part of an effect.

**Commits.** `098da7c`

### 83 · 3dzavr

[vectozavr/3dzavr](https://github.com/vectozavr/3dzavr/tree/04cb1e438afb27c092b99262c99779fc3042e447) at `04cb1e438afb27c092b99262c99779fc3042e447`.

**Status.** Skipped

**License.** MIT, Ivan Ilin.

**Read.** `engine/animation/ShowCreation.h`, `Interpolation.h`, `Timeline.cpp`, `objects/Camera.cpp`, `components/physics/RigidObject.cpp`.

**Left out.** Collisions (GJK) and the timeline: AQUA has Jolt and cutscenes. The camera cuts triangles on the processor, which the graphics card does. `ShowCreation` draws a thing triangle by triangle: nice to see, but the order comes from the file, so it looks random for most models, and the mesh is sent again in each picture.

**Test.** None. No code was changed, and nothing was measured.

### 84 · ScrapEngine

[ScrappyCocco/ScrapEngine](https://github.com/ScrappyCocco/ScrapEngine/tree/719c7f53795bdc9225669936dae552d1a38cc5b7) at `719c7f53795bdc9225669936dae552d1a38cc5b7`.

**Status.** Skipped

**License.** MIT, Michele.

**Read.** `AudioManager.cpp`, `WavAudioBuffer.cpp`, `MultiRaycast.cpp`, `CameraFrustum.cpp`.

**Left out.** Sound: it reads only 16-bit WAV, and AQUA reads more. Rays through many things: the function stops its result at the engine that it wraps, and Jolt has this. The test of the view: AQUA has the same. Shadow maps and triggers were fetched, but not read.

**Test.** None. No code was changed, and nothing was measured.

### 85 · Era Engine

[EldarMuradau/EraEngine](https://github.com/EldarMuradau/EraEngine/tree/1feb1eb534f6a4bf614fe1e1ad9c0cdf4ae7038a) at `1feb1eb534f6a4bf614fe1e1ad9c0cdf4ae7038a`.

**Status.** Skipped

**License.** Apache License 2.0 at the root. `grass.cpp`, `audio/synth.h` and `audio/reverb.h` say "All rights reserved", so nothing may come from them. `inertial_blend_sampler` and the solver for the whole body have no notice.

**Read.** `animation/inertial_blend_sampler.h` and `.cpp`, `full_body_ik_solver.cpp` (its functions), `vehicle_controller.cpp` (its functions), `synth.h`, and a part of `grass.cpp`, only for its license and what it does.

**Left out.** A change of clips that goes on with the speed of the old one: it needs the last two poses of each character. In AQUA a pose comes only from the clips and their times, and saved games, network play and Rewind use that. The change would touch all of them. A change that is broken off does not jump in AQUA, because the old clips stay below the new one. The solver for the whole body: too large for this run, and AQUA has reaching hands, feet on the ground and ragdolls.

**Test.** None. No code was changed, and nothing was measured.

### 86 · o2 Engine

[o2-engine/o2](https://github.com/o2-engine/o2/tree/42e2f907098efed68d4a5b20adc2ffc0c43aa15b) at `42e2f907098efed68d4a5b20adc2ffc0c43aa15b`.

**Status.** Copied, changed

**License.** MIT, (c) 2020 Zenkovich Andrey.

**Read.** `Editor/Sources/o2Editor/UI/CurveEditor/CurvesEditor.cpp` (`SmoothKey`, `OnTransformFrameTransformed`), `Framework/Sources/o2/Utils/Math/Math.cpp`, `ColorGradient.cpp`. The functions of `RotateTool.cpp`, `FrameHandles.cpp` and `ColorPickerDlg.cpp` were only seen as a list.

**Taken.** `SmoothKey` and `CalculateEllipseTangent`, as **Do not stop at this key** in the list of ways of the Animator. With **Smooth** an object stops at each key. Now it can go through a key with one speed.

**Left out.** The frame that makes the time between several keys longer: an idea for later. The gradient: AQUA has no value that is a gradient.

**Test.** `FeatureTests` `flowingKeys`: the same speed before and after the key, no way back, the other ends as they were, and a key before a stand still stays one. `TestEdits.ps1`, run `flow`: the entry of the list makes two curves in the file.

**Commits.** `c8c4916`

### 87 · Little Engine Vulkan

[karnkaul/LittleEngineVk](https://github.com/karnkaul/LittleEngineVk/tree/518eab7d3f6d1be2590a698100e34e31de487ecb) at `518eab7d3f6d1be2590a698100e34e31de487ecb`.

**Status.** Copied, changed

**License.** MIT, (c) 2023 Karn Kaul and contributors.

**Read.** `scene/src/ui/input_text.cpp` (whole), the functions of `engine/src/graphics/geometry.cpp`. `node_tree.cpp`, `collision.cpp`, `particle.cpp`, `console_window.cpp` and `engine_stats.cpp` were fetched and not read closely.

**Taken.** `InputText`: `write`, `backspace`, `delete_front`, `step_front`, `step_back`, `goto_home`, `goto_end` and `paste_clipboard`, for the **Entry** of a game. Before, a player could only write at the end and take the last letter away.

**Left out.** The blinking of its cursor, and its shapes, which AQUA has.

**Test.** `FeatureTests` `linesToWrite`: each key beside letters of two and three bytes, the most letters, words that a script writes while the cursor is in them (this failed first), and the same keys as another player gets them. The older test for text without such keys is as it was, so a recording from before gives the same words. The keys in the window of an exported game (`Player/main.cpp`) were built and not pressed.

**Commits.** `890fb45`

### 88 · Crystal Engine

[neilmewada/CrystalEngine](https://github.com/neilmewada/CrystalEngine/tree/5744440c8a33d68258090d8c2cac55ad6e721ff5) at `5744440c8a33d68258090d8c2cac55ad6e721ff5`.

**Status.** Skipped

**License.** Apache-2.0.

**Read.** `NumericEditorField.cpp`, `ColorPickerTool.cpp`, `CScrollBehavior.cpp`, part of `CTextInput.cpp`. `ArrayPropertyEditor.cpp`, `AssetBrowser.cpp` and `ActorDetailsTab.cpp` were only seen as lists of functions.

**Taken.** Nothing.

**Left out.** Number fields, scrolling and text fields are tied to its own widgets, and Dear ImGui does the same in AQUA. One thing is better there: `ColorPickerTool::ParseHexInput` reads short colors, such as F80. The field for this in AQUA is inside Dear ImGui, in ThirdParty, which we do not change.

**Test.** None. Nothing was changed.

### 89 · Flameberry Engine

[flameberry/FlameberryEngine](https://github.com/flameberry/FlameberryEngine/tree/00b9563cf6b20b09d150a065b58fa0381d30b688) at `00b9563cf6b20b09d150a065b58fa0381d30b688`.

**Status.** Skipped

**License.** Apache-2.0.

**Read.** `Physics.cpp`, `ContentBrowserPanel.cpp`, `EditorCameraController.cpp`.

**Taken.** Nothing.

**Left out.** Bodies, a browser for files and a camera for the editor: AQUA has more of each.

**Test.** None: no code was added.

### 90 · Scion2D

[dwjclark11/Scion2D](https://github.com/dwjclark11/Scion2D/tree/40596918d5b2a2626cd4c1ff2812608f5c24424a) at `40596918d5b2a2626cd4c1ff2812608f5c24424a`.

**Status.** Copied, changed

**License.** MIT, (c) 2023 Dustin Clark. The file says that its functions come from Robert Penner and has his BSD license. Both texts are in `LICENSE-Scion2D.txt`.

**Read.** `SCION_UTILITIES/src/Tween.cpp`, `SCION_CORE/src/CoreUtilities/FollowCamera.cpp`, `SCION_EDITOR/src/editor/tools/RectFillTool.cpp`, `SCION_LOGGER/src/CrashLogger.cpp` (its beginning).

**Taken.** `ElasticOut`, as the way **Springs into place** between two keys. It was looked at first if AQUA has this: **Own curve** has two handles and passes the place one time at most, **Too far, then back** passes it one time, and **Bounce** stays on one side.

**Left out.** The other functions of the file: AQUA has them, or they are the same with an own curve. The box of tiles and the 2D camera: AQUA has them.

**Test.** `FeatureTests` `springyKeys`: it passes the place five times or more, at most 0.4 too far, and ends there; the word comes back from the file.

**Commits.** `5608641`

### 91 · Termina

[AmelieHeinrich/Termina](https://github.com/AmelieHeinrich/Termina/tree/c3b9efec9481fd2c76e5c5d0a477859de6279ad0) at `c3b9efec9481fd2c76e5c5d0a477859de6279ad0`.

**Status.** Skipped

**License.** MIT text (c) 2026 Amélie Heinrich.

**Read.** `WorldHierarchyPanel.cpp`, `ViewportPanel.cpp`, `CharacterController.cpp`, the functions of `UIUtils.cpp`. `InputSystem.cpp`, `ContentViewerPanel.cpp` and `LauncherApplication.cpp` were fetched and not read closely.

**Taken.** Nothing.

**Left out.** The hierarchy (copy, cut, duplicate, a parent by dragging), the gizmo and the character are in AQUA already, with more in them. The rest wraps Dear ImGui and Jolt, which AQUA uses itself.

**Test.** None. Nothing was changed.

### 92 · StarEngine

[StarEngine/engine](https://github.com/StarEngine/engine/tree/c8ede28ac6a56640f54cb94f8af9c2cb44fb6cf3) at `c8ede28ac6a56640f54cb94f8af9c2cb44fb6cf3`.

**Status.** Skipped

**License.** MIT, (c) 2013 Cédric Van De Walle, Glen De Cauwsemaecker, Pieter Vantorre and Simon Vanhauwaert.

**Read.** `SwipeGesture.cpp`, `TapGesture.cpp`, `SlideScene.cpp`, `TiledScene.cpp`, `UISlider.cpp`.

**Taken.** Nothing.

**Left out.** Swipes and taps are for telephones, and AQUA games run on Windows. Tiled maps came with 10 Urho3D.

**Test.** None: no code was added.

### 93 · IceShard Engine

[iceshard-engine/engine](https://github.com/iceshard-engine/engine/tree/7586d224a329a86ce376a1c90b6ef142e7826833) at `7586d224a329a86ce376a1c90b6ef142e7826833`.

**Status.** Copied, changed

**License.** MIT, (c) 2019-2026 Daniel Penkala. `color_details.hxx` also has functions of Björn Ottosson, MIT, (c) 2021, with the full text in the file. Both texts are in `LICENSE-IceShard.txt`.

**Read.** `color_details.hxx`, `color_data.hxx`, `colors.hxx`, `devui_colorpicker_oklch.cxx`, `i18n_resource_database.cxx`, `trait_camera.cxx`, `input_action_executor.cxx`, `asset_tilemap_oven_tmx.cxx`.

**Taken.** The way from linear light to OKLCH and back, and the fit into what a screen can show, in `Runtime/src/oklch.cpp`. The button **Mix without grey** in the Effect window puts up to 7 colors between two of them. The short way around the hue is ours: IceShard has no function that mixes two colors.

**Left out.** The conversions to and from sRGB, as the colors of an effect are linear in the shader. The color picker, Display P3 and the packed forms. Texts, actions, cameras and Tiled maps: AQUA has them.

**Test.** `FeatureTests mixedColors`: the middle of orange-yellow and blue has a strength of 0 with the plain mix, and 1 with the new one; all colors stay in range, also with glow, white and black. `TestEffects.ps1` presses the button. A picture of a game with both mixes side by side: orange to blue goes over pink and not over cream, and green to red over yellow. Yellow to red looks almost the same with both. The tests without gpu passed.

**Commits.** `fe67f94`

### 94 · Gsage

[gsage/engine](https://github.com/gsage/engine/tree/d1492700d60fb9142c83a861ae091bdd3fc3ae08) at `d1492700d60fb9142c83a861ae091bdd3fc3ae08`.

**Status.** Skipped

**License.** MIT, (c) 2014-2016 Artem Chernyshev.

**Read.** `MovementComponent.cpp`, `RecastWrapper.cpp`, `GameDataManager.cpp`, `AnimationScheduler.cpp`. Second look, in parts: `CollisionTools.cpp`, `MeshTools.cpp`, `camera.lua`.

**Taken.** Nothing.

**Left out.** Moving to a point, navigation, saves and a queue of clips: AQUA has them. The second look found rays against the triangles of Ogre models and cameras that fly or go around a target: AQUA has these too.

**Test.** None: no code was added.

### 95 · Octave

[mholtkamp/octave](https://github.com/mholtkamp/octave/tree/3a9b562e74ff4a8704cae9184cd0ecc443f07cc3) at `3a9b562e74ff4a8704cae9184cd0ecc443f07cc3`.

**Status.** Skipped

**License.** MIT, (c) 2022 Martin Holtkamp.

**Read.** `TextMesh3d.cpp`, `PaintManager.cpp` (the painting again in the second look), `Maths.cpp`, `Spline3d.cpp`, `InstancedMesh3d.cpp`, `NetworkManager.cpp`: the functions for relevance, `Utilities.cpp`.

**Taken.** Nothing.

**Left out.** Painting colors on a mesh: AQUA keeps no vertex colors. `LitVertex` has none, and the import of glTF does not read `COLOR_0`. It would need a color for each corner of each object, a place to save them, another vertex layout and a change in the shaders, while the code to copy is only a loop over the corners in a ball. Its brush for copies: AQUA has one. Sending each player only what is near: `Match` of AQUA sends its state in pieces to all, so this is a real idea, but the code belongs to messages for single nodes. Splines, copies and smooth values: AQUA has them.

**Test.** None: no code was added.

### 96 · Arcane Engine

[Ershany/Arcane-Engine](https://github.com/Ershany/Arcane-Engine/tree/f407b479233174c722e3d3d11b7efb5178ba4947) at `f407b479233174c722e3d3d11b7efb5178ba4947`.

**Status.** Skipped

**License.** MIT, Brady Jessup. SMAA in it is by others.

**Read.** `PoseAnimator.cpp`, `FilmGrain.glsl`, a part of `Water.glsl` and of `ForwardProbePass.cpp`.

**Left out.** Water with a mirror picture, foam and depth, grain, and light in rooms: AQUA has all of them. Clips: AQUA has more. The clouds, the terrain and the outline were fetched, but not read. SMAA: a third way for smooth edges, beside FXAA and Steady edges.

**Test.** None. No code was changed, and nothing was measured.

### 97 · Explosion Engine

[ExplosionEngine/Explosion](https://github.com/ExplosionEngine/Explosion/tree/23cb10847d14d8885183de4ec6481841afdaefd7) at `23cb10847d14d8885183de4ec6481841afdaefd7`.

**Status.** Design only

**License.** MIT, Explosion.

**Read.** `Engine/Source/Common/Src/Process.cpp`, `Editor/Src/Tab/LogTab.cpp`, the start of `AssetFileSystem.cpp`, and the part of `RenderGraph.cpp` that finds what a pass reads and writes.

**Taken.** An idea, no code: check the quotes around the words for another program. AQUA had the fault. In a project at the root of a drive, `D:\` took the quote with it, and the check of recorded play never ended. `launch::quoted` in `Studio/launch.hpp` repairs it, also for **Build AQUA**.

**Left out.** The log, the graph of passes and the list of files: AQUA has them.

**Test.** By hand, with a project on a drive of its own: before, the check hung and an AQUA without a window stayed. After, it gives its result. **Build AQUA** from there was not tried.

**Commits.** `ce2ff09`

### 98 · Eagle

[IceLuna/Eagle](https://github.com/IceLuna/Eagle/tree/159c91a32bd353ef12adec1d72fc48fd448e5d05) at `159c91a32bd353ef12adec1d72fc48fd448e5d05`.

**Status.** Skipped

**License.** Apache License 2.0. The sound is FMOD, which has its own license.

**Read.** `shaders/volumetric_light.comp`, `postprocessing_utils.h`, `Reverb3D.cpp`, `Notifications.cpp`, a part of `VolumetricLightTask.cpp`, the functions of `ContentBrowserPanel.cpp`.

**Left out.** Light in the air from the sun and lamps: AQUA has shafts, mist and beams of lamps. Shadows with the color of glass: AQUA has them. Echo: it only selects ready values of FMOD, and AQUA has its own echo. Tone curves and fog: AQUA has its own.

**Test.** None. No code was changed, and nothing was measured.

### 99 · GlistEngine

[GlistEngine/GlistEngine](https://github.com/GlistEngine/GlistEngine/tree/437d9c090d83548118159d22d21261ca624607d4) at `437d9c090d83548118159d22d21261ca624607d4`.

**Status.** Copied, changed

**License.** The repository has Apache License 2.0 at its root, but this file has its own notice of the MIT kind: Copyright (c) 2014 Nitra Games Ltd. That notice is in `LICENSE-GlistEngine.txt`.

**Read.** `engine/ui/gGUIBBCodeParser.cpp`.

**Taken.** `parseColor` (L410-522) and the loop of `parse` (L616-821), as `readMarks`. The drawing is new (`Runtime/host/marks.hpp`): lines break as in Dear ImGui. A text without colors goes the same way as before.

**Left out.** Bold, italic, size, pictures and links in a text: AQUA has one font, and nobody needs them yet. `rgb()`: `#` does the same.

**Test.** `FeatureTests`: marks in marks, numbers, marks that are not known or not closed, and the name of a button that a voice reads. `TestCutscene.ps1`: the words are blue in an exported game on Direct3D 11, Vulkan and OpenGL. A picture of a line of two rows in the editor was looked at. `TestInterface.ps1` and `TestSpeech.ps1` pass. Not checked by picture: a story and a button with a color. They use the same function as the cutscene. A saved level that already has the text `[color=red]` would show it as a color now.

**Commits.** `5319d03`

### 100 · ETEngine

[Illation/ETEngine](https://github.com/Illation/ETEngine/tree/8a51e77a59cdeef216d4b6c41e4b882677db9596) at `8a51e77a59cdeef216d4b6c41e4b882677db9596`.

**Status.** Copied, changed

**License.** MIT, (c) 2020 Leah Lindner.

**Read.** `Engine/source/EtRuntime/Debug/DebugConsole.cpp` (`TextCallback`), `EtGUI/Fonts/FontEffects.cpp`. `Path.cpp`, `TickManager.cpp`, `Triangulator.cpp`, `EditorToolNode.cpp` and `ToolHierachyHandle.cpp` were fetched and not read closely.

**Taken.** The history of `TextCallback`: it keeps the line that was begun, and changes the text only when the place in the list changed. In the command line of AQUA, Up and then Down lost the line, and Down alone emptied it.

**Left out.** The outline and the glow of letters: they need fonts with distances, which AQUA has not. The completion with Tab: AQUA has it.

**Test.** `TestFields.ps1`, run `begun`: a line is begun, Down, Up and Down follow, and the line still selects its object. The run was not tried with the old code.

**Commits.** `0532157`
