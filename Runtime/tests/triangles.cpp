// TriangleBench API Runtime limit frames pairs output-prefix [mode] [motion]
// Each pair reverses the order of baseline and trial. Readbacks are outside timed frames.
#include "window.hpp"
#define near
#define far
#include <d3d11.h>
#undef near
#undef far

using Clock = std::chrono::steady_clock;
static double ms(Clock::duration d) { return std::chrono::duration<double, std::milli>(d).count(); }

static void pipeline(auto draw) {
    auto* device = static_cast<ID3D11Device*>(bgfx::getInternalData()->context);
    ID3D11DeviceContext* context;
    ID3D11Query* query;
    D3D11_QUERY_DESC desc{D3D11_QUERY_PIPELINE_STATISTICS};
    CHECK(SUCCEEDED(device->CreateQuery(&desc, &query)));
    device->GetImmediateContext(&context);
    context->Begin(query);
    draw();
    bgfx::frame();
    context->End(query);
    D3D11_QUERY_DATA_PIPELINE_STATISTICS data{};
    HRESULT status;
    do {
        status = context->GetData(query, &data, sizeof(data), 0);
    } while (status == S_FALSE);
    query->Release();
    context->Release();
    CHECK(status == S_OK);
    print("IA VS PS CS", data.IAPrimitives, data.VSInvocations, data.PSInvocations, data.CSInvocations);
}

// One diagnostic frame, outside the timer. The tool owns this memory through completion.
static void report(const GeometrySample& s) {
    std::array<uint32_t, 256> counts{};
    CHECK(s.lists <= counts.size());
    if (s.lists) {
        const auto ready = bgfx::read(bgfx::BufferRegion{.handle = bgfx::DynamicIndexBufferHandle{s.counts}, .size = uint32_t(sizeof(counts))}, counts.data());
        while (bgfx::frame() < ready) {}
    } else bgfx::frame();
    auto passes = std::array{s.color, s.depth, s.sun[0], s.sun[1], s.sun[2], s.lamps, s.overlays};
    uint32_t overflow = 0, selected = 0;
    for (auto draw : s.indirect) {
        auto& pass = passes.at(draw.pass);
        const auto n = std::min(counts.at(draw.list), draw.room);
        pass.triangles += uint64_t(n) * draw.triangles;
        if (draw.level < 0)
            pass.impostors += n;
        else
            pass.levels.at(draw.level) += n;
        if (draw.pass == 0)
            selected += n;
        if (draw.pass != 1)
            overflow += counts[draw.list] - n;
    }
    uint64_t total = 0;
    for (auto& pass : passes) {
        print("draws triangles impostors LOD0..7", pass.draws, pass.triangles, pass.impostors,
              pass.levels[0], pass.levels[1], pass.levels[2], pass.levels[3], pass.levels[4], pass.levels[5], pass.levels[6], pass.levels[7]);
        total += pass.triangles;
    }
    print("total lists nonempty candidates selectedColor overflow cpuDuplicates skinBytes", total, s.lists,
          std::count_if(counts.begin(), counts.begin() + s.lists, [](auto n) { return n != 0; }),
          s.candidates, selected, overflow, s.duplicates, s.skinBytes);
    print("plants sun validation ms", s.reusedPlants, s.reusedSun, s.validationMs);
    print("gather pick render ms", s.gatherMs, s.pickMs, s.renderMs);
    CHECK(!overflow);
}

int main(int argc, char** argv) {
    if (argc < 7)
        return 1;
    return withGraphics(argv[1], [&] {
        const auto start = Clock::now();
        const fs::path runtime = argv[2];
        const size_t limit = std::stoul(argv[3]);
        const int frames = std::stoi(argv[4]), pairs = std::stoi(argv[5]);
        const std::string prefix = argv[6], mode = argc > 7 ? argv[7] : "off";
        const bool moving = argc > 8;
        constexpr uint16_t w = 1280, h = 720;
        Lighting light(runtime / "shaders");
        Jobs jobs;
        Target target(w, h);
        auto level = Level::load(runtime / "assets/Forest.level");
        auto poses = level.matrices();
        light.prepare(level, jobs);
        light.plantLimit(limit);
        PostSettings post;
        Camera camera{.eye = {0, 7, -13}, .target = {0, 3, 25}, .farPlane = 900};
        GeometrySample sample;
        bool measure = false;
        const auto draw = [&](int i) {
            camera.eye.x = moving ? 8 * std::sin(i * .025f) : 0;
            return light.render(level, poses, camera, w, h, post, 0, target.buffer.idx, 0, 0, measure ? &sample : nullptr);
        };
        auto set = [&](bool trial) {
            light.reusePlants(trial && (mode == "plants" || mode == "both"));
            light.reuseSun(trial && (mode == "sun" || mode == "both"));
            measure = trial && mode == "sample";
            light.plantsOnCard(trial && mode == "cpu" ? SIZE_MAX : 2000);
        };
        set(false);
        draw(0);
        bgfx::frame();
        print("first frame ms", ms(Clock::now() - start));
        for (int i = 0; i < 80; i++)
            draw(0), bgfx::frame();
        if (mode == "check") {
            measure = true;
            auto capture = [&](int i) {
                draw(i);
                return target.read();
            };
            auto test = [&](const char* name, auto change, bool lists, bool atlas) {
                light.reusePlants(true);
                light.reuseSun(true);
                capture(0);
                capture(0);
                CHECK(sample.reusedPlants && sample.reusedSun);
                change();
                auto first = capture(0);
                print(name, sample.reusedPlants, sample.reusedSun);
                CHECK(sample.reusedPlants == lists && sample.reusedSun == atlas);
                auto second = capture(0);
                light.reusePlants(false);
                light.reuseSun(false);
                const auto reference = capture(0);
                CHECK(first == reference && second == reference);
            };
            test("hit", [] {}, true, true);
            test("cut", [&] { light.cut(); }, false, false);
            test("camera", [&] { camera.eye.z += 2; }, false, false);
            test("sun", [&] { level.sun.x += .3f; }, false, false);
            test("limit", [&] { light.plantLimit(limit / 2); }, false, false);
            test("time", [&] { light.air({.seconds = 1.25}); }, true, false);
            test("push", [&] { light.push({{1, 2, 3, 4}}); }, true, false);
            test("view", [&] { light.choose(1); capture(0); light.choose(0); }, false, false);
            test("terrain", [&] {
                for (size_t i = 0; i < level.objects.size(); i++)
                    if (level.objects[i].terrain)
                        poses[i].m[12] += 1;
            }, false, false);
            return;
        }
        std::ofstream out(prefix + ".csv");
        CHECK(out.good());
        out << "pair,trial,i,wall,submit,gpuFrame,gpu,present,bytes\n";
        for (int pair = 0; pair < pairs; pair++)
            for (int pass = 0; pass < 2; pass++) {
                const bool trial = pass != pair % 2;
                set(trial);
                for (int i = -60; i < frames; i++) {
                    const auto a = Clock::now();
                    draw(i);
                    const auto b = Clock::now();
                    bgfx::frame();
                    const auto c = Clock::now();
                    const auto& s = *bgfx::getStats();
                    if (i >= 0)
                        out << pair << ',' << trial << ',' << i << ',' << ms(c - a) << ',' << ms(b - a) << ','
                            << s.gpuFrameNum << ',' << (s.gpuTimerFreq ? (s.gpuTimeEnd - s.gpuTimeBegin) * 1000. / s.gpuTimerFreq : 0)
                            << ',' << s.latencyPresent * 1000. / s.cpuTimerFreq << ',' << s.gpuMemoryUsed << '\n';
                }
                out.flush();
            }
        for (int pass = 0; pass < 2; pass++) {
            set(pass != 0);
            for (int i = 0; i < 5; i++)
                draw(0), bgfx::frame();
            if (std::string(argv[1]) == "d3d11")
                pipeline([&] { draw(0); });
            measure = true;
            draw(0);
            report(sample);
            const auto stats = draw(0);
            print("trial direct plants", pass, stats.triangles, stats.plants);
            std::ofstream pixels(prefix + std::to_string(pass) + ".rgba", std::ios::binary);
            CHECK(pixels.good());
            for (int i = 0; i < (moving ? 9 : 1); i++) {
                if (i)
                    draw(i * 19);
                const auto picture = target.read();
                pixels.write(reinterpret_cast<const char*>(picture.data()), picture.size());
            }
        }
    });
}
