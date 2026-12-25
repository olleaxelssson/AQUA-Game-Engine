#pragma once
#include <algorithm>
#include <bgfx/bgfx.h>
#include <iterator>
#include <utility>
namespace engine {
// The graphics APIs that a player can choose, by the number that a settings file keeps. A new one starts the next time.
inline constexpr std::pair<const char*, bgfx::RendererType::Enum> graphicsApis[]{
    {"Direct3D 11", bgfx::RendererType::Direct3D11}, {"Vulkan", bgfx::RendererType::Vulkan}, {"OpenGL", bgfx::RendererType::OpenGL}, {"Direct3D 12", bgfx::RendererType::Direct3D12}};
inline int knownApi(int index) { return index >= 0 && index < int(std::size(graphicsApis)) ? index : 0; }
}
