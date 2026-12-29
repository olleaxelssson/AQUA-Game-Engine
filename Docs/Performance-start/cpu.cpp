#include "check.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <engine/brain.hpp>
#include <engine/log.hpp>
#include <new>
#include <numeric>
#include <cstdlib>
#include <malloc.h>
static std::atomic<size_t> news{0};
void* operator new(size_t n) { news.fetch_add(1, std::memory_order_relaxed); if (void* p = std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[](size_t n) { return operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
static double at(std::vector<double> v, double q) { std::sort(v.begin(), v.end()); return v[size_t(q * (v.size() - 1))]; }
struct Result { double mean, p50, p95, top, allocs; };
static Result run(const char* what, int n, Level l, int warm = 120, int count = 600, bool costs = false) {
    l.validate();
    Physics sim(l);
    Components parts(sim);
    for (int i = 0; i < warm; i++) parts.step(1 / 120.f);
    profileFrame();
    std::vector<double> t; t.reserve(count);
    const size_t before = news;
    for (int i = 0; i < count; i++) { auto a = Clock::now(); parts.step(1 / 120.f); t.push_back(since(a)); }
    const double allocs = double(news - before) / count;
    profileFrame();
    double physics = 0;
    for (auto& s : profileResults()) if (s.name == "Physics") physics = s.milliseconds / count;
    Result r{std::accumulate(t.begin(), t.end(), 0.) / count, at(t, .5), at(t, .95), at(t, 1), allocs};
    printf("%-22s n=%5d mean %.3f p50 %.3f p95 %.3f max %.3f ms/step  physics %.3f  allocs/step %.0f\n", what, n, r.mean, r.p50, r.p95, r.top, physics, allocs);
    if (costs) {
        parts.measure(true);
        for (int i = 0; i < 240; i++) parts.step(1 / 120.f);
        for (auto& c : parts.costs()) printf("    %-20s x%zu mean %.3f worst %.3f\n", c.type.c_str(), c.count, c.mean, c.worst);
    }
    fflush(stdout);
    return r;
}
static Object floorOf(float w) { return thing("Floor", {0, -.5f, 0}, {w, 1, w}, Body::Fixed); }
int main() {
    { double t[3]; for (int size : {32, 128, 1024}) { std::vector<void*> p(1000); auto a = Clock::now(); for (int r = 0; r < 2000; r++) { for (auto& x : p) x = ::operator new(size); for (auto x : p) ::operator delete(x); } printf("new+delete %4d bytes: %.1f ns\n", size, since(a) * 1e6 / 2e6); } }
    write("fight.brain", Brain::ready()[1].text);
    for (int n : {0, 500, 2000, 8000}) {
        Level l{.objects = {floorOf(400)}};
        for (int k = 0; k < n; k++) l.objects.push_back(thing("Box" + std::to_string(k), {float(k % 90) * 2 - 90, .5f, float(k / 90) * 2 - 90}, {1, 1, 1}, Body::Fixed));
        run("static boxes", n, l);
    }
    for (int n : {50, 100, 200, 400, 800}) {
        const float side = std::ceil(std::sqrt(float(n)));
        for (int mode : {0, 1, 2}) {
            Level l{.objects = {floorOf(side * 4 + 20), thing("Area", {0, 2, 0}, {1, 1, 1}, Body::None, {{"Navigation", {{"width", side * 4 + 18}, {"depth", side * 4 + 18}, {"height", 6}}}})}};
            for (int k = 0; k < n; k++) {
                const int col = k % int(side), row = k / int(side);
                std::vector<Component> c{{"Team", {{"team", float(k % 2 + 3)}}}, {"Senses", {}}};
                if (mode == 1) c.push_back({"Brain", {}, "fight.brain"});
                if (mode == 2) c[0].values["team"] = 3;
                auto o = thing("Man" + std::to_string(k), {(col - side / 2) * 4, .9f, (row - side / 2) * 4}, {.6f, 1.8f, .6f}, Body::Fixed, c);
                l.objects.push_back(o);
            }
            run(mode == 0 ? "senses, 2 teams" : mode == 1 ? "senses+brain, 2 teams" : "senses, 1 team", n, l, 120, 600, n == 200 || n == 400);
        }
    }
    for (int n : {50, 100, 200, 400, 800}) {
        Level l{.objects = {floorOf(400)}};
        for (int k = 0; k < n; k++) l.objects.push_back(thing("Bird" + std::to_string(k), {float(k % 30) * 2 - 30, 10 + float(k % 7), float(k / 30) * 2 - 30}, {.3f, .3f, .3f}, Body::None, {{"FlockingComponent"}}));
        run("flock", n, l, 60, 240, n >= 400);
    }
    for (int n : {100, 500, 1000, 2000}) {
        Level l{.objects = {floorOf(200)}};
        for (int k = 0; k < n; k++) l.objects.push_back(thing("Crate" + std::to_string(k), {float(k % 40) * 2 - 40, .5f, float(k / 40) * 2 - 40}, {1, 1, 1}, Body::Dynamic));
        run("dynamic crates", n, l, 300, 600);
    }
    for (int n : {500, 2000, 8000}) {
        Level l{.objects = {floorOf(400)}};
        for (int k = 0; k < n; k++) l.objects.push_back(thing("Box" + std::to_string(k), {float(k % 90) * 2 - 90, .5f, float(k / 90) * 2 - 90}, {1, 1, 1}, Body::Fixed));
        l.validate(); Physics sim(l); Components parts(sim); parts.step(1 / 120.f);
        size_t found = 0, seen = 0; const int calls = 200;
        auto a = Clock::now(); for (int i = 0; i < calls; i++) found += parts.around({float(i % 60) - 30, .5f, -60}, 4).size(); const double scan = since(a) / calls;
        a = Clock::now(); for (int i = 0; i < calls; i++) sim.filled({float(i % 60) - 30, .5f, -60}, {8, 8, 8}, SIZE_MAX, false, [&](size_t) { seen++; return false; }); const double tree = since(a) / calls;
        a = Clock::now(); size_t named = 0; for (int i = 0; i < calls; i++) named += parts.find("Box499").size(); const double byName = since(a) / calls;
        printf("search n=%d: around %.4f ms (%.1f found)  physics broad phase %.4f ms (%.1f candidates)  find(name) %.4f ms\n", n, scan, double(found) / calls, tree, double(seen) / calls, byName);
    }
    for (int n : {100, 400, 1600}) for (bool together : {true, false}) {
        Level l{.objects = {floorOf(400)}};
        for (int k = 0; k < n; k++) l.objects.push_back(thing("Aura" + std::to_string(k), {float(k % 40) * 5 - 100, .5f, float(k / 40) * 5 - 100}, {1, 1, 1}, Body::Fixed, {{"AuraComponent", {{"who", 1}, {"every", together ? .5f : .5f + .0004f * (k % 60)}}}}));
        run(together ? "auras, same phase" : "auras, spread", n, l, 1200, 600);
    }
}
