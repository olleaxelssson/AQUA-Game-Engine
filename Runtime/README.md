# AQUA Engine runtime

`Engine::Runtime` is the C++20 library for [AQUA Engine](../README.md) (Axelsson Quantum Unified Architecture).

Run **Scripts\BuildEngine.cmd** in D:\Github\Engine. It builds the C++20 static library in build/engine/Runtime and runs CTest. This build uses the local bgfx, bx and bimg trees. It does not build Highland or the bgfx examples. The Windows GPU tests require a graphics session. See [Studio and the engine runtime](../Docs/Studio.md) for materials, lights, asset jobs, scene files, the editor and Jolt physics.

## Link another CMake project

```cmake
cmake_minimum_required(VERSION 3.21)
project(Client LANGUAGES C CXX)
add_subdirectory("D:/Github/Engine" engine EXCLUDE_FROM_ALL)
add_executable(Client main.cpp)
target_link_libraries(Client PRIVATE Engine::Runtime)
```

Add bgfx and bx to the client's private link targets if its own source includes those headers. Use **tests/gpu.cpp** as a complete Windows host example. The public headers in include/engine use standard C++ types.

## Run a simulation without a graphics device

```cpp
#include <engine/runtime.hpp>
#include <engine/simulation.hpp>
int main() {
    engine::Scene scene;
    auto object = scene.create();
    engine::FixedClock<60> clock;
    for (int frame = 0; frame < 120; ++frame) {
        clock.advance(1.0 / 120, [&] { scene.get(object).local.position.y += 1; });
    }
    return scene.world(object).m[13] == 60 ? 0 : 1;
}
```

The clock accepts elapsed seconds. It caps each advance at 250 ms and exposes the remaining fraction through alpha(). CellWindow<Cell,Size,Behind,Ahead> creates cells by signed integer index. It keeps overlapping cells and destroys departed cells synchronously. Supply a cell constructor that accepts an index. The host owns persistence and background loading.

## Render a frame

1. Initialize bgfx in the host. Construct engine::Renderer with the path to bgfx/examples/runtime/shaders or a deployed copy. Supply vs_instancing.bin and fs_instancing.bin in dxbc for Direct3D 11, spirv for Vulkan or glsl for OpenGL.
2. Create a Scene and entities. Set each visible object's surface to an engine::Surface. Use rotation angles in radians and camera field of view in degrees. The default camera looks along positive Z.
3. Call scene.enqueue(renderer). For temporary objects, call renderer.enqueue(surface, matrix) directly. Pass a model matrix with translation at indices 12 through 14.
4. Call renderer.submit(width, height, camera). Reserve four consecutive bgfx view IDs starting at firstView. The first view clears color and depth. The remaining layers share depth. Set the framebuffer for all four views if rendering offscreen.
5. Inspect the returned Stats. The renderer tests each mesh bounding box against the six clip planes and batches visible instances by layer and mesh. If transient instance space runs out, dropped counts the omitted instances. Submit consumes the queue. Call bgfx::frame() from the host.
6. Destroy the renderer before bgfx::shutdown(). Recreate it after a backend switch. Upload custom geometry again.

## Ownership and limitations

- An entity belongs to its scene. Keep the handle. Erasing an entity invalidates the handle and makes its children roots with their local transforms unchanged. Reparenting rejects cycles. Hidden ancestors hide their descendants.
- Mesh IDs belong to one renderer. Upload non-indexed triangle lists with position and packed ABGR color. Built-in meshes stay resident. Release a custom mesh only after its last submission and after detaching it from scene surfaces.
- Renderer uses opaque vertex colors and instance tints. Lighting adds the glTF PBR path with texture maps. Level stores Studio scenes. The host owns window creation, input and device lifetime.
- Highland uses the render queue, clock and cell window. Studio/highland/render.h converts road coordinates to model matrices. Engine-My-Games/Highland/Highland.cmake connects that client to `Engine::Host`, the window and Dear ImGui. The independent GPU tests use the scene hierarchy and custom mesh API.

