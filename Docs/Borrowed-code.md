# Code from other projects

Asked by Olle on 2026-12-26: bring the most valuable parts of six repositories into AQUA, with the licences checked first. This page has the plan, the licences and, for each part, where it is. The texts of the licences go with every exported game (`Licenses.txt`).

AQUA has no licence file of its own. So code that comes in must not put conditions on the whole engine or on the games: MIT, zlib, BSD, Apache 2.0 fit. GPL and licences with fees do not.

## The licences

| Repository | Read at | Licence | Copy? |
| --- | --- | --- | --- |
| [Dear ImGui](https://github.com/ocornut/imgui) | 34e18a4 (master), b8287e7 (docking) | MIT, Omar Cornut | Yes, with the notice |
| [Lumix](https://github.com/nem0/LumixEngine) | b449003 | MIT, Mikulas Florek | Yes, with the notice |
| [Overload](https://github.com/Overload-Technologies/Overload) | 26efaa5 | MIT, Overload Tech. | Yes, with the notice |
| [Flax](https://github.com/FlaxEngine/FlaxEngine) | 9967750 | Flax Engine EULA | **No** |
| [Spartan](https://github.com/PanosK92/SpartanEngine) | ece217b | Spartan Engine License 2.0: a fee above an income, and a written agreement for code inside an engine for others (3.3) | **No** |
| [xray-16](https://github.com/OpenXRay/xray-16) | 2a8e514 | MIT only for the changes of OpenXRay. The code of GSC Game World under them has no free licence, and the two are mixed in the files | **No** |

Parts by others inside Flax and Spartan have their own licences: MikkTSpace (zlib), AMD CAS (MIT) and CORTAO (MIT) may be copied.

## The plan

| Part | What AQUA lacks now | From | Why this one |
| --- | --- | --- | --- |
| Dear ImGui, newest docking version | Faults that 1.93.1 and 1.93.2 repair: numbers that jump to the wrong end while dragged, a table and tab fault, and corners that the MSVC optimizer draws wrong | Dear ImGui | AQUA uses it already |
| Exact tangents | AQUA computes nearly the tangents of Blender, Substance and others. Normal maps baked there show faint seams | MikkTSpace, the standard | Lumix and Overload use their own or Assimp |
| Sharpness | "Steady edges" and a smaller drawn size make the picture soft. Nothing makes it sharp again | AMD FidelityFX CAS | Lumix and Overload have none |
| Clips by direction | A state mixes clips by speed only. A character that walks sideways or back plays the clip for ahead | Lumix, `animation/nodes.cpp` and `editor_nodes.cpp` | Overload has no blending of this kind |
| Call stack in the crash report | One address, no names | Lumix, `core/win/debug.cpp` | Overload has none |
| Outline of what is selected | Only a box around it, and only with Bounds on | Lumix, `selection_outline.hlsl` | Overload draws wide lines, which Direct3D does not have |

## Where it is

| Part | Files | Changed |
| --- | --- | --- |
| Dear ImGui 1.93.2 WIP (19313), before 1.93.1 WIP (19302) | `ThirdParty/bgfx/3rdparty/dear-imgui` | Nothing. The files of bgfx beside it (`imconfig.h`, `imgui_user.*`, `widgets`) stay |
| MikkTSpace | `ThirdParty/MikkTSpace`, used by `computeTangents` in `Runtime/src/assets.cpp` | Nothing in the library |
| Sharpness | `Runtime/shaders/fs_sharp.sc` | Rewritten for shaderc from `CasFilter` without scaling, with the exact division and root |
| Clips by direction | `Around` in `Runtime/src/states.cpp`, `Stater` in `Runtime/src/component.cpp` | Triangles between the clips as in Lumix. Own: places outside, the pace of the feet, the file format (`go`) |
| Call stack | `writeCalls` in `Runtime/src/log.cpp` | Loads `dbghelp.dll` before the fault, and writes the place in the module where there are no names |
| Outline | `Runtime/shaders/fs_outline.sc`, `fs_marked.sc`, `Lighting::mark` | Own corners, so that a slope has no gaps. |

Older pieces that had no licence text in exported games have it now (`ThirdParty/ShaderParts`): the fit of ACES by Stephen Hill, the Catmull-Rom filter by Matt Pettineo, and the hash by Dave Hoskins.

## What was read of the restricted ones

For this page: only licence files, lists of files, and the separately licensed parts. No code of Flax, Spartan or X-Ray came in.

Before it, on the same day (log entry 149), single files of the three were read, and AQUA got own versions of those ideas: marks and reset in the Inspector and V for corners (Flax `CustomEditor.cs`, `PropertyNameLabel.cs`, `TransformGizmoBase.cs`), suggestions in the command line (X-Ray `XR_IOConsole.cpp`), and the trail in the crash report and contact shadows (Spartan `breadcrumbs.h`, `bend_sss.hlsl`). They are not copies, but they were not written without knowledge of the source. Before AQUA is sold, decide if these should be written anew by someone who did not read it.

## Left out

- **Overload:** the outline was its best candidate. Its bloom, FXAA, exposure, hub, console and skinning do what AQUA does already.
- **CORTAO:** better corners than AQUA's shade, but a set of its own passes and tables. AQUA's shade shares its pass with the contact shadows, so it would be a second system.
- **Lumix:** its navigation (Recast), terrain, particles, scripts (Evox) and node textures. AQUA has its own of the first three, uses C++ only, and node textures are large work of their own.
- **Flax, Spartan, xray-16:** all of their own code.

<!-- engines -->
## From the 100 engines

Asked by Olle on 2026-12-27. What was read of each engine, and what was left out, is in [Engine-100-review.md](Engine-100-review.md). The licenses are in `ThirdParty/Engines` and go with every exported game.

| Engine | Original | In AQUA | Kept | Changed |
| --- | --- | --- | --- | --- |
| 2 Crown `df909afc81`, MIT | [`src/device/delta_time_filter.cpp` L45-121](https://github.com/crownengine/crown/blob/df909afc81c249c380ae4846f44c82aca140590c/src/device/delta_time_filter.cpp#L45-L121) | `FrameFilter` in `Runtime/include/engine/simulation.hpp` | 12 frames, without the two shortest and the two longest, a tenth of the way to the new mean, and the debt that is paid back over some frames | Seconds as double. The debt is on (8 frames, from 10 ms), because sound and other players keep the real time. A frame is never shorter than 0 |
| 3 rbfx `90357695bb`, MIT | [`Source/Urho3D/Particles/Nodes/CurlNoise3DInstance.cpp` L34-55](https://github.com/rbfx/rbfx/blob/90357695bb54a56933b7fee388398103e18e666d/Source/Urho3D/Particles/Nodes/CurlNoise3DInstance.cpp#L34-L55) and [`Source/Urho3D/Math/PerlinNoise.cpp` L21-88](https://github.com/rbfx/rbfx/blob/90357695bb54a56933b7fee388398103e18e666d/Source/Urho3D/Math/PerlinNoise.cpp#L21-L88) | `perlin` and `whirl` in `Runtime/src/particles.cpp` | The noise, its 12 directions, the curl from differences of 0.01, and the time as a shift of z | One fixed table for the noise, so that the same seed gives the same picture. The size of a whirl and its speed are fields |
| 5 Wicked Engine `f6e2196bf7`, MIT | [`wiScene.cpp`](https://github.com/turanszkij/WickedEngine/blob/f6e2196bf7c28adfbc812c62cede17a019c0125b/WickedEngine/wiScene.cpp#L10125-L10260), `UpdateSpringsTopDownRecursive`, and [`wiPrimitive.cpp`](https://github.com/turanszkij/WickedEngine/blob/f6e2196bf7c28adfbc812c62cede17a019c0125b/WickedEngine/wiPrimitive.cpp#L395-L415), `Sphere::intersects` | `Runtime/src/ragdoll.cpp`, `SpringBone::update` | The limit of the angle, the push out of a capsule, and the length of the bone after each push | Capsules from the skin, not from components. A tail that is inside the body at rest keeps its place |
| 5 Wicked Engine `f6e2196bf7`, MIT | [`fogHF.hlsli`](https://github.com/turanszkij/WickedEngine/blob/f6e2196bf7c28adfbc812c62cede17a019c0125b/WickedEngine/shaders/fogHF.hlsli#L18-L50), `GetFogAmount` | `fogAt` in `Runtime/shaders/fog.sh`, `PostSettings::fogStart` | The fog grows from its start to twice as far | 0 is no start. The rest of the fog is that of AQUA |
| 7 Lumix `b4490031ca`, MIT | [`composite_texture.cpp`](https://github.com/nem0/LumixEngine/blob/b4490031ca9b5e39463a2d86599fec187c60eaff/src/renderer/editor/composite_texture.cpp#L2039-L2090), `WarpNode::generateInternal` | `Runtime/src/make.cpp`, `textures::make` | Each pixel comes from beside it, by the slope of a pattern | The pattern is AQUA's own noise that fits at the seams. Four pixels for each value, also for the height, so the normals are right |
| 9 Panda3D `f6514c6c1d`, BSD 3-Clause | [`panda/src/movies/wavAudioCursor.cxx` L20-88](https://github.com/panda3d/panda3d/blob/f6514c6c1d74ed12f1bd7549ae35498263a94aaf/panda/src/movies/wavAudioCursor.cxx#L20-L88) and [`panda/src/movies/wavAudioCursor.cxx` L430-450](https://github.com/panda3d/panda3d/blob/f6514c6c1d74ed12f1bd7549ae35498263a94aaf/panda/src/movies/wavAudioCursor.cxx#L430-L450) | `muLaw` and `aLaw` in `Runtime/src/audio.cpp` | Both tables | The bytes become PCM with 16 bits, and the rest of `loadSound` goes on as before |
| 10 Urho3D `e0ce107356`, MIT | [`Source/Urho3D/Urho2D/TmxFile2D.cpp` L76-196](https://github.com/urho3d/Urho3D/blob/e0ce107356b255bf2e24d94a41d00b512b9ce633/Source/Urho3D/Urho2D/TmxFile2D.cpp#L76-L196), [`Source/Urho3D/Urho2D/TmxFile2D.cpp` L228-303](https://github.com/urho3d/Urho3D/blob/e0ce107356b255bf2e24d94a41d00b512b9ce633/Source/Urho3D/Urho2D/TmxFile2D.cpp#L228-L303) and [`Source/Urho3D/Urho2D/TmxFile2D.cpp` L599-660](https://github.com/urho3d/Urho3D/blob/e0ce107356b255bf2e24d94a41d00b512b9ce633/Source/Urho3D/Urho2D/TmxFile2D.cpp#L599-L660) | `cellsOf`, `sheetOf` and `importTiled` in `Runtime/src/tiled.cpp` | The three kinds of cells, the lowest byte first, the bits for mirrored tiles, tile sets in files of their own, and where objects have their place | Makes objects of AQUA. Also reads zlib. Checks the count of the cells and all sizes, and says what did not come along. The XML reader is ours |
| 16 Cocos2d-x `7a5282a301`, MIT | [`cocos/2d/CCAutoPolygon.cpp` L238-427](https://github.com/cocos2d/cocos2d-x/blob/7a5282a301a13e467bdcc3466d3cd3883862aadf/cocos/2d/CCAutoPolygon.cpp#L238-L427) and [`cocos/2d/CCAutoPolygon.cpp` L429-485](https://github.com/cocos2d/cocos2d-x/blob/7a5282a301a13e467bdcc3466d3cd3883862aadf/cocos/2d/CCAutoPolygon.cpp#L429-L485) | `around` and `simplify` in `Runtime/src/flat.cpp` | The 16 cases for four pixels, the memory for two pixels that touch by a corner, and the split at the farthest point | The distance is to the piece between two points and not to the endless line. All parts of a picture, and not only the first. Half clear counts as clear |
| 17 Axmol `bed2d3554b`, MIT | [`axmol/2d/Sprite.cpp` L491-697](https://github.com/axmolengine/axmol/blob/bed2d3554b3f74a2d77bda00aad9902c14529bb7/axmol/2d/Sprite.cpp#L491-L697) | `framed` in `Runtime/src/interface.cpp` | How the picture and the box are cut in nine, and that a box that is too small gives each side a half | One border for all sides, in pixels of the picture. No turned or mirrored pictures. The rows go down |
| 34 Hyperion `7ca241e2a4`, MIT | [`Source/Engine/Scene/WorldGrid/Terrain/Generation/TerrainNoise.cpp` L30-122](https://github.com/HyperionGameTech/HyperionEngine/blob/7ca241e2a46b5eb2da38a5992235c36f85baf323/Source/Engine/Scene/WorldGrid/Terrain/Generation/TerrainNoise.cpp#L30-L122), [`Source/Engine/Scene/WorldGrid/Terrain/Generation/TerrainNoise.hpp` L18-41](https://github.com/HyperionGameTech/HyperionEngine/blob/7ca241e2a46b5eb2da38a5992235c36f85baf323/Source/Engine/Scene/WorldGrid/Terrain/Generation/TerrainNoise.hpp#L18-L41) and [`Source/Engine/Scene/WorldGrid/Terrain/Generation/TerrainGenerator.cpp` L658-705](https://github.com/HyperionGameTech/HyperionEngine/blob/7ca241e2a46b5eb2da38a5992235c36f85baf323/Source/Engine/Scene/WorldGrid/Terrain/Generation/TerrainGenerator.cpp#L658-L705) | `Terrain::mountains` and its helpers in `Runtime/src/terrain.cpp` | The hash, simplex noise, both sums, the shift of the place, the mask of the regions, the constants of the seeds | All sizes follow one width, and all heights one height. Octaves that are finer than the cells are left out |
| 42 FlexEngine `03aab46224`, MIT | [`SoundRecipes.cpp`](https://github.com/ajweeks/FlexEngine/blob/03aab462249bd2332673021e07f5809e9a3639ba/FlexEngine/src/Audio/SoundRecipes.cpp) and [`SoundSynth.cpp`](https://github.com/ajweeks/FlexEngine/blob/03aab462249bd2332673021e07f5809e9a3639ba/FlexEngine/src/Audio/SoundSynth.cpp) with their headers | `Runtime/src/nature.cpp`, used by the Sound maker (`Studio/maker.inl`) | All recipes, noise, filters, envelopes, loops | One file, `std` for `glm`, no build stamps, statistics and WAV writer. Own: the list of names |
| 53 olcPixelGameEngine `257469ce0e`, OLC-3 | [`olcUTIL_Camera2D.h`](https://github.com/OneLoneCoder/olcPixelGameEngine/blob/257469ce0ed7342034f865c7eec6cea0c87aea75/utilities/olcUTIL_Camera2D.h#L186-L245), `Update` | `Runtime/src/flat.cpp`, `Camera2D::target` | The three ways: a box, fixed screens, sliding screens | Rounded down below 0, screens from the edges of the level, the smooth step of AQUA for the slide |
| 61 Radium `90a82818d2`, Apache-2.0 | [`CatmullClarkSubdivider.cpp`](https://github.com/STORM-IRIT/Radium-Engine/blob/90a82818d28318a900666dea5995986d1544941f/src/Core/Geometry/CatmullClarkSubdivider.cpp#L49-L437), `subdivide`, `compute_midpoint`, `update_vertex`, `split_face` | `Runtime/src/handshape.cpp`, `HandShape::subdivide` | The masks for faces, edges, corners and rims, and one face for each corner | Faces with corners for half edges, no OpenMP, no list of operations, no triangles at the end |
| 64 Doriax `ef9be7ac64`, MIT | [`editor/util/TerrainErosion.cpp` L198-242](https://github.com/doriaxengine/doriax/blob/ef9be7ac64d448f3476195cddecebadaf7e4ecb2/editor/util/TerrainErosion.cpp#L198-L242), and `add` of `HeightField` L42-51 | `Terrain::slump` in `Runtime/src/terrain.cpp` | The excess of each side, the half that moves, the copy that is read, `landed` | Heights in meters and not 0 to 1, an angle, many passes with an early end, the whole field and not the stamp of a brush |
| 68 pbrt-v4 `b606ad9939`, Apache-2.0 | [`aggregates.cpp`](https://github.com/mmp/pbrt-v4/blob/b606ad9939ba076952c99e3a1a3e0a5d10f37fd9/src/pbrt/cpu/aggregates.cpp#L192-L387), `BVHAggregate::buildRecursive` (SAH), and [`Intersect`](https://github.com/mmp/pbrt-v4/blob/b606ad9939ba076952c99e3a1a3e0a5d10f37fd9/src/pbrt/cpu/aggregates.cpp#L529-L579) | `Runtime/src/bounce.cpp`, `Scenery::split`, `Scenery::cast` | 12 buckets, a forward and a backward scan for the costs, the cost of a leaf, near child first | The triangles are sorted in place, one thread, halves when a split fails or the tree gets deep |
| 71 Cycles `7c48cb71e9`, Apache-2.0 | [`math_util.h`](https://github.com/blender/cycles/blob/7c48cb71e997a022595910549ab6c5a8bb6c0e8d/src/kernel/svm/math_util.h#L218-L251), `svm_math_blackbody_color_rec709`, and `blackbody_table_r`, `_g`, `_b` of [`tables.h`](https://github.com/blender/cycles/blob/7c48cb71e997a022595910549ab6c5a8bb6c0e8d/src/kernel/tables.h) | `Runtime/src/shading.cpp`, `blackbody`, `warmth` | The tables, the borders and the formula, all as they were | Types only. `warmth` scales the color so that its brightest part is 1 |
| 73 LuxCoreRender `e4d5ba5d79`, Apache-2.0 | [`filmconvtest.cpp`](https://github.com/luxcorerender/LuxCore/blob/e4d5ba5d7943b5b9d2a71bc2e0aeb9ab256456bb/src/slg/film/convtest/filmconvtest.cpp#L92-L156), `FilmConvTest::Test` | `Runtime/src/bounce.cpp`, `lightRoom` | The largest change since the pass before, against a threshold | Points in place of pixels. The threshold is 1/256 of the brightest point. At most 12 passes |
| 78 ThorVG `e035986caf`, MIT, on public domain code by Charlie Tangora | [`src/modules/gif/save/tvgGifEncoder.cpp`](https://github.com/thorvg/thorvg/blob/e035986caf7ea9a792f5d65ab947aaa648e50d63/src/modules/gif/save/tvgGifEncoder.cpp) and `.h`, whole files | `Runtime/src/gif.cpp`, `gif.hpp`, used by `Movie` in `Runtime/src/movie.cpp` | Everything: the boxes of colors, the search tree, only changed pixels, LZW | No headers of ThorVG, a wide file name, failed writes are reported |
<!-- /engines -->
