// What the tests that draw share: a hidden window with a graphics API, a picture to draw in and to read, and painted images.
#pragma once
#include "check.hpp"
#include <bgfx/bgfx.h>
#define WIN32_LEAN_AND_MEAN // Without it, small is a macro too.
#include <windows.h>
#undef near
#undef far
using Picture = std::vector<unsigned char>; // Four bytes for each pixel.
void print(const auto&... parts) { // On one line, with spaces between them.
    ((std::cout << parts << ' '), ...) << std::endl;
}
struct Target {
    uint16_t width, height;
    bgfx::TextureHandle color = bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
    bgfx::TextureHandle depth = bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::D32F, BGFX_TEXTURE_RT);
    bgfx::TextureHandle copy = bgfx::createTexture2D(width, height, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    bgfx::FrameBufferHandle buffer;
    Target(uint16_t w, uint16_t h) : width(w), height(h) {
        bgfx::TextureHandle both[] = {color, depth};
        buffer = bgfx::createFrameBuffer(2, both, true);
    }
    Target(const Target&) = delete;
    ~Target() { bgfx::destroy(copy), bgfx::destroy(buffer); }
    // Ends the frame, and gives what it drew.
    Picture read() const {
        Picture pixels(size_t(width) * height * 4);
        bgfx::blit(200, {.handle = copy}, {.handle = color}); // After all views that draw.
        const auto ready = bgfx::read({.handle = copy}, pixels.data());
        for (int i = 0; bgfx::frame() < ready; i++)
            CHECK(i < 12);
        return pixels;
    }
};
// An image of 64 x 64. color(x, y) gives red, green, blue and alpha, 0 to 1.
Image paint(auto color) {
    Image image{64, 64, {}};
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++)
            for (float part : std::array<float, 4>(color(x, y)))
                image.pixels.push_back(uint8_t(part * 255));
    return image;
}
// Runs the test with this graphics API: d3d11, d3d12, vk or gl. The result is for main.
inline int withGraphics(const std::string& api, const std::function<void()>& test, bgfx::CallbackI* callback = nullptr) {
    using Type = bgfx::RendererType;
    HWND hwnd = CreateWindowW(L"STATIC", L"Engine test", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd)
        return 2;
    bgfx::renderFrame();
    bgfx::Init init;
    init.type = api == "vk" ? Type::Vulkan : api == "gl" ? Type::OpenGL : api == "d3d12" ? Type::Direct3D12 : Type::Direct3D11;
    init.callback = callback;
    init.swapChain.nwh = hwnd, init.swapChain.width = 320, init.swapChain.height = 240;
    if (!bgfx::init(init))
        return 3;
    int result = 0;
    try {
        CHECK(bgfx::getRendererType() == init.type);
        test();
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        result = 4;
    }
    bgfx::shutdown();
    DestroyWindow(hwnd);
    return result;
}
