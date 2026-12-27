#include <algorithm>
#include <bx/math.h>
#include <engine/flat.hpp>
#include <engine/math.hpp>
#include <set>
#include <sstream>
namespace engine {
// Two of these for a cell. Without the quote and the backslash, which a level file would double.
static constexpr std::string_view digits = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+-";
TileMap::TileMap(const std::string& text) {
    if (text.empty())
        return;
    int start = 0;
    if (sscanf(text.c_str(), "%d %d %d %d %n", &left, &bottom, &width, &height, &start) != 4 || width < 1 || height < 1 || width > most || height > most / width ||
        std::max(std::abs(left), std::abs(bottom)) > most || text.size() != size_t(start) + size_t(width) * height * 2)
        throw std::runtime_error("Invalid tile map");
    cells.resize(size_t(width) * height);
    for (size_t i = 0; i < cells.size(); i++) {
        const auto a = digits.find(text[start + i * 2]), b = digits.find(text[start + i * 2 + 1]);
        if (a == digits.npos || b == digits.npos)
            throw std::runtime_error("Invalid tile map");
        cells[i] = uint16_t(a * 64 + b);
    }
}
std::string TileMap::text() const {
    int x0 = width, x1 = -1, y0 = height, y1 = -1;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            if (cells[size_t(y) * width + x])
                x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    if (x1 < 0)
        return {};
    auto out = std::format("{} {} {} {} ", left + x0, bottom + y0, x1 - x0 + 1, y1 - y0 + 1);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            const int c = cells[size_t(y) * width + x];
            out += digits[c / 64], out += digits[c % 64];
        }
    return out;
}
int TileMap::at(int x, int y) const {
    x -= left, y -= bottom;
    return x < 0 || y < 0 || x >= width || y >= height ? 0 : cells[size_t(y) * width + x];
}
void TileMap::set(int x, int y, int tile) {
    if (tile < 0 || tile >= kinds)
        throw std::invalid_argument("A map cannot hold the last picture of a sheet with 64 x 64");
    if (x < left || y < bottom || x >= left + width || y >= bottom + height) {
        if (!tile)
            return;
        const bool empty = cells.empty();
        TileMap next;
        next.left = empty ? x : std::min(left, x), next.bottom = empty ? y : std::min(bottom, y);
        const int64_t wide = int64_t(empty ? x + 1 : std::max(left + width, x + 1)) - next.left, high = int64_t(empty ? y + 1 : std::max(bottom + height, y + 1)) - next.bottom;
        if (wide > most || high > most || wide * high > most || std::max(std::abs(next.left), std::abs(next.bottom)) > most)
            throw std::runtime_error("This tile map gets too large. Use another Tiles object for places far away.");
        next.width = int(wide), next.height = int(high);
        next.cells.resize(size_t(wide * high));
        for (int b = 0; b < height; b++)
            std::copy_n(&cells[size_t(b) * width], width, &next.cells[size_t(b + bottom - next.bottom) * next.width + (left - next.left)]);
        *this = std::move(next);
    }
    cells[size_t(y - bottom) * width + (x - left)] = uint16_t(tile);
}
// tile: its picture, from 0. How high the slope is at its left and right side.
static std::optional<std::pair<float, float>> slopeOf(const Component& c, int tile) {
    const std::tuple<const char*, int, float, float> all[]{{"rises", 0, 0.f, 1.f}, {"falls", 0, 1.f, 0.f}, {"gentle_rises", 0, 0.f, .5f}, {"gentle_rises", 1, .5f, 1.f}, {"gentle_falls", 0, 1.f, .5f}, {"gentle_falls", 1, .5f, 0.f}};
    for (auto [field, next, left, right] : all)
        if (const int first = int(valueOf(c, field, -1)); first >= 0 && tile == first + next)
            return std::pair{left, right};
    return {};
}
void TileMap::fitEdges(const Component& c) {
    const int columns = int(valueOf(c, "columns", 1)), first = int(valueOf(c, "edges", -1));
    if (first < 0 || first % columns + 3 > columns || first + 2 * columns + 3 >= kinds)
        return;
    int inner = int(valueOf(c, "corners", -1)); // 2 x 2 pictures around a hole.
    if (inner < 0 || inner % columns + 2 > columns || inner + columns + 2 >= kinds)
        inner = -1;
    auto block = [&](int tile, int from, int size) {
        const int x = tile % columns - from % columns, y = tile / columns - from / columns;
        return tile >= 0 && from >= 0 && x >= 0 && x < size && y >= 0 && y < size;
    };
    auto within = [&](int tile) { return block(tile, first, 3) || block(tile, inner, 2); };
    auto same = [&](int x, int y) { // Which picture of the block it has does not matter, so the order of the cells does not either.
        const int tile = at(x, y) - 1;
        return within(tile) || slopeOf(c, tile);
    };
    for (int y = bottom; y < bottom + height; y++)
        for (int x = left; x < left + width; x++) {
            const int tile = at(x, y) - 1;
            if (!within(tile) || slopeOf(c, tile))
                continue;
            const bool l = same(x - 1, y), r = same(x + 1, y), up = same(x, y + 1), down = same(x, y - 1);
            int picture = first + (l == r ? 1 : l ? 2 : 0) + (!up ? 0 : down ? 1 : 2) * columns;
            if (inner >= 0 && l && r && up && down) // shortcut: with two open corners it shows one of them, which only happens in ground one tile wide; a full set has 47 pictures.
                for (int k = 0; k < 4; k++)
                    if (!same(x + (k % 2 ? -1 : 1), y + (k / 2 ? 1 : -1))) {
                        picture = inner + k % 2 + k / 2 * columns;
                        break;
                    }
            cells[size_t(y - bottom) * width + (x - left)] = uint16_t(picture + 1);
        }
}
std::vector<TileMap::Box> TileMap::boxes() const {
    std::vector<Box> out;
    std::vector<bool> done(cells.size());
    auto open = [&](int x, int y) { return cells[size_t(y) * width + x] && !done[size_t(y) * width + x]; };
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            if (!open(x, y))
                continue;
            int wide = 1, high = 1;
            while (x + wide < width && open(x + wide, y))
                wide++;
            auto row = [&](int b) {
                for (int a = x; a < x + wide; a++)
                    if (!open(a, b))
                        return false;
                return true;
            };
            while (y + high < height && row(y + high))
                high++;
            for (int b = y; b < y + high; b++)
                std::fill_n(done.begin() + ptrdiff_t(b) * width + x, wide, true);
            out.push_back({left + x, bottom + y, wide, high});
        }
    return out;
}
std::vector<Vec3> SolidTiles::Slope::corners() const {
    std::vector<Vec3> out{{float(x), float(y), 0}, {x + 1.f, float(y), 0}};
    if (right > 0)
        out.push_back({x + 1.f, y + right, 0});
    if (left > 0)
        out.push_back({float(x), y + left, 0});
    return out;
}
SolidTiles::SolidTiles(const Component& c) {
    TileMap map(c.text);
    if (std::ranges::any_of(std::array{"rises", "falls", "gentle_rises", "gentle_falls"}, [&](auto field) { return valueOf(c, field, -1) >= 0; }))
        for (int y = map.bottom; y < map.bottom + map.height; y++)
            for (int x = map.left; x < map.left + map.width; x++)
                if (auto slope = slopeOf(c, map.at(x, y) - 1))
                    slopes.push_back({x, y, slope->first, slope->second}), map.set(x, y, 0);
    boxes = map.boxes();
}
const Component* findComponent(const Object& o, const char* type) {
    for (auto& c : o.components)
        if (c.type == type)
            return &c;
    return nullptr;
}
const Component* findPicture(const Object& o) {
    if (o.components.empty()) // Most objects.
        return nullptr;
    auto* tiles = findComponent(o, "Tiles");
    return tiles ? tiles : findComponent(o, "Sprite");
}
float valueOf(const Component& c, const char* field, float otherwise) {
    auto it = c.values.find(field);
    return it == c.values.end() ? otherwise : it->second;
}
float overFeet(const Object& o, const Component& c, Plane plane) { return (plane == Plane::Above ? valueOf(c, "height", 1) : o.transform.scale.y) / 2; }
static Vec3 axis(const Matrix& m, int k) { return {m.m[k * 4], m.m[k * 4 + 1], m.m[k * 4 + 2]}; }
std::vector<Sprites> sprites(const Level& level, std::span<const Matrix> poses, const Camera& camera, float aspect, const std::set<size_t>& hidden) {
    std::vector<Sprites> out;
    std::vector<bool> shown(level.objects.size());
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        shown[i] = o.visible && !hidden.contains(i) && (o.parent < 0 || shown[o.parent]);
        auto* c = shown[i] ? findPicture(o) : nullptr;
        if (!c)
            continue;
        auto get = [&](const char* name, float otherwise) { return valueOf(*c, name, otherwise); };
        Sprites s{o.material.texture, o.material.color, get("opacity", 1), int(get("layer", 0)), get("smooth", 0) > 0, {}};
        const int columns = std::max(1, int(get("columns", 1))), rows = std::max(1, int(get("rows", 1)));
        const float w = 1.f / columns, h = 1.f / rows;
        auto place = [&](int frame, float* rect) {
            frame = std::clamp(frame, 0, columns * rows - 1);
            const float r[]{(frame % columns) * w, (frame / columns) * h, w, h};
            std::copy(r, r + 4, rect);
        };
        const auto &m = poses[i];
        const Vec3 at = axis(m, 3), right = axis(m, 0), up = axis(m, 1);
        if (c->type == "Sprite") {
            Sprites::One one{at, right, up, {}};
            place(int(get("frame", 0)), one.rect);
            if (columns * rows == 1) {
                one.rect[2] = std::max(1.f, get("repeat_x", 1)), one.rect[3] = std::max(1.f, get("repeat_y", 1));
                one.right = right * one.rect[2], one.up = up * one.rect[3];
            }
            if (get("flip_x", 0) > 0)
                one.rect[0] += one.rect[2], one.rect[2] *= -1;
            if (get("flip_y", 0) > 0)
                one.rect[1] += one.rect[3], one.rect[3] *= -1;
            s.all.push_back(one);
        } else {
            const TileMap map(c->text); // shortcut: read in each frame, 0.1 ms for 100,000 cells; keep it when maps get larger.
            int x0 = map.left, x1 = map.left + map.width, y0 = map.bottom, y1 = map.bottom + map.height;
            if (camera.ortho > 0) { // The corners of the view, in cells.
                Matrix inverse;
                bx::mtxInverse(inverse.m, m.m);
                bx::Vec3 low{1e9f, 1e9f, 0}, high{-1e9f, -1e9f, 0};
                for (float a : {-.5f, .5f})
                    for (float b : {-.5f, .5f}) {
                        auto p = bx::mul(bx::Vec3{camera.target.x + a * camera.ortho * aspect, camera.target.y + b * camera.ortho, at.z}, inverse.m);
                        low = bx::min(low, p), high = bx::max(high, p);
                    }
                auto cell = [](float v) { return int(std::floor(std::clamp(v, -1e8f, 1e8f))); };
                x0 = std::max(x0, cell(low.x)), x1 = std::min(x1, cell(high.x) + 1), y0 = std::max(y0, cell(low.y)), y1 = std::min(y1, cell(high.y) + 1);
            }
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++)
                    if (int tile = map.at(x, y)) {
                        Sprites::One one{at + right * (x + .5f) + up * (y + .5f), right, up, {}};
                        place(tile - 1, one.rect);
                        s.all.push_back(one);
                    }
        }
        if (!s.all.empty() && s.opacity > 0)
            out.push_back(std::move(s));
    }
    return out;
}
std::optional<float> hitPicture(const Object& o, const Component& c, Vec3 origin, Vec3 direction) {
    if (std::abs(direction.z) < 1e-6f)
        return {};
    const float t = -origin.z / direction.z, x = origin.x + direction.x * t, y = origin.y + direction.y * t;
    if (t <= 0)
        return {};
    if (c.type == "Tiles")
        return std::max(std::abs(x), std::abs(y)) < TileMap::most * 2.f && TileMap(c.text).at(int(std::floor(x)), int(std::floor(y))) ? std::optional(t) : std::nullopt;
    const bool sheet = valueOf(c, "columns", 1) * valueOf(c, "rows", 1) > 1;
    return std::abs(x) <= (sheet ? .5f : .5f * valueOf(c, "repeat_x", 1)) && std::abs(y) <= (sheet ? .5f : .5f * valueOf(c, "repeat_y", 1)) ? std::optional(t) : std::nullopt;
}
// From Cocos2d-x, AutoPolygon::marchSquare, getSquareValue and rdp, MIT, (c) Ricardo Quesada, cocos2d-x.org, Zynga, Chukong and Xiamen Yaji. See Docs/Borrowed-code.md.
using Outline = std::vector<std::array<int, 2>>;
static Outline around(const std::vector<uint8_t>& solid, int width, int height, int x, int y) { // From the upper left corner of its first pixel.
    const int fromX = x, fromY = y;
    std::set<int> been9, been6; // Where two pixels touch by a corner only, the second time goes the other way.
    Outline out;
    int wasX = 0, wasY = 0;
    do {
        auto full = [&](int a, int b) { return a >= 0 && b >= 0 && a < width && b < height && solid[size_t(b) * size_t(width) + size_t(a)]; };
        int stepX = 0, stepY = 0;
        switch (full(x - 1, y - 1) + 2 * full(x, y - 1) + 4 * full(x - 1, y) + 8 * full(x, y)) {
        case 1: case 5: case 13: stepY = -1; break;
        case 8: case 10: case 11: stepY = 1; break;
        case 4: case 12: case 14: stepX = -1; break;
        case 2: case 3: case 7: stepX = 1; break;
        case 9: stepY = been9.insert(y * (width + 1) + x).second ? -1 : 1; break;
        case 6: stepX = been6.insert(y * (width + 1) + x).second ? 1 : -1; break;
        default: return {};
        }
        x += stepX, y += stepY;
        if (stepX == wasX && stepY == wasY)
            out.back() = {x, y};
        else
            out.push_back({x, y});
        wasX = stepX, wasY = stepY;
    } while (x != fromX || y != fromY);
    return out;
}
static void simplify(const Outline& all, size_t from, size_t to, float most, Outline& out) { // Adds the points after from, up to to.
    const float ax = float(all[from][0]), ay = float(all[from][1]), wx = float(all[to][0]) - ax, wy = float(all[to][1]) - ay, whole = wx * wx + wy * wy;
    size_t far_ = from;
    float worst = most;
    for (size_t i = from + 1; i < to; i++) {
        const float px = float(all[i][0]) - ax, py = float(all[i][1]) - ay, t = whole > 0 ? std::clamp((px * wx + py * wy) / whole, 0.f, 1.f) : 0;
        if (const float away = std::hypot(px - wx * t, py - wy * t); away > worst)
            worst = away, far_ = i;
    }
    if (far_ == from)
        return out.push_back(all[to]);
    simplify(all, from, far_, most, out), simplify(all, far_, to, most, out);
}
std::vector<std::vector<Vec3>> pictureOutlines(const Object& o) {
    std::vector<std::vector<Vec3>> out;
    auto* c = findPicture(o);
    if (!c || c->type != "Sprite" || o.material.texture.empty())
        return out;
    const int columns = std::max(1, int(valueOf(*c, "columns", 1))), rows = std::max(1, int(valueOf(*c, "rows", 1)));
    if (columns * rows == 1 && std::max(valueOf(*c, "repeat_x", 1), valueOf(*c, "repeat_y", 1)) > 1)
        return out;
    Image image;
    try {
        image = readImage(o.material.texture);
    } catch (const std::exception&) { // The renderer says that it is absent.
        return out;
    }
    const int frame = std::clamp(int(valueOf(*c, "frame", 0)), 0, columns * rows - 1), width = image.width / columns, height = image.height / rows;
    std::vector<uint8_t> solid(size_t(width) * size_t(height));
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            solid[size_t(y) * size_t(width) + size_t(x)] = image.pixels[(size_t(frame / columns * height + y) * size_t(image.width) + size_t(frame % columns * width + x)) * 4 + 3] > 127;
    const float right = valueOf(*c, "flip_x", 0) > 0 ? -1.f : 1.f, up = valueOf(*c, "flip_y", 0) > 0 ? -1.f : 1.f;
    std::vector<size_t> next;
    for (size_t i = 0; i < solid.size(); i++) {
        if (!solid[i])
            continue;
        const auto all = around(solid, width, height, int(i) % width, int(i) / width);
        Outline few;
        if (all.size() > 3)
            simplify(all, 0, all.size() - 1, 1, few), few.push_back(all[0]);
        if (few.size() > 2) {
            auto& points = out.emplace_back();
            for (auto& [x, y] : few)
                points.push_back({(float(x) / float(width) - .5f) * right, (.5f - float(y) / float(height)) * up, 0});
            if (right * up < 0)
                std::ranges::reverse(points);
        }
        solid[i] = 0, next = {i}; // This part is done.
        while (!next.empty()) {
            const auto at = next.back();
            next.pop_back();
            const auto x = at % size_t(width);
            for (auto [there, to] : {std::pair{x > 0, at - 1}, {x + 1 < size_t(width), at + 1}, {at >= size_t(width), at - size_t(width)}, {at + size_t(width) < solid.size(), at + size_t(width)}})
                if (there && solid[to])
                    solid[to] = 0, next.push_back(to);
        }
    }
    return out;
}
Level flatLevel(Plane plane) {
    Level level;
    level.plane = plane, level.shadows = false, level.sun = {.3f, .6f, -1}, level.lights.clear();
    return level;
}
FlatPlayer::FlatPlayer(const Level& level) : plane(level.plane) {
    static const Component none{"Player2D"};
    const Component* c = &none;
    const auto poses = level.matrices();
    bottom = 0;
    for (size_t i = 0; i < level.objects.size(); i++) {
        auto& o = level.objects[i];
        if (auto* found = findComponent(o, "Player2D"); found && c == &none)
            c = found;
        auto low = poses[i].m[13];
        if (auto* tiles = findComponent(o, "Tiles"))
            low += TileMap(tiles->text).bottom * o.transform.scale.y;
        bottom = std::min(bottom, low);
    }
    bottom -= 15;
    auto get = [&](const char* name, float otherwise) { return valueOf(*c, name, otherwise); };
    speed = get("speed", 6), run = get("run", 1.5f), jump = get("jump", 3.3f), gravity = get("gravity", 40), jumps = int(get("jumps", 1));
    width = get("width", .7f), height = get("height", 1);
}
void FlatPlayer::enter(std::optional<Character>& body, Physics& physics, Vec3 feet) const { body.emplace(physics, feet, width / 2, height, true); }
Vec3 FlatPlayer::walk(Character& body, Vec3 velocity, float side, float ahead, bool fast, bool jumped, bool held, float dt) {
    const auto from = body.feet();
    const float most = speed * (fast ? run : 1);
    Vec3 v = velocity;
    if (plane == Plane::Above) {
        Vec3 wish{side, ahead, 0};
        if (length(wish) > 1)
            wish = unit(wish);
        v = mix(velocity, wish * most, approach(18, dt));
        body.move(v, dt, false);
    } else {
        const bool ground = body.grounded() && velocity.y <= .01f;
        thrown &= velocity.y > 0;
        // A jump just after the edge, and one that was asked for just before the ground, count too.
        late = ground ? .1f : late - dt, early = jumped ? .12f : early - dt;
        if (ground)
            left = jumps;
        else if (late <= 0)
            left = std::min(left, jumps - 1);
        v.x += (std::clamp(side, -1.f, 1.f) * most - v.x) * approach(ground ? 16.f : 9.f, dt), v.z = 0;
        v.y = ground ? 0 : std::max(velocity.y - gravity * (velocity.y > 0 && !held && !thrown ? 2.5f : 1) * dt, -30.f);
        bool stick = ground;
        if (early > 0 && ground && ahead < -.5f && body.drop())
            early = late = 0, stick = false;
        else if (early > 0 && left > 0)
            v.y = std::sqrt(2 * gravity * jump), early = late = 0, left--, stick = false;
        const auto up = body.floorNormal(); // Along a slope: as fast as on level ground, and over the edge of the next tile.
        body.move(v + (stick ? body.floorVelocity() + Vec3{0, -v.x * up.x / up.y, 0} : Vec3{}), dt, stick);
        if (v.y > 0 && body.feet().y - from.y < v.y * dt / 2)
            v.y = 0; // The head hit a roof: fall now.
    }
    if (auto at = body.feet(); at.z != from.z)
        body.place({at.x, at.y, from.z});
    v.z = 0;
    return v;
}
namespace {
using Needs = ComponentType::Needs;
struct Sprite : Behaviour {
    bool face, mirrored;
    Vec3 last;
    explicit Sprite(const Component& c) : face(c.values.at("face") > 0), mirrored(c.values.at("flip_x") > 0) {}
    void start() override { last = world->position(self); }
    void update(float dt) override {
        const auto at = world->position(self);
        const float way = (at.x - std::exchange(last, at).x) / dt;
        if (face && std::abs(way) > .3f)
            world->set(self, "Sprite", "flip_x", mirrored != (way < 0));
    }
};
struct Tiles : Behaviour {
    explicit Tiles(const Component& c) { TileMap(c.text); } // Reports a bad map.
};
struct OneWay : Behaviour { // Character and Physics ask for it by its name.
    explicit OneWay(const Component&) {}
};
struct SpriteAnimation : Behaviour {
    enum When { Always, Stands, Moves, Rises, Falls, Channel };
    int first, last, when, channel, shown = -1;
    float speed, time = 0;
    int loop;
    bool was = false;
    Vec3 before;
    explicit SpriteAnimation(const Component& c)
        : first(int(c.values.at("first"))), last(std::max(first, int(c.values.at("last")))), when(int(c.values.at("when"))), channel(int(c.values.at("channel"))),
          speed(c.values.at("speed")), loop(int(c.values.at("loop"))) {}
    void start() override {
        if (!findComponent(world->object(self), "Sprite"))
            throw std::runtime_error("it needs a Sprite on the same object");
        before = world->position(self);
    }
    void update(float dt) override {
        const auto now_ = world->position(self);
        const auto v = (now_ - std::exchange(before, now_)) * (1 / dt);
        auto* walker = world->walkerOf(self);
        const bool above = world->plane() == Plane::Above, air = !above && (walker ? !walker->grounded() : std::abs(v.y) > .5f);
        const bool moves = std::hypot(v.x, above ? v.y : 0) > .3f;
        const int now = air ? v.y > 0 ? Rises : Falls : moves ? Moves : Stands;
        const bool on = when == Always || (when == Channel ? channel && world->on(channel) : now == when);
        if (!on) {
            was = false, shown = -1;
            return;
        }
        if (!std::exchange(was, true))
            time = 0;
        const int step = int(time * speed), count = last - first + 1, round = std::max(1, 2 * count - 2), at = step % round;
        const int frame = first + (loop == 2 ? at < count ? at : round - at : loop ? step % count : std::min(step, count - 1));
        time += dt;
        if (std::exchange(shown, frame) != frame)
            world->set(self, "Sprite", "frame", float(frame));
    }
    std::vector<float> save() const override { return {time, float(was)}; }
    void load(const std::vector<float>& v) override { time = v.at(0), was = v.at(1) > 0; }
};
struct Player2D : Behaviour {
    Component own;
    explicit Player2D(const Component& c) : own(c) {}
    void start() override {
        if (world->plane() == Plane::None)
            throw std::runtime_error("it needs a 2D level. Choose one below Scene in the Inspector.");
        if (auto& o = world->object(self); o.body != Body::None || o.parent >= 0)
            throw std::runtime_error("it must have no body and no parent. The player has a body of its own.");
        world->follow(self, 0, 0);
    }
    void update(float) override {
        if (auto* walker = world->walkerOf(self); walker && !world->acts(self)) {
            auto& t = world->object(self).transform;
            const auto feet = walker->feet();
            world->move(self, {feet.x, feet.y + overFeet(world->object(self), own, world->plane()), t.position.z}, t.rotation);
        }
    }
};
struct Camera2D : Behaviour {
    FlatView view;
    Vec3 offset, part, spot; // The spot is where the view goes. With a box, it stays until the object leaves the box.
    float smooth, size;
    int way;
    bool all;
    explicit Camera2D(const Component& c) {
        auto get = [&](const char* name) { return c.values.at(name); };
        view = {{}, get("size"), get("left"), get("right"), get("bottom"), get("top"), {get("red"), get("green"), get("blue")}, get("light")};
        offset = {get("offset_x"), get("offset_y"), 0}, smooth = get("smooth"), size = view.size, all = get("everyone") > 0;
        way = int(get("way")), part = {get("part_x"), get("part_y"), 0};
    }
    // From olcUTIL_Camera2D.h 1.01, EdgeMove, FixedScreens and SlideScreens, OLC-3 license, Copyright 2018 - 2025 OneLoneCoder.com.
    // Changed: screens start at the edges of the level and go below 0 too. See Docs/Borrowed-code.md.
    Vec3 target(Vec3 to) const {
        if (way == 1) {
            const Vec3 most{part.x > 0 ? part.x : size / 4, part.y > 0 ? part.y : size / 4, 0}, over = to - spot;
            Vec3 at = spot;
            if (over.x > most.x) at.x += over.x - most.x;
            if (over.x < -most.x) at.x += over.x + most.x;
            if (over.y > most.y) at.y += over.y - most.y;
            if (over.y < -most.y) at.y += over.y + most.y;
            return at;
        }
        if (way == 2) {
            const Vec3 screen{part.x > 0 ? part.x : size * 16 / 9, part.y > 0 ? part.y : size, 0}, from{view.right > view.left ? view.left : 0, view.top > view.bottom ? view.bottom : 0, 0};
            return {(std::floor((to.x - from.x) / screen.x) + .5f) * screen.x + from.x, (std::floor((to.y - from.y) / screen.y) + .5f) * screen.y + from.y, 0};
        }
        return to;
    }
    void start() override {
        spot = world->position(self) + offset;
        view.at = spot = target(spot), world->look(view);
    }
    void update(float dt) override {
        auto to = world->position(self);
        float high = size;
        if (const auto who = world->players(); all && who.size() > 1) {
            Vec3 low = who[0], top = who[0];
            for (auto& p : who)
                low = {std::min(low.x, p.x), std::min(low.y, p.y), 0}, top = {std::max(top.x, p.x), std::max(top.y, p.y), 0};
            to = (low + top) * .5f;
            high = std::clamp(std::max(top.y - low.y, (top.x - low.x) * 9 / 16) + size / 2, size, 500.f); // For a picture of 16 to 9. A quarter of the usual size stays free on each side.
        }
        const float step = smooth > 0 ? approach(1 / smooth, dt) : 1.f;
        spot = target(to + offset);
        view.at = mix(view.at, spot, step), view.size += (high - view.size) * step;
        world->look(view);
    }
    std::vector<float> save() const override { return {view.at.x, view.at.y}; }
    void load(const std::vector<float>& v) override { view.at.x = v.at(0), view.at.y = v.at(1), spot = view.at, world->look(view); }
};
struct Parallax : Behaviour {
    float x, y;
    Vec3 base;
    explicit Parallax(const Component& c) : x(c.values.at("x")), y(c.values.at("y")) {}
    void start() override {
        if (world->object(self).parent >= 0)
            throw std::runtime_error("it must have no parent");
        base = world->object(self).transform.position;
    }
    void update(float) override {
        const auto eye = world->look().centre(16 / 9.f); // One shape of window, so that each player has the same places.
        world->move(self, {base.x + (eye.x - base.x) * x, base.y + (eye.y - base.y) * y, base.z}, world->object(self).transform.rotation);
    }
};
} // namespace
Vec3 FlatView::centre(float aspect) const {
    auto within = [](float v, float low, float high, float half) {
        return high <= low ? v : high - low <= 2 * half ? (low + high) / 2 : std::clamp(v, low + half, high - half);
    };
    return {within(at.x, left, right, size * aspect / 2), within(at.y, bottom, top, size / 2), 0};
}
void FlatView::paint(Camera& camera) const {
    camera.light = light, camera.clear = 255;
    for (int k = 0; k < 3; k++) // The pictures are lit in linear light, and this color is not.
        camera.clear |= uint32_t(std::lround(std::clamp((&back.r)[k], 0.f, 1.f) * std::pow(light, 1 / 2.2f) * 255)) << (24 - 8 * k);
}
std::vector<ComponentType> flatTypes() {
    const ComponentType::Field layer{"layer", 0, -50, 50, true, "Higher ones cover lower ones. The player has 0."}, columns{"columns", 1, 1, 64, true, "Pictures next to each other on the sheet"},
        rows{"rows", 1, 1, 64, true, "Rows of pictures on the sheet"}, opacity{"opacity", 1, 0, 1, false, "0: clear"},
        smooth{"smooth", 0, 0, 1, true, "On: soft, for painted pictures. Off: sharp pixels"};
    return {
        {"Sprite",
         "Shows the texture of the object as a flat picture, with clear parts and in its own colors",
         {layer, columns, rows, {"frame", 0, 0, 4095, true, "Which picture of the sheet, from the upper left"},
          {"flip_x", 0, 0, 1, true, "Mirror left and right"}, {"flip_y", 0, 0, 1, true, "Mirror up and down"},
          {"face", 0, 0, 1, true, "While it plays: mirror it when it moves left"}, opacity,
          {"repeat_x", 1, 1, 1000, true, "Copies next to each other, for a background. Not with a sheet"}, {"repeat_y", 1, 1, 1000, true, "Copies above each other"}, smooth},
         Needs::Nothing,
         makeBehaviour<Sprite>},
        {"SpriteAnimation",
         "Shows pictures of the sheet one after the other. Use one for each way that the object moves.",
         {{"first", 0, 0, 4095, true, "Its first picture"}, {"last", 3, 0, 4095, true, "Its last picture"}, {"speed", 8, 0, 60, false, "Pictures each second"},
          {"loop", 1, 0, 2, true, "Back and forth: 1 2 3 2 1, for breathing and swinging", "Once\0Again and again\0Back and forth\0"},
          {"when", 0, 0, 5, true, "When it plays", "Always\0Stands\0Moves\0Rises\0Falls\0While a channel is on\0"},
          {"channel", 0, 0, 64, true, "For: While a channel is on"}},
         Needs::Nothing,
         makeBehaviour<SpriteAnimation>},
        {"Tiles",
         "A map of square pictures from a sheet: the texture of the object. Paint it in Tools > Tiles. With a Static body all its tiles are solid.",
         {layer, columns, rows, opacity, smooth, {"rises", -1, -1, 4095, true, "The picture that is a slope up to the right. -1: none"},
          {"falls", -1, -1, 4095, true, "The picture that is a slope down to the right. -1: none"},
          {"gentle_rises", -1, -1, 4095, true, "The left one of two pictures that are one slope up to the right. -1: none"},
          {"gentle_falls", -1, -1, 4095, true, "The left one of two pictures that are one slope down to the right. -1: none"},
          {"edges", -1, -1, 4095, true, "The upper left picture of 3 x 3 that go together: painting chooses the one for each edge. -1: none"},
          {"corners", -1, -1, 4095, true, "The upper left picture of 2 x 2 around a hole: painting uses them with edges, where ground goes around a corner. -1: none"}},
         Needs::Still,
         makeBehaviour<Tiles>},
        {"OneWay",
         "The player and moving bodies come through it from below and stand on it. In a 2D level, down and jump goes down through it. For a Static body, also of Tiles",
         {},
         Needs::Solid,
         makeBehaviour<OneWay>},
        {"Player2D",
         "The player of a 2D level is this object",
         {{"speed", 6, .1f, 50, false, "Meters per second"}, {"run", 1.5f, 1, 5, false, "Times the speed while Shift is down"},
          {"jump", 3.3f, 0, 50, false, "Meters high. A short press jumps lower. From the side only"}, {"jumps", 1, 1, 5, true, "2: again in the air"},
          {"gravity", 40, 1, 200, false, "Meters per second squared. More is less floating"}, {"width", .7f, .15f, 20, false, "Of the body, in meters"},
          {"height", 1, .15f, 20, false, "Of the body, in meters"}},
         Needs::Still,
         makeBehaviour<Player2D>},
        {"Camera2D",
         "The view of a 2D level follows this object",
         {{"size", 12, 1, 500, false, "Meters from the lower to the upper edge"}, {"smooth", .12f, 0, 5, false, "Seconds that it comes behind"},
          {"offset_x", 0, -100, 100, false, "Meters"}, {"offset_y", 1, -100, 100, false, "Meters"},
          {"left", 0, -1e5f, 1e5f, false, "Edges that it does not look over. Not used while right is not more than left"}, {"right", 0, -1e5f, 1e5f, false, ""},
          {"bottom", 0, -1e5f, 1e5f, false, "Not used while top is not more than bottom"}, {"top", 0, -1e5f, 1e5f, false, ""},
          {"red", .42f, 0, 1, false, "Behind everything"}, {"green", .68f, 0, 1, false, ""}, {"blue", .92f, 0, 1, false, ""},
          {"light", 1, 0, 1, false, "1: day. Less: darker, and the objects with a Lamp shine"},
          {"everyone", 0, 0, 1, true, "With more players: it shows all of them, and more of the level when they are far apart"},
          {"way", 0, 0, 2, true, "How it follows. In a box: it stays while the object is near its middle. Screen by screen: for rooms and puzzles", "All the time\0When it leaves a box\0Screen by screen\0"},
          {"part_x", 0, 0, 1000, false, "Meters. For a box: how far the object goes from its middle. For screens: how wide one is. 0: a size that fits"},
          {"part_y", 0, 0, 1000, false, "The same for up and down"}},
         Needs::Nothing,
         makeBehaviour<Camera2D>},
        {"Parallax",
         "Moves along with the view, as if it were far away",
         {{"x", .5f, -2, 1, false, "0: stays in place. 1: goes along, like the sky"}, {"y", .5f, -2, 1, false, "The same, up and down"}},
         Needs::Still,
         makeBehaviour<Parallax>},
    };
}
} // namespace engine
