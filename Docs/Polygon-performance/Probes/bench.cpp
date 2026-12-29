// lab scene view WxH rounds variant variant...   (the first variant is the reference; "base" is no switch)
#include "../../Runtime/tests/window.hpp"
#include "lab.hpp"
#define near
#define far
#include <d3d11.h>
#undef near
#undef far
#include <engine/runtime.hpp>
#include <atomic>
#include <map>
#include <thread>
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
static double at(std::vector<double> v, double p) { std::sort(v.begin(), v.end()); return v.empty() ? 0 : v[size_t(p * double(v.size() - 1))]; }
static bool threaded = false;
struct Variant {
    std::string name;
    std::map<std::string, float> set;
    float get(const char* k, float other = 0) const { auto i = set.find(k); return i == set.end() ? other : i->second; }
};
// Waits for the card, so that no time counts for another variant.
static void fence() {
    if (threaded || bgfx::getRendererType() != bgfx::RendererType::Direct3D11) return;
    static ID3D11DeviceContext* context; static ID3D11Query* query;
    if (!query) { auto* device = static_cast<ID3D11Device*>(bgfx::getInternalData()->context); D3D11_QUERY_DESC desc{D3D11_QUERY_EVENT}; device->CreateQuery(&desc, &query); device->GetImmediateContext(&context); }
    context->End(query);
    while (context->GetData(query, nullptr, 0, 0) == S_FALSE) {}
}
static void pipeline(const char* name, auto draw) {
    auto* device = static_cast<ID3D11Device*>(bgfx::getInternalData()->context);
    ID3D11DeviceContext* context; ID3D11Query* query;
    D3D11_QUERY_DESC desc{D3D11_QUERY_PIPELINE_STATISTICS};
    device->CreateQuery(&desc, &query); device->GetImmediateContext(&context);
    context->Begin(query); draw(); bgfx::frame(); context->End(query);
    D3D11_QUERY_DATA_PIPELINE_STATISTICS d{};
    while (context->GetData(query, &d, sizeof d, 0) == S_FALSE) {}
    query->Release(); context->Release();
    printf("STAT %-22s IA %.3fM VS %.3fM clipIn %.3fM clipOut %.3fM PS %.3fM CS %.3fM\n", name, d.IAPrimitives / 1e6, d.VSInvocations / 1e6, d.CInvocations / 1e6, d.CPrimitives / 1e6, d.PSInvocations / 1e6, d.CSInvocations / 1e6);
}
static void app(int argc, char** argv) {
    const fs::path runtime = "D:/Github/Engine/Runtime";
    const std::string scene = argv[1], view = argv[2];
    int w = 1920, h = 1080; sscanf(argv[3], "%dx%d", &w, &h);
    const int rounds = atoi(argv[4]);
    std::vector<Variant> all;
    for (int i = 5; i < argc; i++) {
        Variant v{argv[i], {}};
        if (v.name != "base") for (std::stringstream in(v.name); in.good();) { std::string part; std::getline(in, part, ','); const auto e = part.find('='); v.set[part.substr(0, e)] = e == std::string::npos ? 1.f : std::stof(part.substr(e + 1)); }
        all.push_back(v);
    }
    Jobs jobs;
    Level level;
    if (scene == "forest") level = Level::load(runtime / "assets/Forest.level");
    else if (scene == "boxes" || scene == "wall") { for (int k = 0; k < 160 * 160; k++) level.objects.push_back(thing("Box", {float(k % 160) - 80, .5f, float(k / 160) - 80}, {.5f, .5f + float(k * 7 % 5) * .2f, .5f})); if (scene == "wall") level.objects.push_back(thing("Wall", {0, 4, 4}, {60, 14, .5f})); level.validate(); }
    else if (scene == "crowd") { level.objects.push_back(thing("Floor", {0, -.5f, 0}, {200, 1, 200})); for (int k = 0; k < 400; k++) { auto o = thing("Man", {float(k % 20) * 2 - 19, 0, float(k / 20) * 2}, {1, 1, 1}); o.model = (runtime / "assets/walker.glb").string() + "#mesh0.0"; level.objects.push_back(o); } level.validate(); }
    else level = Level::load(scene);
    auto poses = level.matrices();
    std::map<int, std::unique_ptr<Lighting>> lights;
    for (auto& v : all) {
        const int k = int(v.get("o3"));
        if (!lights[k]) { lights[k] = std::make_unique<Lighting>(fs::path("D:/Github/Engine/build/polygon-lab") / std::array{"shaders", "shaders-o3", "shaders-o3f"}[size_t(k)]); lights[k]->prepare(level, jobs); lights[k]->plantLimit(10000); }
    }
    float ground = 0;
    for (size_t i = 0; i < level.objects.size(); i++) if (level.objects[i].terrain) ground = level.objects[i].terrain->height(0, -13);
    Camera cam{.eye = {0, 7, -13}, .target = {0, 3, 25}, .farPlane = 900};
    if (scene == "boxes" || scene == "wall") cam = {.eye = {0, 3, 0}, .target = {0, 1, 25}, .farPlane = 120};
    else if (view == "foot") cam.eye = {0, ground + 1.7f, -13}, cam.target = {0, ground + 1.7f, 25};
    else if (view != "low") { const float up = std::stof(view); cam.eye = {0, up, -13}, cam.target = {0, 0, up > 100 ? -12.9f : 25 + up * .5f}; }
    Target target{uint16_t(w), uint16_t(h)};
    PostSettings post;
    int step = 0;
    const bool walk = getenv("WALK");
    auto use = [&](const Variant& v) {
        Lab was; std::swap(was, lab); lab.depth = std::move(was.depth), lab.hidden = std::move(was.hidden), lab.w = was.w, lab.h = was.h, lab.frame = was.frame;
        lab.cull = int(v.get("cull")), lab.pos = int(v.get("pos")), lab.ge = int(v.get("ge")), lab.near_ = int(v.get("near")), lab.sortRoots = int(v.get("sort")), lab.farSun = int(v.get("farsun")), lab.hdr = int(v.get("hdr")), lab.flat = int(v.get("flat")), lab.nothing = int(v.get("nothing")), lab.skip = int(v.get("skip")), lab.hide = int(v.get("hide")), lab.trim = int(v.get("trim")), lab.imp = int(v.get("imp")), lab.fast = int(v.get("fast")), lab.seq = int(v.get("seq")), lab.pre = int(v.get("pre")), lab.texelBias = int(v.get("bias", 1));
        auto& light = *lights.at(int(v.get("o3")));
        light.detail(v.get("detail", 1));
        light.reusePlants(v.get("replants")), light.reuseSun(v.get("resun"));
        GraphicsSettings g; g.size = int(v.get("size")); if (v.get("noao")) g.occlusion = 0; if (v.get("low")) g.occlusion = g.noise = g.normals = g.roughness = g.shadows = g.bloom = 0;
        for (auto& o : graphicsOptions) if (auto i = v.set.find(std::string("g_") + o.key); i != v.set.end()) g.*o.value = int(i->second);
        light.graphics(g);
        level.shadows = !v.get("noshadow");
        return &light;
    };
    const auto eye0 = cam.eye;
    auto draw = [&](Lighting& light) { if (walk) cam.eye.x = eye0.x + 8 * std::sin(step * .025f); step++; return light.render(level, poses, cam, uint16_t(w), uint16_t(h), post, 0, target.buffer.idx); };
    for (auto& v : all) { auto& l = *use(v); for (int i = 0; i < 90; i++) draw(l), bgfx::frame(); }
    if (std::ranges::any_of(all, [](auto& v) { return v.get("hide") > 0; })) {
        auto& l = *use(all[0]);
        lab.grab = true; draw(l); bgfx::frame();
        lab.depth.resize(size_t(lab.w) * size_t(lab.h));
        const auto ready = bgfx::read({.handle = bgfx::TextureHandle{lab.back}}, lab.depth.data());
        while (bgfx::frame() < ready) {}
        lab.find = true; draw(l); bgfx::frame();
        printf("HIDDEN plants tested %zu, in view %zu, hidden %zu; as meshes in view %zu, hidden %zu\n", lab.tested, lab.inView, lab.gone, lab.inMeshes, lab.goneMeshes);
    }
    struct Result { std::vector<double> gpu, wall, submit, wr, ws, gather[6]; std::vector<double> perRound, wallRound; };
    std::vector<Result> out(all.size());
    const int frames = getenv("FRAMES") ? atoi(getenv("FRAMES")) : 10;
    for (int r = 0; r < rounds; r++)
        for (size_t k = 0; k < all.size(); k++) {
            const size_t i = (r % 2 ? all.size() - 1 - k : k + size_t(r / 2)) % all.size();
            auto& l = *use(all[i]); auto& o = out[i];
            std::vector<double> gpu, wall;
            for (int f = -8; f < frames; f++) {
                const auto a = Clock::now(); draw(l); const double sub = since(a); bgfx::frame(); fence(); const double full = since(a);
                const auto& s = *bgfx::getStats();
                if (f < 0) continue;
                gpu.push_back(double(s.gpuTimeEnd - s.gpuTimeBegin) * 1000 / double(s.gpuTimerFreq)), wall.push_back(full);
                o.submit.push_back(sub), o.wr.push_back(double(s.waitRender) * 1000 / double(s.cpuTimerFreq)), o.ws.push_back(double(s.waitSubmit) * 1000 / double(s.cpuTimerFreq));
                for (int t = 0; t < 6; t++) o.gather[t].push_back(lab.t[t]);
            }
            // A picture that is made every second time costs the mean.
            double sum = 0; for (double g : gpu) sum += g;
            o.perRound.push_back(all[i].get("farsun") == 1 ? sum / double(gpu.size()) : at(gpu, .5)), o.wallRound.push_back(at(wall, .5));
            o.gpu.insert(o.gpu.end(), gpu.begin(), gpu.end()), o.wall.insert(o.wall.end(), wall.begin(), wall.end());
        }
    Picture first;
    for (size_t i = 0; i < all.size(); i++) {
        auto& o = out[i];
        std::vector<double> delta; for (int r = 0; r < rounds; r++) delta.push_back(o.perRound[size_t(r)] - out[0].perRound[size_t(r)]);
        printf("%-30s gpu %.3f p95 %.3f | wall %.3f p95 %.3f p99 %.3f | submit %.3f waitR %.3f waitS %.3f | dGPU %+.3f [%+.3f %+.3f] %+.1f%%", all[i].name.c_str(), at(o.perRound, .5), at(o.gpu, .95), at(o.wall, .5), at(o.wall, .95), at(o.wall, .99), at(o.submit, .5), at(o.wr, .5), at(o.ws, .5), at(delta, .5), at(delta, .25), at(delta, .75), 100 * at(delta, .5) / at(out[0].perRound, .5));
        if (getenv("GATHER")) { printf(" gather"); for (auto& g : o.gather) printf(" %.2f", at(g, .5)); }
        if (!walk) {
            auto& l = *use(all[i]); step = 0; for (int f = 0; f < 6; f++) draw(l), bgfx::frame(); draw(l);
            const auto p = target.read();
            if (!i) first = p;
            size_t differ = 0, big = 0; double error = 0;
            for (size_t q = 0; q < p.size(); q += 4) { int most = 0; for (int c = 0; c < 3; c++) { const int e = std::abs(int(p[q + c]) - first[q + c]); most = std::max(most, e); error += double(e * e); } differ += most > 0, big += most > 16; }
            printf(" | px diff %.2f%% >16 %.2f%% PSNR %.1f", 400. * double(differ) / double(p.size()), 400. * double(big) / double(p.size()), error ? 10 * std::log10(255. * 255 / (error / (double(p.size()) * .75))) : 99.);
            if (const char* f = getenv("SAVE")) { std::ofstream(std::string(f) + std::to_string(i) + ".rgba", std::ios::binary).write(reinterpret_cast<const char*>(p.data()), std::streamsize(p.size())); }
        }
        printf("\n"); fflush(stdout);
    }
    if (getenv("PASSES")) {
        bgfx::setDebug(BGFX_DEBUG_PROFILER);
        for (auto& v : all) {
            auto& l = *use(v); std::map<std::string, std::vector<double>> pass; std::vector<std::string> order;
            for (int f = -30; f < 150; f++) {
                draw(l); bgfx::frame(); fence(); if (f < 0) continue;
                const auto& s = *bgfx::getStats(); std::map<std::string, double> now;
                for (int i = 0; i < s.numViewStats; i++) { auto& x = s.viewStats[i]; if (!now.contains(x.name) && std::ranges::find(order, x.name) == order.end()) order.push_back(x.name); now[x.name] += double(x.gpuTimeEnd - x.gpuTimeBegin) * 1000 / double(s.gpuTimerFreq); }
                for (auto& [n, t] : now) pass[n].push_back(t);
            }
            printf("PASS %s:", v.name.c_str()); for (auto& n : order) printf(" %s %.3f;", n.c_str(), at(pass[n], .5)); printf("\n");
        }
        bgfx::setDebug(0);
    }
    if (getenv("STATS") && !threaded)
        for (auto& v : all) { auto& l = *use(v); for (int f = 0; f < 4; f++) draw(l), bgfx::frame(); pipeline(v.name.c_str(), [&] { draw(l); }); }
}
int main(int argc, char** argv) {
    threaded = getenv("THREAD");
    if (!threaded) return withGraphics(getenv("API") ? getenv("API") : "d3d11", [&] { app(argc, argv); fflush(stdout); _exit(0); });
    HWND hwnd = CreateWindowW(L"STATIC", L"bench", WS_OVERLAPPEDWINDOW, 0, 0, 320, 240, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    bgfx::renderFrame(); std::atomic<bool> done{false};
    std::thread t([&] {
        bgfx::Init init; const std::string api = getenv("API") ? getenv("API") : "d3d11"; init.type = api == "vk" ? bgfx::RendererType::Vulkan : api == "gl" ? bgfx::RendererType::OpenGL : api == "d3d12" ? bgfx::RendererType::Direct3D12 : bgfx::RendererType::Direct3D11; init.swapChain.nwh = hwnd, init.swapChain.width = 320, init.swapChain.height = 240;
        if (bgfx::init(init)) { try { app(argc, argv); } catch (const std::exception& e) { printf("ERROR %s\n", e.what()); } bgfx::shutdown(); }
        done = true;
    });
    while (!done) bgfx::renderFrame(100);
    t.join();
}
