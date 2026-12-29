#include "check.hpp"
#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <engine/brain.hpp>
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }
struct Snap { size_t step = SIZE_MAX; std::vector<Vec3> at, went; std::unordered_map<uint64_t, std::vector<size_t>> cells; } snap;
static size_t now = 0; static int kind = 0; static std::vector<size_t> members;
static uint64_t key(int x, int z) { return uint64_t(uint32_t(x)) << 32 | uint32_t(z); }
struct Flock : Behaviour { // Same rules as FlockingComponent. kind 1: shared snapshot. 2: snapshot and grid of cells of 4 m.
    float speed = 4, sees = 4, radius = 12; Vec3 home, way;
    explicit Flock(const Component&) {}
    void start() override { home = world->position(self); const float turn = float(self) * 2.4f; way = {std::sin(turn), 0, std::cos(turn)}; }
    void update(float dt) override {
        if (snap.step != now) {
            snap.step = now, snap.cells.clear(); const bool first = snap.at.empty(); snap.at.resize(world->size()), snap.went.resize(world->size());
            for (auto i : members) { const auto p = world->position(i); snap.went[i] = first ? Vec3{} : p - snap.at[i], snap.at[i] = p; if (kind == 2) snap.cells[key(int(std::floor(p.x / 4)), int(std::floor(p.z / 4)))].push_back(i); }
        }
        auto t = world->object(self).transform; Vec3 apart, along, middle; float count = 0;
        auto one = [&](size_t i) { if (i == self) return; const auto to = snap.at[i] - t.position; const float far = length(to); if (far > sees || world->hidden().contains(i)) return;
            count++, middle = middle + to, along = along + unit(snap.went[i], {0, 0, 0}); if (far < sees * .4f) apart = apart - unit(to, {0, 1, 0}) * (1 - far / (sees * .4f)); };
        if (kind == 1) for (auto i : members) one(i);
        else { const int x = int(std::floor(t.position.x / 4)), z = int(std::floor(t.position.z / 4)); for (int a = x - 1; a <= x + 1; a++) for (int b = z - 1; b <= z + 1; b++) if (auto it = snap.cells.find(key(a, b)); it != snap.cells.end()) for (auto i : it->second) one(i); }
        Vec3 want = apart * 2.5f; if (count > 0) want = want + middle * (.6f / (count * sees)) + along * (1 / count);
        const auto back = home - t.position; want = want + unit(back) * std::max(0.f, length(back) / radius - .6f) * 3;
        if (auto wall = world->physics().raycast(t.position, way, speed * .8f + .1f, 0xffff, self)) want = want + wall->normal * 4;
        way = unit(way + want * std::min(1.f, dt * 3), way), t.position = t.position + way * (speed * dt); t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 6);
        world->move(self, t.position, t.rotation);
    }
};
static Script script({"TrialFlock", "Trial", {}, ComponentType::Needs::Still, makeBehaviour<Flock>});
static Object floorOf(float w) { return thing("Floor", {0, -.5f, 0}, {w, 1, w}, Body::Fixed); }
int main() {
    for (int n : {50, 200, 400, 800}) for (int round = 0; round < 2; round++) for (int k0 = 0; k0 < 3; k0++) {
        kind = round ? 2 - k0 : k0; snap = {}; members.clear(); now = 0;
        Level l{.objects = {floorOf(400)}};
        for (int k = 0; k < n; k++) members.push_back(l.objects.size()), l.objects.push_back(thing("Bird", {float(k % 30) * 2 - 30, 10 + float(k % 7), float(k / 30) * 2 - 30}, {.3f, .3f, .3f}, Body::None, {{kind ? "TrialFlock" : "FlockingComponent"}}));
        l.validate(); Physics sim(l); Components parts(sim); std::vector<double> t;
        for (int i = 0; i < 160; i++) { now++; auto a = Clock::now(); parts.step(1 / 120.f); if (i >= 40) t.push_back(since(a)); }
        std::sort(t.begin(), t.end()); printf("flock n=%d %-22s p50 %.3f p95 %.3f ms\n", n, kind == 0 ? "shipped" : kind == 1 ? "shared positions" : "shared + grid", t[60], t[114]); fflush(stdout);
    }
    for (float hz : {60.f, 120.f}) for (float sees : {-1.f, 1.f}) {
        Level l{.objects = {floorOf(100)}};
        for (int k = 0; k < 200; k++) l.objects.push_back(thing("Man", {(k % 15 - 7) * 4.f, .9f, (k / 15 - 7) * 4.f}, {.6f, 1.8f, .6f}, Body::Fixed, {{"Team", {{"team", float(k % 2 + 3)}}}, sees > 0 ? Component{"Senses", {{"sees", sees}}} : Component{"Senses", {}}}));
        l.validate(); Physics sim(l); Components parts(sim); const int period = int(hz / 10); std::vector<double> sum(period), all;
        for (int i = 0; i < period * 60; i++) { auto a = Clock::now(); parts.step(1 / hz); if (i >= period * 10) sum[i % period] += since(a) / 50, all.push_back(since(a)); }
        printf("senses n=200 %.0f Hz sees %s: mean by step of the 0.1 s round:", hz, sees > 0 ? "1 m" : "default"); for (auto s : sum) printf(" %.2f", s); printf("\n"); fflush(stdout);
    }
}
