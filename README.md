# AQUA Engine

**AQUA** stands for **Axelsson Quantum Unified Architecture**. This C++20 game engine includes a [reusable runtime](Runtime/README.md) and the [Studio editor](Docs/Studio.md).

AQUA Studio, Player and movie recording require Direct3D 12 and Shader Model 6. Re-export older games to package the DXIL shaders. Legacy renderer preferences are ignored. See the [shader build script](Runtime/shaders/compile.ps1) and the [13 supplied research and design documents](Docs/Research/AQUA/).

## Status and history

See [Docs/ROADMAP.md](Docs/ROADMAP.md) for the status of every engine system and [Docs/DEVELOPMENT_LOG.md](Docs/DEVELOPMENT_LOG.md) for what each session changed and verified.

## Folders

| Folder | Contents |
|---|---|
| `Runtime/` | The engine library (Engine::Runtime): `include/`, `src/`, `shaders/`, sample `assets/` and `tests/`. |
| `Studio/` | The editor and its project hub. It builds to **AQUA.exe** in this folder. Double-click it to start. |
| `Player/` | The program that Studio copies when it exports a game. See [Docs/Export.md](Docs/Export.md). |
| `GameScripts/` | Your C++ scripts for objects. Studio makes and builds them. See [Docs/Components.md](Docs/Components.md). |
| `ScriptCollector/` | 299 ready C++ scripts in categories, and those that you save. **Tools → Script collector** copies one into `GameScripts/`. |
| `Projects/Examples/` | Levels that show and test the features. See [its README](Projects/Examples/README.md). |
| `ThirdParty/` | External source trees: bgfx, bx, bimg, bgfx.cmake (with local changes), tinyrenderer, JoltPhysics, tinyobjloader. |
| `Scripts/` | Build and test scripts: BuildEngine.cmd, BuildStudio.cmd, BuildScripts.cmd, build.cmd, the editor tests `Test*.ps1` with what they share in Testing.ps1, and the demo launchers. |
| `Docs/` | Roadmap, development log and the Studio guide. |
| `build/` | Generated: compiled programs (`build/cmake/bgfx`), the engine build (`build/engine`), test captures and logs (`build/logs`). Safe to delete; the scripts recreate it, except `build/bgfx.cmake/bin/shaderc.exe` (see Docs/Studio.md). |

The games are not in this repository. They are in the folder `Engine-My-Games`, beside this one. When it is there, the build of the engine can also build its C++ games, with `Engine-My-Games/Scripts/BuildGames.cmd`. Without it, the engine and AQUA build as usual.

The `.aqua` files start the games and the editor. To open them with a double-click, start **AQUA.exe** once. See [Docs/Aqua-files.md](Docs/Aqua-files.md).

The scripts work from any folder. For example, run `Scripts\BuildStudio.cmd`, or `powershell -File Scripts\TestStudio.ps1`.

## Studio scene editor

Open **AQUA.exe**. Select an object, edit its material or collider and press Play. Import OBJ, glTF or GLB models with Import model or by dropping them on the window. Run **Scripts\BuildStudio.cmd** to rebuild. See [Studio and the engine runtime](Docs/Studio.md) for controls, imports, tests and limitations. Studio.level and Highland.scene use separate formats.

## Reusable C++ engine

Run **Scripts\BuildEngine.cmd** to build Engine::Runtime and test it independently. See [Runtime/README.md](Runtime/README.md) for the public API, CMake integration, host responsibilities and limits.

## Original demos

Open **Scripts\Cubes.aqua** to see the rotating cubes and the CPU render. Open **Scripts\Lighting.aqua** to change the material and environment on a 3D model. Press Esc to exit.

## Build and test

1. Run **Scripts\build.cmd** from a command prompt. It uses the installed Visual Studio 2026 Build Tools, CMake, Ninja and the x64 compiler. The first build copies the example assets. Keep the build folder beside the sources.
2. Run **Scripts\render.cmd** if you only want to refresh the CPU image. Restart the cubes demo to load the new image.
3. In PowerShell, run **.\Scripts\Test.ps1**. It starts both programs with Direct3D 12, checks frame size and color variation, and looks for the CPU image background in the combined frame. It needs a Windows graphics session.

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
| [Dear ImGui](https://github.com/ocornut/imgui) | b8287e7 (docking), in place of the one of bgfx | The interface of AQUA and of games |
| [MikkTSpace](http://www.mikktspace.com) | as in Flax 9967750 | Tangents for normal maps |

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
