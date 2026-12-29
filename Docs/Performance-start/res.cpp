#include "window.hpp"
#include <engine/runtime.hpp>
#include <thread>
#include <atomic>
#include <new>
#include <cstdlib>
static thread_local size_t mine = 0;
void* operator new(size_t n) { mine++; if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[](size_t n) { return operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
static double mid(std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
static void busy(double ms) { auto a = Clock::now(); while (since(a) < ms) {} }
static std::atomic<int> renderSleep{0};
static void app(const fs::path& runtime) {
    Jobs jobs;
    for (std::string scene : {"forest", "boxes"}) {
        Level level;
        if (scene == "forest") level = Level::load(runtime / "assets/Forest.level");
        else { for (int k = 0; k < 160 * 160; k++) level.objects.push_back(thing("Box", {float(k % 160) - 80, .5f, float(k / 160) - 80}, {.5f, .5f + float(k * 7 % 5) * .2f, .5f})); level.validate(); }
        auto poses = level.matrices();
        Lighting light(runtime / "shaders");
        light.prepare(level, jobs); light.plantLimit(10000);
        for (int rep = 0; rep < 2; rep++)
            for (int k = 0; k < 4; k++) {
                const int i = rep ? 3 - k : k;
                const uint16_t w = std::array{640, 1280, 1920, 2560}[i], h = std::array{360, 720, 1080, 1440}[i];
                Target target(w, h);
                for (int mode = 0; mode < (scene == "forest" && rep == 0 && (i == 0 || i == 2) ? 4 : 1); mode++) {
                    std::vector<double> wall, submit, gpu, wr, ws, alloc; size_t tris = 0, imp = 0;
                    renderSleep = mode == 3 ? 16 : 0;
                    for (int f = 0; f < 190; f++) {
                        Camera cam{.eye = {scene == "forest" ? 8 * std::sin(f * .025f) : 0, scene == "forest" ? 7.f : 3.f, scene == "forest" ? -13.f : 0.f}, .target = {0, scene == "forest" ? 3.f : 1.f, 25}, .farPlane = scene == "forest" ? 900.f : 78.f};
                        const size_t before = mine; auto a = Clock::now();
                        if (mode == 1) busy(15);
                        if (mode == 2) Sleep(15);
                        auto s = light.render(level, poses, cam, w, h, PostSettings{}, 0, target.buffer.idx);
                        const double sub = since(a); const size_t used = mine - before;
                        bgfx::frame();
                        const auto& b = *bgfx::getStats();
                        if (f >= 60) wall.push_back(since(a)), submit.push_back(sub), alloc.push_back(double(used)), gpu.push_back((b.gpuTimeEnd - b.gpuTimeBegin) * 1000. / b.gpuTimerFreq), wr.push_back(b.waitRender * 1000. / b.cpuTimerFreq), ws.push_back(b.waitSubmit * 1000. / b.cpuTimerFreq);
                        tris = s.triangles, imp = s.impostors;
                    }
                    const char* what[]{"normal", "+15ms CPU work", "+15ms Sleep app", "+16ms Sleep render thread"};
                    printf("%s %dx%d %-26s wall %.2f submit %.2f gpuTimer %.2f waitRender %.2f waitSubmit %.2f allocs %.0f tris %zu\n", scene.c_str(), w, h, what[mode], mid(wall), mid(submit), mid(gpu), mid(wr), mid(ws), mid(alloc), tris);
                    fflush(stdout);
                }
                renderSleep = 0;
            }
    }
}
int main(int, char** argv) {
    HWND hwnd = CreateWindowW(L"STATIC", L"bench", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    bgfx::renderFrame();
    std::atomic<bool> done{false};
    std::thread t([&] {
        bgfx::Init init; init.type = bgfx::RendererType::Direct3D11; init.swapChain.nwh = hwnd, init.swapChain.width = 320, init.swapChain.height = 240;
        if (bgfx::init(init)) { try { app(argv[1]); } catch (const std::exception& e) { printf("ERROR %s\n", e.what()); } bgfx::shutdown(); }
        done = true;
    });
    while (!done) { if (int ms = renderSleep) Sleep(ms); if (bgfx::renderFrame(100) == bgfx::RenderFrame::NoContext && done) break; }
    t.join();
}
