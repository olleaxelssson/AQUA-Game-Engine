#include <engine/component.hpp>
#include <engine/math.hpp>
#include <engine/navigation.hpp>
#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>
namespace engine {
namespace {
constexpr int sides[4][2]{{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
constexpr float diagonal = 1.41421356f;
struct Span {
    float low, high;
    bool walk;
};
// The part of a polygon where p[axis] * sign >= at * sign.
void cut(const std::vector<Vec3>& in, std::vector<Vec3>& out, bool z, float at, float sign) {
    out.clear();
    for (size_t i = 0; i < in.size(); i++) {
        auto &a = in[i], &b = in[(i + 1) % in.size()];
        const float da = ((z ? a.z : a.x) - at) * sign, db = ((z ? b.z : b.x) - at) * sign;
        if (da >= 0)
            out.push_back(a);
        if ((da > 0 && db < 0) || (da < 0 && db > 0))
            out.push_back(a + (b - a) * (da / (da - db)));
    }
}
void add(std::vector<Span>& column, Span span, float climb) {
    size_t i = 0;
    while (i < column.size() && column[i].high < span.low)
        i++;
    while (i < column.size() && column[i].low <= span.high) { // They touch: one span, and the higher floor counts.
        auto& old = column[i];
        if (std::abs(old.high - span.high) <= climb * .25f)
            span.walk |= old.walk;
        else if (old.high > span.high)
            span.walk = old.walk;
        span.low = std::min(span.low, old.low), span.high = std::max(span.high, old.high);
        column.erase(column.begin() + ptrdiff_t(i));
    }
    column.insert(column.begin() + ptrdiff_t(i), span);
}
} // namespace
WalkMap::WalkMap(const std::vector<Physics::Surface>& surfaces, const WalkSettings& s) : settings(s) {
    const Vec3 size = s.high - s.low;
    if (!(size.x > 0 && size.y > 0 && size.z > 0) || !(s.cell >= .05f) || !(s.radius >= 0) || !(s.height > 0) || !(s.climb >= 0))
        throw std::invalid_argument("Invalid walkable area");
    if (size.x / s.cell * (size.z / s.cell) > 2e6f)
        throw std::runtime_error("The walkable area has more than 2 million cells. Use larger cells, or a smaller area.");
    width = std::max(1, int(std::ceil(size.x / s.cell))), depth = std::max(1, int(std::ceil(size.z / s.cell)));
    std::vector<std::vector<Span>> columns(size_t(width) * size_t(depth));
    const float steep = std::cos(s.slope * pi / 180);
    std::vector<Vec3> triangle, row, part, spare;
    for (auto& surface : surfaces) {
        std::map<int, Span> whole; // Of a solid shape: its inside is no floor.
        for (size_t t = 0; t + 2 < surface.triangles.size(); t += 3) {
            auto *p = &surface.triangles[t];
            const auto normal = cross(p[1] - p[0], p[2] - p[0]);
            const bool walk = normal.y > steep * length(normal) && normal.y > 0;
            const auto [x0, x1] = std::minmax({p[0].x, p[1].x, p[2].x});
            const auto [z0, z1] = std::minmax({p[0].z, p[1].z, p[2].z});
            auto cellOf = [&](float v, float low, int most) { return std::clamp(int(std::floor((v - low) / s.cell)), -1, most); };
            triangle.assign(p, p + 3);
            for (int z = std::max(0, cellOf(z0, s.low.z, depth)); z <= std::min(depth - 1, cellOf(z1, s.low.z, depth)); z++) {
                const float zs = s.low.z + float(z) * s.cell;
                cut(triangle, spare, true, zs, 1), cut(spare, row, true, zs + s.cell, -1);
                if (row.empty())
                    continue;
                for (int x = std::max(0, cellOf(x0, s.low.x, width)); x <= std::min(width - 1, cellOf(x1, s.low.x, width)); x++) {
                    const float xs = s.low.x + float(x) * s.cell;
                    cut(row, spare, false, xs, 1), cut(spare, part, false, xs + s.cell, -1);
                    if (part.empty())
                        continue;
                    Span span{part[0].y, part[0].y, walk};
                    for (auto& v : part)
                        span.low = std::min(span.low, v.y), span.high = std::max(span.high, v.y);
                    if (span.low > s.high.y || span.high < s.low.y)
                        continue;
                    const int column = x + z * width;
                    if (!surface.solid)
                        add(columns[size_t(column)], span, s.climb);
                    else if (auto [it, fresh] = whole.try_emplace(column, span); !fresh) {
                        auto& w = it->second;
                        w.walk = span.high > w.high + .001f ? walk : span.high < w.high - .001f ? w.walk : w.walk || walk;
                        w.low = std::min(w.low, span.low), w.high = std::max(w.high, span.high);
                    }
                }
            }
        }
        for (auto& [column, span] : whole)
            add(columns[size_t(column)], span, s.climb);
    }
    // Floors with enough room above them.
    first.reserve(columns.size() + 1);
    for (int c = 0; c < int(columns.size()); c++) {
        first.push_back(int(cells.size()));
        auto& list = columns[size_t(c)];
        for (size_t i = 0; i < list.size(); i++) {
            const float ceiling = i + 1 < list.size() ? list[i + 1].low : 1e9f;
            if (list[i].walk && ceiling - list[i].high >= s.height && list[i].high <= s.high.y)
                cells.push_back({list[i].high, ceiling, c % width, c / width, {-1, -1, -1, -1}});
        }
    }
    first.push_back(int(cells.size()));
    auto connect = [&] {
        for (auto& c : cells)
            for (int side = 0; side < 4; side++) {
                c.next[size_t(side)] = -1;
                const int x = c.x + sides[side][0], z = c.z + sides[side][1];
                if (x < 0 || z < 0 || x >= width || z >= depth)
                    continue;
                for (int i = first[size_t(x + z * width)]; i < first[size_t(x + z * width) + 1]; i++)
                    if (std::abs(cells[size_t(i)].floor - c.floor) <= s.climb &&
                        std::min(cells[size_t(i)].ceiling, c.ceiling) - std::max(cells[size_t(i)].floor, c.floor) >= s.height)
                        c.next[size_t(side)] = i;
            }
    };
    connect();
    // Keep away from walls and edges.
    std::vector<float> far(cells.size(), 1e9f);
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    for (size_t i = 0; i < cells.size(); i++)
        if (std::count(cells[i].next.begin(), cells[i].next.end(), -1))
            queue.push({far[i] = s.cell / 2, int(i)});
    while (!queue.empty()) {
        auto [d, i] = queue.top();
        queue.pop();
        if (d > far[size_t(i)] || d >= s.radius)
            continue;
        auto reach = [&](int n, float more) {
            if (n >= 0 && d + more < far[size_t(n)])
                queue.push({far[size_t(n)] = d + more, n});
        };
        for (int side = 0; side < 4; side++)
            if (int n = cells[size_t(i)].next[size_t(side)]; n >= 0) {
                reach(n, s.cell);
                if (side < 2)
                    for (int other : {2, 3})
                        reach(cells[size_t(n)].next[size_t(other)], s.cell * diagonal);
            }
    }
    std::vector<Cell> kept;
    std::vector<int> starts;
    for (size_t c = 0; c + 1 < first.size(); c++) {
        starts.push_back(int(kept.size()));
        for (int i = first[c]; i < first[c + 1]; i++)
            if (far[size_t(i)] >= s.radius)
                kept.push_back(cells[size_t(i)]);
    }
    starts.push_back(int(kept.size()));
    cells = std::move(kept), first = std::move(starts);
    connect();
    blocks.assign(cells.size(), 0);
}
Vec3 WalkMap::center(int cell) const {
    auto& c = cells.at(size_t(cell));
    return {settings.low.x + (float(c.x) + .5f) * settings.cell, c.floor, settings.low.z + (float(c.z) + .5f) * settings.cell};
}
int WalkMap::step(int cell, int side) const {
    const int n = cells[size_t(cell)].next[size_t(side)];
    return n >= 0 && !blocks[size_t(n)] ? n : -1;
}
int WalkMap::nearest(Vec3 at, float reach) const {
    const int cx = int(std::floor((at.x - settings.low.x) / settings.cell)), cz = int(std::floor((at.z - settings.low.z) / settings.cell));
    const int most = int(std::ceil(reach / settings.cell));
    int best = -1;
    float least = reach;
    for (int z = std::max(0, cz - most); z <= std::min(depth - 1, cz + most); z++)
        for (int x = std::max(0, cx - most); x <= std::min(width - 1, cx + most); x++)
            for (int i = first[size_t(x + z * width)]; i < first[size_t(x + z * width) + 1]; i++)
                if (const float d = length(center(i) - at); !blocks[size_t(i)] && d < least)
                    least = d, best = i;
    return best;
}
template <class F> void WalkMap::inside(const Physics::Box& b, float margin, F each) {
    float x = margin, z = margin;
    for (auto& a : b.axes)
        x += std::abs(a.x), z += std::abs(a.z);
    auto cellOf = [&](float v, float low) { return std::floor((v - low) / settings.cell); };
    for (int cz = int(std::max(0.f, cellOf(b.center.z - z, settings.low.z))); cz <= int(std::min(float(depth - 1), cellOf(b.center.z + z, settings.low.z))); cz++)
        for (int cx = int(std::max(0.f, cellOf(b.center.x - x, settings.low.x))); cx <= int(std::min(float(width - 1), cellOf(b.center.x + x, settings.low.x))); cx++)
            for (int i = first[size_t(cx + cz * width)]; i < first[size_t(cx + cz * width) + 1]; i++) {
                auto p = center(i);
                p.y = std::clamp(b.center.y, p.y + .05f, p.y + settings.height); // The part of a body on this cell that is nearest.
                const auto d = p - b.center;
                bool in = true;
                for (auto& a : b.axes) {
                    const float half = std::max(length(a), 1e-4f);
                    const auto way = a * (1 / half);
                    in &= std::abs(dot(d, way)) <= half + margin * std::sqrt(std::max(0.f, 1 - way.y * way.y));
                }
                if (in)
                    each(size_t(i));
            }
}
void WalkMap::block(const Physics::Box& b, int by) {
    inside(b, settings.radius, [&](size_t i) { blocks[i] = uint16_t(blocks[i] + by); });
}
void WalkMap::cost(const Zones& zones) {
    costs.assign(zones.empty() ? 0 : cells.size(), 1);
    for (auto& [object, zone] : zones)
        inside(zone.first, 0, [&](size_t i) { costs[i] = std::max(costs[i], zone.second); });
}
bool WalkMap::straight(int from, int to, float most) const {
    int at = from;
    const int dx = cells[size_t(to)].x - cells[size_t(from)].x, dz = cells[size_t(to)].z - cells[size_t(from)].z;
    const int nx = std::abs(dx), nz = std::abs(dz), sx = dx > 0 ? 1 : 0, sz = dz > 0 ? 3 : 2;
    for (int x = 0, z = 0; x < nx || z < nz;) {
        const long long a = (1 + 2LL * x) * nz, b = (1 + 2LL * z) * nx; // Which side of the cell the line leaves first.
        if (a == b) { // A corner: both ways around it must be free.
            const int one = step(at, sx), two = step(at, sz);
            if (one < 0 || two < 0 || (at = step(one, sz)) < 0 || step(two, sx) != at)
                return false;
            x++, z++;
        } else if ((at = step(at, a < b ? sx : sz)) < 0)
            return false;
        else
            a < b ? x++ : z++;
        if (costOf(at) > most)
            return false;
    }
    return at == to;
}
Route WalkMap::route(Vec3 from, Vec3 to, const std::vector<Link>& links) const {
    const int start = nearest(from), goal = nearest(to);
    if (start < 0 || goal < 0)
        return {};
    struct Seen {
        float cost = 1e9f;
        int before = -1;
        bool link = false, done = false;
    };
    std::vector<Seen> seen(cells.size());
    const auto end = center(goal);
    auto left = [&](int i) { // Never more than the real way. Without links that has only eight directions.
        const auto d = center(i) - end;
        const float x = std::abs(d.x), z = std::abs(d.z);
        return links.empty() ? std::max(x, z) + (diagonal - 1) * std::min(x, z) : length(d);
    };
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    seen[size_t(start)].cost = 0, queue.push({left(start), start});
    int best = start;
    float least = left(start);
    while (!queue.empty()) {
        const int i = queue.top().second;
        queue.pop();
        if (std::exchange(seen[size_t(i)].done, true))
            continue;
        if (const float d = left(i); d < least)
            least = d, best = i;
        if (i == goal) {
            best = goal;
            break;
        }
        const float cost = seen[size_t(i)].cost;
        auto reach = [&](int n, bool link) {
            const float c = cost + length(center(n) - center(i)) * (link ? 1 : (costOf(n) + costOf(i)) / 2); // At least 1, so left() is never too much.
            auto& s = seen[size_t(n)];
            if (s.done || c >= s.cost)
                return;
            s.cost = c, s.before = i, s.link = link;
            queue.push({c + left(n), n});
        };
        for (int side = 0; side < 4; side++)
            if (int n = step(i, side); n >= 0) {
                reach(n, false);
                if (side < 2)
                    for (int other : {2, 3})
                        if (int corner = step(n, other), beside = step(i, other); corner >= 0 && beside >= 0 && step(beside, side) == corner)
                            reach(corner, false);
            }
        for (auto& l : links)
            if (l.from == i && !blocks[size_t(l.to)])
                reach(l.to, true);
    }
    std::vector<int> path;
    for (int i = best; i >= 0; i = seen[size_t(i)].before)
        path.push_back(i);
    std::reverse(path.begin(), path.end());
    Route out;
    out.complete = best == goal;
    out.points.push_back({center(start)});
    for (size_t i = 0; i + 1 < path.size();) { // The farthest cell in a straight line.
        size_t k = i + 1;
        const bool link = seen[size_t(path[k])].link;
        while (!link && k + 1 < path.size() && !seen[size_t(path[k + 1])].link && straight(path[i], path[k + 1], std::max(costOf(path[i]), costOf(path[k + 1]))))
            k++;
        out.points.push_back({center(path[k]), link});
        i = k;
    }
    // The exact places, when they are in their cells.
    auto exact = [&](Vec3& p, Vec3 at) {
        if (std::max(std::abs(at.x - p.x), std::abs(at.z - p.z)) <= settings.cell / 2)
            p.x = at.x, p.z = at.z;
    };
    if (out.points.size() == 1 && out.complete)
        out.points.push_back({end});
    exact(out.points.front().at, from);
    if (out.complete)
        exact(out.points.back().at, to);
    return out;
}
std::vector<std::array<Vec3, 4>> WalkMap::areas() const {
    std::vector<std::array<Vec3, 4>> out;
    const float half = settings.cell / 2;
    for (size_t i = 0; i < cells.size(); i++) {
        const int before = cells[i].next[0];
        auto joins = [&](int a, int b) { return std::abs(cells[size_t(a)].floor - cells[size_t(b)].floor) < .01f && blocked(a) == blocked(b); };
        if (blocks[i] || (before >= 0 && joins(before, int(i))))
            continue;
        int last = int(i);
        while (cells[size_t(last)].next[1] >= 0 && joins(last, cells[size_t(last)].next[1]))
            last = cells[size_t(last)].next[1];
        const auto a = center(int(i)), b = center(last);
        out.push_back({a + Vec3{-half, 0, -half}, b + Vec3{half, 0, -half}, b + Vec3{half, 0, half}, a + Vec3{-half, 0, half}});
    }
    return out;
}
void Navigation::add(size_t object, std::shared_ptr<WalkMap> map) {
    for (auto& [other, box] : boxes)
        map->block(box, 1);
    map->cost(zones);
    all[object] = std::move(map), changes++;
}
void Navigation::obstacle(size_t object, const std::optional<Physics::Box>& box) {
    auto it = boxes.find(object);
    if (box && it != boxes.end()) {
        float moved = length(box->center - it->second.center);
        for (size_t k = 0; k < 3; k++)
            moved = std::max(moved, length(box->axes[k] - it->second.axes[k]));
        if (moved < .05f)
            return;
    }
    if (!box && it == boxes.end())
        return;
    for (auto& [other, map] : all) {
        if (it != boxes.end())
            map->block(it->second, -1);
        if (box)
            map->block(*box, 1);
    }
    changes++;
    if (box)
        boxes[object] = *box;
    else
        boxes.erase(it);
}
void Navigation::link(size_t object, const std::optional<std::pair<Vec3, Vec3>>& ends, bool back) {
    auto it = ways.find(object);
    if (!ends) {
        changes += int(ways.erase(object));
        return;
    }
    if (it != ways.end() && length(it->second.from - ends->first) + length(it->second.to - ends->second) < .05f)
        return;
    ways[object] = {ends->first, ends->second, back}, changes++;
}
void Navigation::zone(size_t object, const std::optional<std::pair<Physics::Box, float>>& zone) {
    auto it = zones.find(object);
    if (!zone) {
        if (it == zones.end())
            return;
        zones.erase(it);
    } else {
        if (it != zones.end() && length(zone->first.center - it->second.first.center) < .1f)
            return;
        zones[object] = *zone;
    }
    for (auto& [other, map] : all)
        map->cost(zones);
    changes++;
}
void Navigation::remove(size_t object) {
    obstacle(object, {}), link(object, {}), zone(object, {});
    changes += int(all.erase(object)), routes.erase(object);
}
Route Navigation::route(Vec3 from, Vec3 to) const {
    Route best;
    for (auto& [object, map] : all) {
        std::vector<WalkMap::Link> links;
        for (auto& [other, w] : ways)
            if (int a = map->nearest(w.from, 1), b = map->nearest(w.to, 1); a >= 0 && b >= 0) {
                links.push_back({a, b});
                if (w.back)
                    links.push_back({b, a});
            }
        auto r = map->route(from, to, links);
        if (best.points.empty() || (r.complete && !best.complete))
            best = std::move(r);
    }
    return best;
}
std::optional<float> Navigation::floor(Vec3 at) const {
    for (auto& [object, map] : all)
        if (int i = map->nearest(at); i >= 0)
            return map->center(i).y;
    return std::nullopt;
}
bool Navigation::straight(Vec3 from, Vec3 to) const {
    return std::any_of(all.begin(), all.end(), [&](auto& one) {
        const auto& map = *one.second;
        const int a = map.nearest(from, .6f), b = map.nearest(to, .6f);
        return a >= 0 && b >= 0 && map.straight(a, b);
    });
}
std::shared_ptr<WalkMap> walkMap(const Physics& physics, const Level& level, Vec3 center, const Component& c) {
    const Vec3 half{c.values.at("width") / 2, c.values.at("height") / 2, c.values.at("depth") / 2};
    WalkSettings s{center - half, center + half, c.values.at("cell"), c.values.at("radius"), c.values.at("tall"), c.values.at("climb"), c.values.at("slope")};
    return std::make_shared<WalkMap>(physics.surfaces(s.low, s.high, [&](size_t i) {
        auto& o = level.objects[i];
        return o.body == Body::Fixed && !o.trigger &&
               std::none_of(o.components.begin(), o.components.end(), [](auto& k) {
                   auto* type = findComponent(k.type);
                   return k.type == "Obstacle" || (type && type->walks);
               });
    }), s);
}
namespace {
struct Part : Behaviour { // Its things go away with it.
    std::shared_ptr<Navigation> nav;
    void start() override { nav = world->navigation(); }
    ~Part() override {
        if (nav)
            nav->remove(self);
    }
};
struct Area : Part {
    Component settings;
    explicit Area(const Component& c) : settings(c) {}
    void start() override {
        Part::start();
        Level level; // Only what walkMap looks at.
        level.objects.resize(world->size());
        for (size_t i = 0; i < level.objects.size(); i++) {
            auto& o = world->object(i);
            level.objects[i].body = o.body, level.objects[i].trigger = o.trigger, level.objects[i].components = o.components;
        }
        auto map = walkMap(world->physics(), level, world->position(self), settings);
        if (!map->size())
            throw std::runtime_error("There is no floor to walk on in it");
        nav->add(self, std::move(map));
    }
};
struct Obstacle : Part {
    explicit Obstacle(const Component&) {}
    void start() override { Part::start(), update(0); }
    void update(float) override { nav->obstacle(self, world->physics().box(self)); }
};
struct Crossing : Part {
    Vec3 way;
    int channel;
    bool back;
    explicit Crossing(const Component& c) : way{c.values.at("x"), c.values.at("y"), c.values.at("z")}, channel(int(c.values.at("channel"))), back(c.values.at("back") > 0) {}
    void update(float) override {
        const auto at = world->position(self);
        nav->link(self, channel && !world->on(channel) ? std::nullopt : std::optional{std::pair{at, at + way}}, back);
    }
};
struct Agent : Part {
    std::string goal;
    float speed, turn, stop;
    int channel, arrived, version = -1;
    Route route;
    size_t next = 0;
    Vec3 aim{};
    float wait = 0, lift = -1;
    bool there = false, avoid, off = false; // off: it left its route, to go around another.
    explicit Agent(const Component& c)
        : goal(c.text), speed(c.values.at("speed")), turn(c.values.at("turn") * pi / 180), stop(c.values.at("stop")), channel(int(c.values.at("channel"))), arrived(int(c.values.at("arrived"))), avoid(c.values.at("avoid") > 0) {}
    void start() override {
        Part::start();
        if (world->object(self).parent >= 0)
            throw std::runtime_error("It must have no parent");
    }
    std::optional<Vec3> target() const {
        if (goal.empty() || goal == "player")
            return world->walker() ? std::optional(world->walker()->feet()) : std::nullopt;
        auto found = world->find(goal);
        return found.empty() ? std::nullopt : std::optional(world->position(found.front()));
    }
    void arrive(bool now) {
        if (arrived && now != there)
            world->send(arrived, now);
        there = now;
    }
    void update(float dt) override {
        auto t = world->object(self).transform;
        if (lift < 0) { // How far its origin is above its feet.
            auto floor = nav->floor(t.position);
            if (!floor)
                return;
            lift = std::clamp(t.position.y - *floor, 0.f, 5.f);
        }
        const Vec3 feet = t.position - Vec3{0, lift, 0};
        const bool crossing = next < route.points.size() && route.points[next].link;
        auto to = target();
        wait -= dt;
        if (!crossing) {
            if (!to || (channel && !world->on(channel))) {
                route = {}, next = 0, version = -1, nav->routes.erase(self), arrive(false);
                if (avoid)
                    world->steer(self, {}, t.position, {});
                return;
            }
            // Not at each step: a search in a large area can take some milliseconds.
            if (off && wait <= 0 && next < route.points.size() && !nav->straight(feet, route.points[next].at))
                version = -1;
            if (wait <= 0 && (version != nav->version() || length(*to - aim) > .2f)) {
                route = nav->route(feet, aim = *to), next = 1, version = nav->version(), wait = .2f, off = false;
                nav->routes[self] = route;
            }
        }
        float left = speed * dt;
        Vec3 at = feet, way{};
        while (left > 0 && next < route.points.size()) {
            auto& p = route.points[next];
            auto rest = p.at - at;
            if (!p.link)
                rest.y = 0;
            const float far = length(rest);
            const bool last = next + 1 == route.points.size();
            const float go = std::min(left, last && !p.link ? std::max(0.f, far - stop) : far);
            if (far > 1e-4f)
                way = rest * (1 / far), at = at + way * go;
            left -= go;
            if (far - go > 1e-4f)
                break;
            next++;
        }
        bool waits = false;
        if (avoid && !crossing && (next >= route.points.size() || !route.points[next].link)) {
            const auto want = flat(at - feet) * (1 / dt);
            const auto goes = world->steer(self, want, aim, [&](Vec3 to) { return nav->straight(feet, feet + to * .25f); });
            waits = !goes;
            if (const auto by = goes.value_or(Vec3{}); length(by - want) > .001f)
                off = true, at = feet + by * dt, way = length(by) > .1f ? unit(by) : way;
        }
        arrive(waits || route.complete && !crossing && !route.points.empty() && length(flat(route.points.back().at - at)) <= stop + .05f);
        if (!crossing && length(way) > 0) { // The exact floor. The cells have only the highest point in each.
            const float climb = .6f;
            if (auto hit = world->physics().raycast(at + Vec3{0, climb, 0}, {0, -1, 0}, 2 * climb, 0xffff, self))
                at.y += std::clamp(hit->point.y - at.y, -4 * speed * dt, 4 * speed * dt);
        }
        if (turn > 0 && length(flat(way)) > .01f) {
            const float by = std::remainder(-std::atan2(way.x, way.z) - t.rotation.y, 2 * pi);
            t.rotation.y += std::clamp(by, -turn * dt, turn * dt);
        }
        world->move(self, at + Vec3{0, lift, 0}, t.rotation);
    }
    std::vector<float> save() const override { return {lift}; }
    void load(const std::vector<float>& v) override { lift = v.at(0); }
};
struct Zone : Part {
    Vec3 half;
    float cost;
    int channel;
    explicit Zone(const Component& c) : half{c.values.at("width") / 2, c.values.at("height") / 2, c.values.at("depth") / 2}, cost(c.values.at("cost")), channel(int(c.values.at("channel"))) {}
    void start() override { Part::start(), update(0); }
    void update(float) override {
        if (world->hidden().contains(self) || (channel && !world->on(channel)))
            return nav->zone(self, {});
        nav->zone(self, std::pair{Physics::Box{world->position(self), {Vec3{half.x, 0, 0}, Vec3{0, half.y, 0}, Vec3{0, 0, half.z}}}, cost});
    }
};
} // namespace
std::vector<ComponentType> walkTypes() {
    using Needs = ComponentType::Needs;
    return {{"Navigation", "Finds where characters can walk on the static bodies around this object when play starts. Agents need one.",
             {{"width", 40, 1, 2000, false, "Meters along x, with the object in the middle"},
              {"height", 10, 1, 1000, false, "Meters up, with the object in the middle"},
              {"depth", 40, 1, 2000, false, "Meters along z, with the object in the middle"},
              {"radius", .35f, 0, 5, false, "Meters to keep from walls and edges"},
              {"tall", 1.8f, .1f, 20, false, "The room that an agent needs above the floor"},
              {"climb", .4f, 0, 5, false, "The highest step"},
              {"slope", 45, 0, 85, false, "Degrees of the steepest floor"},
              {"cell", .25f, .05f, 5, false, "Meters. Smaller finds narrow ways, and takes longer."}},
             Needs::Nothing, makeBehaviour<Area>},
            {"Agent", "Walks to its goal, around walls and obstacles. The goal is the name of an object, or player.",
             {{"speed", 2, 0, 50, false, "Meters per second"},
              {"turn", 360, 0, 3600, false, "Degrees per second. 0: it does not turn, for an object with Walk."},
              {"stop", 1, 0, 1000, false, "Meters from the goal"},
              {"channel", 0, 0, 64, true, "0: always. Else it only walks while this channel is on."},
              {"arrived", 0, 0, 64, true, "This channel is on while it is at the goal"},
              {"avoid", 1, 0, 1, true, "Goes around others that walk, and waits behind those that are at the goal"}},
             Needs::Still, makeBehaviour<Agent>, "", true, false, true, true},
            {"Obstacle", "Agents walk around it, also when it moves. For doors, lifts and crates. Needs a body.", {}, Needs::Solid, makeBehaviour<Obstacle>},
            {"Link", "Agents can cross from this object to another place without a floor between: a jump, a ladder or a gap.",
             {{"x", 0, -1000, 1000, false, "Meters from the object to the other end"},
              {"y", 0, -1000, 1000, false, "Meters from the object to the other end"},
              {"z", 3, -1000, 1000, false, "Meters from the object to the other end"},
              {"back", 1, 0, 1, true, "Also the other way"},
              {"channel", 0, 0, 64, true, "0: always open. Else only while this channel is on."}},
             Needs::Nothing, makeBehaviour<Crossing>},
            {"Zone", "A part of the walking map that characters avoid: mud, water, fire or a road. They go through it only when the way around is longer.",
             {{"width", 4, .1f, 2000, false, "Meters along x, with the object in the middle"},
              {"height", 3, .1f, 1000, false, "Meters up, with the object in the middle"},
              {"depth", 4, .1f, 2000, false, "Meters along z, with the object in the middle"},
              {"cost", 5, 1, 100, false, "One meter in it counts as this many"},
              {"channel", 0, 0, 64, true, "0: always. Else only while this channel is on."}},
             Needs::Nothing, makeBehaviour<Zone>}};
}
} // namespace engine
