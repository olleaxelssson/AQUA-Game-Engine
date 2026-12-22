#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "imgui/imgui.h"
#include <engine/component.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <fstream>
#include <optional>
#include <thread>

namespace {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
const fs::path root = "../../..";
constexpr int warmup = 45, samples = 240;
struct Stage {
    const char* name;
    int trees;
    float detail;
};
constexpr Stage stages[] = {{"Grove", 390, 1}, {"Woodland", 5000, 1}, {"Canopy", 10000, 1}, {"Full mesh", 390, 0}};
constexpr int count = int(std::size(stages));
struct Frame {
    uint32_t id;
    double ms;
    engine::Stats stats;
};

class Canopy : public entry::AppI {
    engine::Level level;
    std::optional<engine::Jobs> jobs;
    std::optional<engine::Lighting> gpu;
    std::optional<engine::Physics> physics;
    std::optional<engine::Components> wind;
    entry::MouseState mouse{};
    uint32_t width = 0, height = 0, debug = 0, flags = 0;
    uint32_t runWidth = 0, runHeight = 0;
    int stage = 0, tick = 0, drain = 0;
    bool automatic = false, groups = false, smoke = false, done = false;
    Clock::time_point previous;
    std::vector<Frame> frames;
    std::map<uint32_t, double> timings;
    std::map<uint32_t, std::map<std::string, double>> passes; // GPU ms of each view, by frame.
    fs::path results;
    std::vector<std::string> lines;
    std::string error, folder;

    void start() {
        stage = drain = 0;
        done = false;
        runWidth = width;
        runHeight = height;
        frames.clear();
        frames.reserve(count * samples);
        timings.clear();
        passes.clear();
        lines.clear();
        beginStage();
    }
    void beginStage() {
        tick = -warmup;
        wind.reset();
        physics.emplace(level);
        wind.emplace(level, *physics);
        gpu->plantLimit(stages[stage].trees);
        gpu->detail(stages[stage].detail);
    }
    engine::Stats draw() {
        if (stage < count) {
            wind->step(1.f / 120);
            wind->step(1.f / 120);
        }
        float u = std::clamp(float(tick) / (samples - 1), 0.f, 1.f);
        engine::Camera camera;
        camera.eye = {1.5f * std::sin(6.283185f * u), 7 - 4 * u, -13 + 36 * u};
        camera.target = {0, 3, 25 + 36 * u};
        gpu->particles(wind->particles());
        gpu->grass({}, (tick + warmup) / 60.f, true);
        return gpu->render(level, physics->matrices(), camera, uint16_t(width), uint16_t(height), level.look);
    }

    void save() {
        fs::create_directories(results);
        auto now = std::chrono::system_clock::now();
        folder = std::format("{:%Y%m%d-%H%M%S}Z", std::chrono::floor<std::chrono::milliseconds>(now));
        if (!fs::create_directory(results / folder))
            throw std::runtime_error("Run directory already exists");
        std::ofstream csv, summary, work;
        for (auto* file : {&csv, &summary, &work})
            file->exceptions(std::ios::failbit | std::ios::badbit);
        csv.open(results / folder / "frames.csv");
        summary.open(results / folder / "summary.csv");
        work.open(results / folder / "passes.csv");
        work << "stage,pass,mean_gpu_ms\n";
        csv << "stage,frame,frame_ms,gpu_ms,draws,triangles,objects,impostors,culled,dropped,loading,fps\n";
        summary << "stage,renderer,width,height,tree_limit,detail_px,frames,avg_fps,mean_ms,p95_ms,p99_ms,"
                   "max_ms,gpu_samples,mean_gpu_ms,mean_draws,mean_triangles,dropped,loading\n";
        for (int i = 0; i < count; ++i) {
            auto preset = stages[i];
            std::vector<double> times;
            double total = 0, gpuTotal = 0, triangles = 0, draws = 0;
            int gpuCount = 0;
            std::map<std::string, double> sums;
            uint64_t dropped = 0, loading = 0;
            for (int j = 0; j < samples; ++j) {
                auto& f = frames[i * samples + j];
                auto& s = f.stats;
                times.push_back(f.ms);
                total += f.ms;
                triangles += s.triangles;
                draws += s.draws;
                dropped += s.dropped;
                loading += s.loading;
                csv << preset.name << ',' << j + 1 << ',' << f.ms << ',';
                if (auto t = timings.find(f.id); t != timings.end()) {
                    gpuTotal += t->second;
                    ++gpuCount;
                    csv << t->second;
                    for (auto& [name, ms] : passes[f.id])
                        sums[name] += ms;
                }
                csv << ',' << s.draws << ',' << s.triangles << ',' << s.objects << ',' << s.impostors << ','
                    << s.culled << ',' << s.dropped << ',' << s.loading << ',' << 1000.0 / f.ms << '\n';
            }
            for (auto& [name, ms] : sums)
                work << preset.name << ',' << name << ',' << ms / gpuCount << '\n';
            std::sort(times.begin(), times.end());
            auto percentile = [&](int p) { return times[(samples * p + 99) / 100 - 1]; };
            double fps = samples * 1000 / total;
            summary << preset.name << ',' << bgfx::getRendererName(bgfx::getRendererType()) << ',' << runWidth << ','
                    << runHeight << ',' << preset.trees << ',' << preset.detail << ',' << samples << ',' << fps << ','
                    << total / samples << ',' << percentile(95) << ',' << percentile(99) << ',' << times.back()
                    << ',' << gpuCount << ',';
            if (gpuCount)
                summary << gpuTotal / gpuCount;
            summary << ',' << draws / samples << ',' << triangles / samples << ',' << dropped << ',' << loading << '\n';
            lines.push_back(std::format("{:.1f} fps     p99  {:.1f} ms{}", fps, percentile(99),
                                        dropped || loading ? "   !" : ""));
        }
        csv.close();
        summary.close();
        work.close();
        done = true;
    }

    void overlay(const engine::Stats& stats) {
        auto* list = ImGui::GetForegroundDrawList();
        constexpr auto mint = IM_COL32(133, 239, 191, 255);
        auto label = [&](float x, float y, const std::string& value, ImU32 color = IM_COL32_WHITE) {
            list->AddText(ImGui::GetFont(), 18, {x, y}, color, value.c_str());
        };
        list->AddRectFilled({20, 20}, {540, done ? 255.f : 151.f}, IM_COL32(8, 24, 24, 230), 10);
        label(40, 36, "CANOPY    /    AQUA BENCHMARK", mint);
        if (!error.empty()) {
            label(40, 71, error);
        } else if (done) {
            for (int i = 0; i < count; ++i) {
                label(40, 73.f + 27 * i, stages[i].name);
                label(202, 73.f + 27 * i, lines[i]);
            }
            label(40, 193, "Saved in Results/" + folder, mint);
            label(40, 220, "R   Run again             Esc   Exit");
        } else if (stage < count) {
            auto p = stages[stage];
            label(40, 69, std::format("{} / {}     {}     {} trees     {}", stage + 1, count, p.name, p.trees,
                                      tick < 0 ? "Warm-up" : std::format("{} / {}", tick + 1, samples)));
            if (tick > 0) {
                double elapsed = 0;
                int n = std::min(tick, 30);
                for (int i = 0; i < n; ++i)
                    elapsed += frames[frames.size() - 1 - i].ms;
                label(391, 99, std::format("{:.1f} fps", n * 1000 / elapsed), mint);
            }
            label(40, 99, std::format("{:.2f} M triangles     {} draws", stats.triangles / 1e6, stats.draws));
            float fraction = float(stage * samples + std::max(0, tick)) / (count * samples);
            list->AddRectFilled({40, 130}, {520, 134}, IM_COL32(60, 82, 81, 255));
            list->AddRectFilled({40, 130}, {40 + 480 * fraction, 134}, mint);
        } else {
            label(40, 72, "Collecting GPU timings...");
        }
    }

    void advance(uint32_t id, engine::Stats stats) {
        auto now = Clock::now();
        // GPU queries complete several frames after submission.
        auto* perf = bgfx::getStats();
        if (perf->gpuTimerFreq > 0 && perf->gpuTimeEnd > perf->gpuTimeBegin) {
            timings[perf->gpuFrameNum] = 1000. * (perf->gpuTimeEnd - perf->gpuTimeBegin) / perf->gpuTimerFreq;
            auto& pass = passes[perf->gpuFrameNum];
            pass.clear();
            for (int i = 0; i < perf->numViewStats; ++i) {
                auto& v = perf->viewStats[i];
                pass[v.name] += 1000. * (v.gpuTimeEnd - v.gpuTimeBegin) / perf->gpuTimerFreq;
            }
        }
        if (stage == count) {
            if (++drain == 20)
                save();
            return;
        }
        if (tick >= 0)
            frames.push_back({id, std::chrono::duration<double, std::milli>(now - previous).count(), stats});
        previous = now;
        if (++tick == samples && ++stage < count)
            beginStage();
    }

public:
    using AppI::AppI;
    void init(int32_t argc, const char* const* argv, uint32_t w, uint32_t h) override {
        for (int i = 1; i < argc; ++i)
            automatic |= std::string_view(argv[i]) == "--auto-exit", groups |= std::string_view(argv[i]) == "--detail-groups", smoke |= std::string_view(argv[i]) == "--particles";
        Args args(argc, argv);
        bgfx::Init init;
        init.type = args.m_type;
        init.vendorId = args.m_pciId;
        init.swapChain.nwh = entry::getNativeWindowHandle(entry::kDefaultWindowHandle);
        init.swapChain.width = width = w;
        init.swapChain.height = height = h;
        init.reset = flags;
        if (!bgfx::init(init))
            std::abort();
        bgfx::setDebug(BGFX_DEBUG_PROFILER); // Times each view.
        imguiCreate();
        try {
            auto project = engine::Project::load(root / "Projects/Canopy");
            results = project.folder / "Results";
            level = engine::Level::load(project.folder / project.level);
            if (groups) // Limits where the automatic detail gives its pictures: 144 of 720 pixels. To compare the two.
                for (auto& o : level.objects)
                    if (o.impostor)
                        o.details = {{engine::DetailStep::Show::Impostor, .2f}};
            if (smoke) // Ten clouds beside the path, 5,000 particles in all.
                for (int i = 0; i < 10; ++i) {
                    auto& o = level.objects.emplace_back();
                    o.name = "Smoke", o.model.clear(), o.body = engine::Body::None;
                    o.transform.position = {i % 2 ? 5.f : -5.f, 0, float(i * 6)};
                    o.components = {{"Particles", {{"rate", 500}, {"burst", 500}, {"life", 60}, {"speed", .3f}, {"most", 500}, {"size", 1.5f}, {"radius", 2}, {"opacity", .2f}, {"vary", .5f}}}};
                }
            jobs.emplace();
            gpu.emplace(root / "Runtime/shaders");
            gpu->prepare(level, *jobs);
            if (auto failures = gpu->failures(); !failures.empty())
                throw std::runtime_error(failures.begin()->second);
            start();
        } catch (const std::exception& e) {
            error = e.what();
        }
    }
    bool update() override {
        if (entry::processEvents(width, height, debug, flags, &mouse) || inputGetKeyState(entry::Key::Esc))
            return false;
        if (automatic && (done || !error.empty()))
            return false;
        if (!width || !height) {
            runWidth = 0;
            bgfx::frame();
            return true;
        }
        try {
            engine::Stats stats{};
            if (error.empty()) {
                if (done ? inputGetKeyState(entry::Key::KeyR) : width != runWidth || height != runHeight)
                    start();
                if (!done)
                    stats = draw();
            }
            if (done || !error.empty()) {
                // Leave the scorecard open without continuing the stress test.
                bgfx::setViewFrameBuffer(0, BGFX_INVALID_HANDLE);
                bgfx::setViewRect(0, 0, 0, uint16_t(width), uint16_t(height));
                bgfx::setViewClear(0, BGFX_CLEAR_COLOR, 0x102623ff);
                bgfx::touch(0);
                std::this_thread::sleep_for(std::chrono::milliseconds(30));
            }
            imguiBeginFrame(mouse.m_mx, mouse.m_my, 0, mouse.m_mz, uint16_t(width), uint16_t(height));
            overlay(stats);
            imguiEndFrame();
            auto id = bgfx::frame();
            if (!done && error.empty())
                advance(id, stats);
        } catch (const std::exception& e) {
            error = e.what();
        }
        return true;
    }
    int shutdown() override {
        wind.reset();
        physics.reset();
        gpu.reset();
        jobs.reset();
        imguiDestroy();
        bgfx::shutdown();
        return done && error.empty() ? 0 : 1;
    }
};
} // namespace
ENTRY_IMPLEMENT_MAIN(Canopy, "Canopy", "AQUA benchmark", "");
