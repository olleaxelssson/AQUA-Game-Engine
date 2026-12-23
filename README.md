# AQUA Engine

**AQUA** stands for **Axelsson Quantum Unified Architecture**. This C++20 game engine includes a [reusable runtime](Runtime/README.md) and the [Studio editor](Docs/Studio.md).

## Status and history

See [Docs/ROADMAP.md](Docs/ROADMAP.md) for the status of every engine system and [Docs/DEVELOPMENT_LOG.md](Docs/DEVELOPMENT_LOG.md) for what each session changed and verified.

## Folders

| Folder | Contents |
|---|---|
| `Runtime/` | The engine library (Engine::Runtime): `include/`, `src/`, `shaders/`, sample `assets/` and `tests/`. |
| `Studio/` | The editor and its project hub. It builds to **AQUA.exe** in this folder. Double-click it to start. |
| `Player/` | The program that Studio copies when it exports a game. See [Docs/Export.md](Docs/Export.md). |
| `GameScripts/` | Your C++ scripts for objects. Studio makes and builds them. See [Docs/Components.md](Docs/Components.md). |
| `Highland/` | The driving test client. Start it with **Highland.aqua**. |
| `Slipline/` | The time-attack racer. Start it with **Slipline.aqua**. See [Docs/Slipline.md](Docs/Slipline.md). |
| `Emberline/` | The story adventure, opening section. Start it with **Emberline.aqua**. See [Docs/Emberline.md](Docs/Emberline.md). |
| `Projects/Canopy/` | [Forest benchmark](Projects/Canopy/README.md). Open `Canopy.aqua` to run a timed stress test and save CSV logs. |
| `Firstlight/` | The incremental game. Start it with **Firstlight.aqua**. See [Docs/Firstlight.md](Docs/Firstlight.md). |
| `ThirdParty/` | External source trees: bgfx, bx, bimg, bgfx.cmake (with local changes), tinyrenderer, JoltPhysics, tinyobjloader. |
| `Scripts/` | Build and test scripts: BuildEngine.cmd, BuildStudio.cmd, BuildScripts.cmd, BuildWorld.cmd, build.cmd, TestStudio.ps1, TestRecovery.ps1, TestTabs.ps1, TestAssets.ps1, TestCharacter.ps1, TestLevels.ps1, TestRegions.ps1, TestWeather.ps1, TestParents.ps1, TestCreate.ps1, TestFeatures.ps1, TestLaunch.ps1, TestDeveloper.ps1, TestWorld.ps1, TestSlipline.ps1, TestEmberline.ps1, Test.ps1, TestSwitch.ps1, and the demo launchers. |
| `Docs/` | Roadmap, development log and the Studio guide. |
| `build/` | Generated: compiled programs (`build/cmake/bgfx`), the engine build (`build/engine`), test captures and logs (`build/logs`). Safe to delete; the scripts recreate it, except `build/bgfx.cmake/bin/shaderc.exe` (see Docs/Studio.md). |

The `.aqua` files start the games and the editor. To open them with a double-click, start **AQUA.exe** once. See [Docs/Aqua-files.md](Docs/Aqua-files.md).

The scripts work from any folder. For example, run `Scripts\BuildStudio.cmd`, or `powershell -File Scripts\TestStudio.ps1`.

## Studio scene editor

Open **AQUA.exe**. Select an object, edit its material or collider and press Play. Import OBJ, glTF or GLB models with Import model or by dropping them on the window. Run **Scripts\BuildStudio.cmd** to rebuild. See [Studio and the engine runtime](Docs/Studio.md) for controls, imports, tests and limitations. Studio.level and Highland.scene use separate formats.

## Reusable C++ engine

Run **Scripts\BuildEngine.cmd** to build Engine::Runtime and test it independently. See [Runtime/README.md](Runtime/README.md) for the public API, CMake integration, host responsibilities and limits. Use **Scripts\BuildWorld.cmd** for the Highland client.

## Highland 02 driving sandbox

Open **Highland.aqua**. For a direct start on another renderer, run `AQUA.exe Highland.aqua --vk` or `--gl` from a command prompt. Use **Scripts\BuildWorld.cmd** to rebuild this program and its checks. The full **Scripts\build.cmd** also builds the original demos.

- Use W and S for forward and reverse. Use A and D to steer. Hold Space to brake. F7 toggles VSync. Esc exits.
- Driving assist is on at startup for a new scene. Hold W to follow bends and keep a time gap to traffic. Steer with A or D to change the lateral target. Release the key to hold the new offset. Clear Driving assist for manual steering and throttle. Changing assist starts a new recording.
- Open Driving data to see the steering angle, lateral acceleration, longitudinal acceleration, impacts and surface. The two lanes have opposing traffic. Drivers slow for bends and follow the car ahead. They stay in their lanes. Back away or reset after a head-on stop.
- Open Scene editor. Select Car paint, Pines or Asphalt. Click the color square. Change daylight, forest density or contact shadows. Save writes Highland.scene in this folder. Load restores position, settings and traffic with the player car at rest. Older HIGHLAND1 files load with a new traffic population. Saving writes HIGHLAND2 with the assist setting and traffic positions and speeds. Reset returns the car to the start and keeps the edits.
- Open Rendering to see draw and instance counts. Click a renderer to save and reopen the scene in a new window. This replaces the previous save. A restart clears the in-memory replay.
- Replay starts from the beginning of the current recording and pauses at its end. Recording starts on movement. A new recording starts every 120 seconds of simulation. Replay uses current scene colors and lighting.
- Run **.\Scripts\TestWorld.ps1** from PowerShell. It creates a separate scene under build/world-checks, runs simulation checks and saves six captures. Test.ps1 and TestSwitch.ps1 cover the older demos.

### How the systems connect

| Research reference | Local implementation |
|---|---|
| Unreal and RAGE | Highland/world.h keeps eight 48 m highway sections in memory. Crossing a boundary creates the next sections and drops distant ones. The car stays independent of section lifetime. |
| Unity | Transform, motor and material data are separate. All instances share four GPU mesh buffers and a shader program. |
| DECIMA and CRYENGINE | Highland/scene.h generates trees from stable cell seeds. A density threshold keeps placements stable as the slider changes. Cabin lots exclude trees. Distant trees use one mesh instance instead of three. |
| Frostbite | Highland/render.h batches by mesh and orders background, landscape, optional shadows and detail before ImGui. Empty shadow work is skipped. |
| Source | Highland/world.h records commands at 120 Hz and replays them from a vehicle snapshot. The simulation rate is independent of drawing. |
| RAGE | Shoulder drag, braking and lateral guardrail limits use the same fixed tick. The gantry at 96 m provides a visible crossing reference. |

Highland/driving.h defines the curved road, a 120 Hz bicycle model and 12 simulated drivers. The station coordinate measures progress along the world Z axis. Road slope and curvature convert vehicle speed into station changes. The renderer uses the same centerline and normal for the chase camera, road strips, cars, trees and rails.

The 1,480 kg car uses an axle-level tire model with limited combined grip, longitudinal load transfer, drag, rolling resistance and speed-sensitive steering. At low speed and in reverse it uses rolling steering geometry. Contact resolution approximates bodies in road coordinates. The handling is uncalibrated. There is no independent wheel suspension, damage or tire temperature model. Traffic recycles beyond the visible area and cannot overtake. Sections generate synchronously out to 100 km in each direction. The scene uses flat shading and geometric contact shadows. The pass order is fixed. It does not implement a general render graph, disk streaming, a full rigid-body simulator, multiplayer or proprietary engine code. Highland/Highland.cmake defines the client targets. The end of ThirdParty/bgfx.cmake/cmake/bgfx/examples.cmake includes that file, Studio/Studio.cmake, Slipline/Slipline.cmake, Emberline/Emberline.cmake and Firstlight/Firstlight.cmake. Preserve these local changes on updates.

## Original demos

Open **Scripts\Cubes.aqua** to see the rotating cubes and the CPU render. Open **Scripts\Lighting.aqua** to change the material and environment on a 3D model. Press Esc to exit.

## Build and test

1. Run **Scripts\build.cmd** from a command prompt. It uses the installed Visual Studio 2026 Build Tools, CMake, Ninja and the x64 compiler. The first build copies the example assets. Keep the build folder beside the sources.
2. Run **Scripts\render.cmd** if you only want to refresh the CPU image. Restart the cubes demo to load the new image.
3. In PowerShell, run **.\Scripts\Test.ps1**. It starts both programs with Direct3D 11, checks frame size and color variation, and looks for the CPU image background in the combined frame. It needs a Windows graphics session.

Validated on 2026-12-21 at 1280 × 720 on NVIDIA hardware. Other backends and Debug builds are untested. The shaders are precompiled. After a change to a shader in Runtime/shaders, run **Runtime\shaders\compile.ps1**. It uses the included `build/bgfx.cmake/bin/shaderc.exe`.

## Source and integration

The library sources are part of this repository. JoltPhysics is without its samples, tests, viewer, assets and documents, because the engine does not build them. Keep the local changes when updating. The CMake wrapper pins the three sibling libraries. The original license files are in the library folders.

| Repository | Revision | Function |
|---|---|---|
| [bgfx](https://github.com/bkaradzic/bgfx) | 991098b5e9bd | GPU renderer and examples |
| [bx](https://github.com/bkaradzic/bx) | 48c6256c69b6 | Platform utilities and math |
| [bimg](https://github.com/bkaradzic/bimg) | 8ac8ecf85671 | Image decoding |
| [bgfx.cmake](https://github.com/bkaradzic/bgfx.cmake) | bde764cb5c70 | Build targets |
| [TinyRenderer](https://github.com/ssloy/tinyrenderer) | 97eb7a480e76 | CPU triangle rasterizer |

TinyRenderer reads three OBJ meshes and their maps. It writes an 800 × 800 framebuffer.tga in build/cmake/bgfx. The modified bgfx/examples/01-cubes/cubes.cpp loads that file through bimg and displays it as a texture in an ImGui panel. The CPU image is static. The GPU scene updates every frame. This file interface keeps the two renderers independent of each other's window, camera and depth buffer. The lighting example uses bgfx alone.

The other local change is in ThirdParty/bgfx.cmake/cmake/bgfx/examples.cmake. It skips shader generation when the shader tools are off. Without this guard, CMake calls an unavailable _bgfx_shaderc_parse helper.

The Boggie model by Bojana Nedeljković has a separate educational permission note in tinyrenderer/obj/boggie/readme.txt. Replace it with your own assets before distribution unless you have permission.

## GitHub selection notes

The selection prioritized local Windows builds, source availability, a visible result and complementary roles. Only the selected projects were built.

- [bgfx](https://github.com/bkaradzic/bgfx) exposes draw submission and resource control. Its working examples include lighting, meshes and a UI. You supply higher-level scene and game logic.
- [TinyRenderer](https://github.com/ssloy/tinyrenderer) exposes the rasterization and shading calculations in C++. Its image output provides a simple integration point.
- [Filament](https://github.com/google/filament) is a strong choice for physically based materials. Adding it here would require another material and rendering pipeline.
- [OGRE-Next](https://github.com/OGRECave/ogre-next) adds scene management. Consider it if a scene graph is the main requirement.
- [Diligent Engine](https://github.com/DiligentGraphics/DiligentEngine) also abstracts graphics APIs. It overlaps with the role of bgfx in this build.
- [Wicked Engine](https://github.com/turanszkij/WickedEngine) includes an editor and broader engine systems. Consider it if you want an editor-driven workflow.

Both demos start with VSync off. Press F7 to toggle it. The local changes are in bgfx/examples/01-cubes/cubes.cpp and bgfx/examples/18-ibl/ibl.cpp. For measured FPS in screenshot mode, add --fixed-fps 0. Otherwise screenshot mode displays a simulated 60 FPS.

2026-12-21 — Windows renderer and GPU changes now restart the demo in a fresh process and window. Settings reset. Changes are in bgfx/examples/common/entry/entry.cpp and entry_windows.cpp. TestSwitch.ps1 exercised D3D11 to Vulkan and OpenGL in both demos. All four frames showed the requested renderer. Test.ps1 passed. The original freeze did not reproduce in automated testing. Manual menu behavior still needs confirmation.
