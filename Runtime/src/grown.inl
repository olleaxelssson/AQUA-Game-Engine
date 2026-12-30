// Part of Lighting::Data: the plants that cover the ground by rules, made in tiles around the camera. See cover.hpp.
static constexpr float leastReach = .35f; // The plants with the highest rank show this part of the distance. So the field gets thinner and has no edge.
struct Grown {
    std::shared_ptr<const Terrain> land;
    std::unique_ptr<Cover> rules;
    std::vector<CoverBlock> blocks, used; // What stands on the ground: now, and in the tiles.
    float tile = 0;                       // Meters.
    int density = -1;
    int x = 0, z = 0; // The tile in the middle of field.
    bool dirty = true;
    std::map<std::pair<int, int>, std::vector<CoverPlant>> tiles;
    Ground field;
    size_t made = 0;
    double growMs = 0, joinMs = 0;
};
std::map<size_t, Grown> grown; // By the terrain.
void dropCover(size_t i) {
    if (auto it = grown.find(i); it != grown.end())
        release(it->second.field), grown.erase(it);
}
// Nothing grows through a rock or a house. in: from the world to the terrain.
void blockCover(const Level& level, std::span<const Matrix> poses, size_t i, const float (&in)[16]) {
    auto& t = *level.objects[i].terrain;
    if (std::ranges::none_of(t.kinds, [](auto& k) { return k.density > 0; }))
        return dropCover(i);
    auto& g = grown[i];
    g.blocks.clear();
    for (size_t k = 0; k < level.objects.size(); k++) {
        auto& o = level.objects[k];
        if (o.body != Body::Fixed || o.trigger || o.terrain || o.model.empty())
            continue;
        auto box = bounds.find(o.model);
        if (box == bounds.end())
            continue;
        float m[16];
        bx::mtxMul(m, poses[k].m, in);
        const auto at = bx::mul(bx::Vec3{box->second.center[0], box->second.center[1], box->second.center[2]}, m);
        const float wide = std::hypot(m[0], m[2]) * box->second.extent[0], deep = std::hypot(m[8], m[10]) * box->second.extent[2];
        const float tall = std::abs(m[1]) * box->second.extent[0] + std::abs(m[5]) * box->second.extent[1] + std::abs(m[9]) * box->second.extent[2];
        if (std::abs(at.x) > t.size / 2 + wide || std::abs(at.z) > t.size / 2 + deep || std::max(wide, deep) > 60 || std::min(wide, deep) < .05f)
            continue;
        if (const float y = t.height(at.x, at.z); at.y - tall < y + .3f && at.y + tall > y + .1f)
            g.blocks.push_back({at.x, at.z, wide, deep, std::atan2(-m[2], m[0])});
    }
}
Ground* growCover(const Level& level, std::span<const Matrix> poses, size_t i, Vec3 eye) {
    const auto it = grown.find(i);
    if (it == grown.end())
        return nullptr;
    auto& g = it->second;
    auto& now = level.objects[i].terrain;
    auto& t = *now;
    const auto square = [&](const std::pair<int, int>& at) { return std::array{float(at.first) * g.tile, float(at.second) * g.tile, float(at.first + 1) * g.tile, float(at.second + 1) * g.tile}; };
    if (g.land != now) {
        auto next = std::make_unique<Cover>(now);
        if (!g.land || g.land->cells != t.cells || g.land->size != t.size || g.land->kinds != t.kinds) {
            float farthest = 0;
            for (auto& k : t.kinds)
                farthest = k.density > 0 ? std::max(farthest, k.distance) : farthest;
            g.tiles.clear(), g.tile = std::max(farthest / 10, 2.f);
        } else {
            const int row = t.cells + 1;
            auto changed = Ground::difference(t.heights, g.land->heights, row);
            changed.add(Ground::difference(t.weights, g.land->weights, row));
            if (t.holes != g.land->holes)
                changed.add(Ground::difference(t.holes, g.land->holes, row));
            if (t.cover != g.land->cover)
                changed.add(t.cover.empty() || g.land->cover.empty() ? Ground::Rect{0, 0, t.cells, t.cells} : Ground::difference(t.cover, g.land->cover, row));
            const float step = t.size / float(t.cells);
            std::erase_if(g.tiles, [&](auto& tile) {
                const auto s = square(tile.first);
                auto point = [&](float v) { return int(std::floor((v + t.size / 2) / step)); };
                return changed.meets(point(s[0]) - 1, point(s[1]) - 1, point(s[2]) + 2, point(s[3]) + 2) || next->shadesChanged(*g.rules, s[0], s[1], s[2], s[3]);
            });
        }
        g.rules = std::move(next), g.land = now, g.dirty = true;
    }
    if (g.used != g.blocks) {
        for (auto* pair : {&g.used, &g.blocks})
            for (auto& b : *pair)
                if (auto& other = pair == &g.used ? g.blocks : g.used; std::ranges::find(other, b) == other.end())
                    std::erase_if(g.tiles, [&](auto& tile) {
                        const auto s = square(tile.first);
                        const float r = std::max(b.wide, b.deep) + 1;
                        return b.x + r > s[0] && b.x - r < s[2] && b.z + r > s[1] && b.z - r < s[3];
                    });
        g.used = g.blocks, g.dirty = true;
    }
    if (g.density != grass.density)
        g.density = grass.density, g.dirty = true;
    float in[16];
    bx::mtxInverse(in, poses[i].m);
    const auto at = bx::mul(vec(eye), in);
    const int cx = int(std::floor(at.x / g.tile)), cz = int(std::floor(at.z / g.tile));
    constexpr int half = 12; // 24 x 24 tiles, as many as cs_plants.sc knows squares.
    const int sides = int(std::ceil(t.size / 2 / g.tile));
    std::vector<std::pair<float, std::pair<int, int>>> missing;
    size_t wanted_ = 0;
    for (int z = std::max(cz - half, -sides); z < std::min(cz + half, sides); z++)
        for (int x = std::max(cx - half, -sides); x < std::min(cx + half, sides); x++) {
            const auto s = square({x, z});
            const float away = std::hypot(std::max({s[0] - at.x, at.x - s[2], 0.f}), std::max({s[1] - at.z, at.z - s[3], 0.f}));
            if (away > g.tile * 11)
                continue;
            wanted_++;
            if (!g.tiles.contains({x, z}))
                missing.push_back({away, {x, z}});
        }
    if (!missing.empty()) {
        std::ranges::sort(missing);
        const auto start = Clock::now();
        auto make = [&](const std::pair<int, int>& tile) {
            std::vector<CoverPlant> out;
            const auto s = square(tile);
            std::vector<CoverBlock> near;
            for (auto& b : g.used)
                if (const float r = std::max(b.wide, b.deep) + 1; b.x + r > s[0] && b.x - r < s[2] && b.z + r > s[1] && b.z - r < s[3])
                    near.push_back(b);
            for (size_t k = 0; k < t.kinds.size(); k++)
                g.rules->grow(int(k), s[0], s[1], s[2], s[3], near, out);
            return out;
        };
        if (missing.size() * 3 > wanted_) { // Another place: all at once.
            std::vector<std::vector<CoverPlant>> all(missing.size());
            eachAtOnce(missing.size(), [&](size_t k) { all[k] = make(missing[k].second); });
            for (size_t k = 0; k < all.size(); k++)
                g.tiles[missing[k].second] = std::move(all[k]);
            g.made += all.size(), missing.clear();
        } else { // On a walk they come before they show, a few in each picture.
            size_t k = 0;
            for (; k < missing.size() && (!k || elapsed(start) < 1); k++)
                g.tiles[missing[k].second] = make(missing[k].second);
            g.made += k, missing.erase(missing.begin(), missing.begin() + ptrdiff_t(k));
        }
        g.growMs = elapsed(start);
    }
    if (missing.empty() && (g.dirty || std::max(std::abs(cx - g.x), std::abs(cz - g.z)) > 1)) {
        ENGINE_PROFILE("Join the cover");
        const auto start = Clock::now();
        std::erase_if(g.tiles, [&](auto& tile) { return std::abs(tile.first.first - cx) > half + 2 || std::abs(tile.first.second - cz) > half + 2; });
        auto& f = g.field;
        f.byRules = true, f.shown = now, f.roots.clear(), f.squares.clear(), f.sizes.fill({INFINITY, 0});
        if (bgfx::isValid(f.card))
            bgfx::destroy(f.card), f.card = BGFX_INVALID_HANDLE;
        for (auto& [where, plants] : g.tiles) {
            if (where.first < cx - half || where.first >= cx + half || where.second < cz - half || where.second >= cz + half)
                continue;
            const auto from = f.roots.size();
            std::array<uint32_t, Terrain::mostKinds> many{};
            bx::Vec3 lo{INFINITY, INFINITY, INFINITY}, hi{-INFINITY, -INFINITY, -INFINITY};
            for (auto& p : plants) {
                if (p.rank * 100 >= float(g.density) || !(p.size > 0))
                    continue;
                auto& size = f.sizes[size_t(p.kind)];
                many[size_t(p.kind)]++, size = {std::min(size.first, p.size), std::max(size.second, p.size)};
                // The rank counts among those that the density leaves, so half of them are seen as far as all were.
                f.roots.push_back({{p.x, t.height(p.x, p.z), p.z}, p.turn, p.size, p.kind, 0, 1 - (1 - leastReach) * std::min(p.rank * 100 / float(g.density), 1.f)});
                lo = bx::min(lo, vec(f.roots.back().at)), hi = bx::max(hi, vec(f.roots.back().at));
            }
            if (f.roots.size() > from)
                f.squares.push_back({uint32_t(from), uint32_t(f.roots.size() - from), bx::mul(bx::add(lo, hi), .5f), bx::length(bx::sub(hi, lo)) / 2, many});
        }
        g.x = cx, g.z = cz, g.dirty = false, g.joinMs = elapsed(start);
    }
    return &g.field;
}
