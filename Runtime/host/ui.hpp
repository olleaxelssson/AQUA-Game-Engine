#pragma once
// Dear ImGui in the window of window.hpp, drawn with bgfx.
#include "window.hpp"
#include <dear-imgui/imgui.h>
namespace engine::host {
void uiCreate(float size = 18); // After bgfx::init. size: of the letters.
void uiDestroy();               // Before bgfx::shutdown.
// Between them all of ImGui. Keys and letters come from window.hpp, and nextLetter is empty after it.
void uiBegin(const MouseState& mouse, uint32_t width, uint32_t height);
void uiEnd();
ImFont* uiMono(); // Letters that are all as wide.
// A picture for ImGui. blend: its alpha counts.
ImTextureID uiPicture(bgfx::TextureHandle picture, bool blend = true);
} // namespace engine::host
