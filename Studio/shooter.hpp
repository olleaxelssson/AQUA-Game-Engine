#pragma once
#include <queue>
#include <random>
namespace strike {
struct Gun {
    int mag, damage;
    float rpm, kick, reload;
    bool operator==(const Gun&) const = default;
};
struct Rules {
    int wins = 3, seconds = 100, health = 100, damage = 12;
    float reaction = .85f, sensitivity = 1, upload = 7, volume = .42f;
    Gun guns[2] = {{24, 38, 580, 1.1f, 1.65f}, {12, 53, 270, 1.6f, 1.12f}};
    bool operator==(const Rules&) const = default;
    void save(const fs::path& dir) const {
        auto path = dir / "match.settings", tmp = dir / "match.settings.tmp";
        std::ofstream s(tmp);
        s << "STRIKE1 " << wins << " " << seconds << " " << health << " " << damage << " " << reaction << " "
          << sensitivity << " " << upload << " " << volume << "\n";
        for (auto g : guns)
            s << g.mag << " " << g.damage << " " << g.rpm << " " << g.kick << " " << g.reload << "\n";
        s.close();
        if (!s)
            throw std::runtime_error("Cannot write match settings");
        fs::rename(tmp, path);
    }
    void load(const fs::path& path) {
        std::ifstream s(path);
        std::string tag;
        s >> tag >> wins >> seconds >> health >> damage >> reaction >> sensitivity >> upload >> volume;
        for (auto& g : guns)
            s >> g.mag >> g.damage >> g.rpm >> g.kick >> g.reload;
        if (!s || tag != "STRIKE1" || wins < 1 || wins > 12 || seconds < 15 || seconds > 300 || health < 1 ||
            health > 500 || damage < 1 || damage > 100 ||
            !(reaction >= .1f && reaction <= 4 && sensitivity >= .1f && sensitivity <= 4 && upload >= 1 &&
              upload <= 40 && volume >= 0 && volume <= 1))
            throw std::runtime_error("Invalid match settings");
        for (auto g : guns)
            if (g.mag < 1 || g.mag > 100 || g.damage < 1 || g.damage > 200 ||
                !(g.rpm >= 60 && g.rpm <= 1200 && g.kick >= 0 && g.kick <= 5 && g.reload >= .2f && g.reload <= 5))
                throw std::runtime_error("Invalid loadout");
    }
};
enum Kind { Decor, Start, Guard, Site, Cover };
int kind(const Object& o) {
    if (o.name.starts_with("[Start]"))
        return Start;
    if (o.name.starts_with("[Guard]"))
        return Guard;
    if (o.name.starts_with("[Site]"))
        return Site;
    return o.body == Body::Fixed && !o.trigger ? Cover : Decor;
}
Object marker(int k, Vec3 p) {
    Object o;
    o.name = k == Start   ? "[Start] Entry"
             : k == Guard ? "[Guard] Sentinel"
             : k == Site  ? "[Site] Uplink"
                          : "Barricade";
    o.transform.position = p;
    o.transform.scale = k == Site ? Vec3{5, .04f, 5} : k == Cover ? Vec3{3, 2, 1} : Vec3{.55f, 1.8f, .55f};
    o.material.color = k == Start ? 0x00ffca : k == Guard ? 0xff3209 : k == Site ? 0x00afa2 : 0xb86a21;
    if (k == Cover)
        o.body = Body::Fixed;
    return o;
}
Level harbor() {
    Level l;
    l.lights.clear();
    l.zenith = {.065f, .32f, .74f};
    l.horizon = {1.f, .92f, .81f};
    l.ambient = .58f;
    l.sun = {-.65f, 1, -.48f};
    l.sunlight = 3.1f;
    auto box = [&](const char* n, float x, float y, float z, float w, float h, float d, unsigned c,
                   bool wall = false) -> Object& {
        Object o;
        o.name = n;
        o.transform.position = {x, y, z};
        o.transform.scale = {w, h, d};
        o.material.color = c;
        o.material.roughness = .76f;
        if (wall)
            o.body = Body::Fixed;
        l.objects.push_back(o);
        return l.objects.back();
    };
    constexpr unsigned ink = 0x101b23, blue = 0x075667, red = 0xc72d09, sand = 0xceaf84, gold = 0xff9406;
    box("Apron", 0, -.16f, 0, 85, .32f, 80, 0x927c60, true);
    for (int i = -4; i <= 4; i++)
        box("Expansion joint", 0, .001f, i * 4.f, 28, .002f, .025f, 0x423e38);
    for (float s : {-1.f, 1.f}) {
        box("Quay", s * 14, 2, 0, 1, 4, 36, sand, true);
        box("Parapet", s * 14, 4, 0, 1.15f, .25f, 36, ink);
        box("Warehouse", 0, 3, s * 18, 29, 6, 1, sand, true);
        box("Roof", 0, 6, s * 18, 30, .28f, 2, ink);
        box("Shutter", 0, 2, s * 17.46f, 7, 4, .07f, blue);
        for (int i = 1; i < 13; i++)
            box("Shutter seam", 0, i * .3f, s * 17.4f, 7, .035f, .04f, ink);
        for (int i = -3; i <= 3; i++) {
            box("Buttress", 13.36f * s, 2.1f, i * 5.f, .42f, 4.2f, .65f, 0x806950, true);
            box("Clerestory", i * 3.6f, 5, s * 17.45f, 3, 1, .1f, ink);
            box("Glass", i * 3.6f, 5, s * 17.37f, 2.8f, .82f, .06f, 0x285161);
        }
        box("Guide", s * 2, .006f, 0, .09f, .012f, 34, gold);
        for (int i = -8; i <= 8; i++)
            box("Lane", s * 9, .007f, i * 2.f, .16f, .013f, 1, 0xffd69a);
        float x = s * 10;
        box("Dock light", s * 13, 5, 3, .14f, 3, .14f, ink);
        box("Floodlight", s * 13, 6.6f, 3, 1.5f, .6f, .3f, ink);
        for (int j = -2; j <= 2; j++)
            box("Lamp", s * 13 + j * .27f, 6.6f, 2.8f, .19f, .42f, .14f, gold).material.emissive = {1.8f, 1.4f, .7f};
        box("Gantry mast", x, 6, 21, 1, 12, 1, gold);
        box("Gantry jib", x, 11, 21, 13, .4f, .7f, gold);
        box("Gantry rail", x, 12, 21, 13, .15f, .6f, ink);
        for (int i = -6; i <= 6; i++)
            box("Truss", x + i, 11.55f, 21, .11f, 1.4f, .3f, gold).transform.rotation.z = (i % 2 ? .72f : -.72f);
        box("Cable", x - s * 5, 9.5f, 21, .06f, 3, .06f, ink);
        box("Hook", x - s * 5, 8, 21, .6f, .6f, .6f, red);
    }
    auto cargo = [&](float x, float z, unsigned c, float y = 0.f) {
        box("Freight", x, y + 1.55f, z, 4, 3.1f, 6, c, true);
        for (float s : {-1.f, 1.f}) {
            for (int i = -6; i <= 6; i++)
                box("Rib", x + s * 2, y + 1.55f, z + .44f * i, .12f, 2.91f, .11f, c);
            for (float a : {-1.f, 1.f}) {
                box("Frame", x + s * 1.94f, y + 1.55f, z + a * 3, .16f, 3.1f, .14f, ink);
                box("Door", x + s * .94f, y + 1.53f, z + a * 3, 1.8f, 2.75f, .05f, c);
                box("Lock", x + s * .47f, y + 1.53f, z + a * 3.06f, .065f, 2.8f, .055f, ink);
                box("Band", x, y + 1.55f + a * 1.48f, z + s * 3, 4, .14f, .14f, ink);
            }
            box("ID plate", x - 1.26f, y + 2.25f, z + s * 3.06f, .75f, .48f, .05f, 0xffecd4);
            for (int i = 0; i < 4; i++)
                box("Barcode", x - 1.5f + i * .12f, y + 2.24f, z + s * 3.095f, .06f, .35f, .03f, ink);
        }
    };
    cargo(-5, -6, blue);
    cargo(-5, -6, red, 3.1f);
    cargo(5, -3, red);
    cargo(5, 7, blue);
    cargo(5, 7, blue, 3.1f);
    cargo(-10, 6, red);
    for (auto p : {Vec3{10, 0, -9}, Vec3{-10, 0, -2}, Vec3{-.9f, 0, 4}, Vec3{-4, 0, 11}, Vec3{9, 0, 13}}) {
        box("Supply", p.x, .72f, p.z, 2.4f, 1.44f, 2, 0x85502b, true);
        for (float s : {-1.f, 1.f}) {
            box("Brace", p.x + s * .9f, .72f, p.z, .12f, 1.5f, 2.08f, ink);
            box("Brace", p.x, .72f + s * .6f, p.z, 2.48f, .11f, 2.08f, ink);
        }
    }
    for (float s : {-1.f, 1.f}) {
        box("Beacon", -5 + s * 2.4f, 1, 6, .16f, 2, .16f, ink, true);
        box("Transmitter", -5 + s * 2.4f, 2, 6, .17f, .6f, .17f, blue).material.emissive = {0, 4, 3};
        box("Zone", -5, .025f, 6 + s * 2.45f, 5, .02f, .09f, gold);
    }
    for (auto o : {marker(Start, {0, .9f, -14}), marker(Guard, {0, .9f, -.5f}), marker(Guard, {-6.5f, .9f, 7}),
                   marker(Guard, {8, .9f, 3}), marker(Guard, {6, .9f, 14}), marker(Site, {-5, .02f, 6})})
        l.objects.push_back(o);
    return l;
}
Vec3 add(Vec3 a, Vec3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
Vec3 mul(Vec3 a, float t) {
    return {a.x * t, a.y * t, a.z * t};
}
Vec3 sub(Vec3 a, Vec3 b) {
    return add(a, mul(b, -1));
}

float len(Vec3 a) {
    return sqrtf(dot(a, a));
}
Vec3 directionOf(Vec3 a) {
    return mul(a, 1 / std::max(.0001f, len(a)));
}
struct Box {
    Vec3 center, half, right{1, 0, 0}, front{0, 0, 1};
    bool contains(Vec3 p, float pad = 0) const {
        auto v = sub(p, center);
        return fabsf(dot(v, right)) < half.x + pad && fabsf(dot(v, front)) < half.z + pad;
    }
    float ray(Vec3 eye, Vec3 d) const {
        float lo = 0, hi = 1000;
        auto slab = [&](float x, float v, float h) {
            if (fabsf(v) < .00001f)
                return fabsf(x) <= h;
            float a = (-h - x) / v, b = (h - x) / v;
            lo = std::max(lo, std::min(a, b));
            hi = std::min(hi, std::max(a, b));
            return lo <= hi;
        };
        auto p = sub(eye, center);
        return slab(dot(p, right), dot(d, right), half.x) && slab(p.y, d.y, half.y) &&
                       slab(dot(p, front), dot(d, front), half.z)
                   ? lo
                   : 1000;
    }
};
struct Bot {
    Vec3 home, pos;
    int hp = 100;
    float aim = 0, fire = 0, flash = 0, step = 0;
    bool sees = false;
};
struct Input {
    float x, z, dx, dy;
    bool fire, ads, walk, use, reload;
    int switchTo;
};
struct Round {
    Rules rules;
    Level scene;
    std::vector<Matrix> poses;
    std::vector<Box> walls;
    Box site;
    std::vector<Bot> bots;
    Vec3 spawn, pos;
    float heading = 0, yaw = 0, pitch = 0, eyeHeight = 1.61f;
    int score = 0, loss = 0, hp = 0, ammo[2]{}, spare[2]{}, slot = 0, kills = 0;
    float time = 0, progress = 0, delay = 0, cool = 0, reloading = 0, recoil = 0, hit = 0, hurt = 0, zoom = 0,
          stride = 0, feed = 0;
    std::string message, reason;
    bool won = false, armed = false, head = false;
    int sound = 0;
    std::mt19937 rng{572};
    bool done() const { return score >= rules.wins || loss >= rules.wins; }
    bool freeAt(Vec3 p) const {
        if (fabsf(p.x) > 40 || fabsf(p.z) > 40)
            return false;
        for (auto& b : walls)
            if (b.center.y - b.half.y < 1.78f && b.center.y + b.half.y > .07f && b.contains(p, .32f))
                return false;
        return true;
    }
    float trace(Vec3 e, Vec3 d) const {
        float t = 1000;
        for (auto& b : walls)
            t = std::min(t, b.ray(e, d));
        return t;
    }
    void move(Vec3& p, Vec3 delta) {
        auto n = p;
        n.x += delta.x;
        if (freeAt(n))
            p = n;
        n = p;
        n.z += delta.z;
        if (freeAt(n))
            p = n;
    }
    static constexpr int N = 161;
    // Flood from the player on a half-metre navigation grid. -2 means blocked, -1 unvisited.
    std::vector<int> grid = std::vector<int>(N * N, -1);
    int cell(Vec3 p) const { return (80 + int(roundf(2 * p.z))) * N + 80 + int(roundf(2 * p.x)); }
    Vec3 point(int i) const { return {(i % N - 80) * .5f, 0, (i / N - 80) * .5f}; }
    int last = -1;
    void route() {
        int root = cell(pos);
        if (root == last || grid[root] == -2)
            return;
        last = root;
        for (int& i : grid)
            if (i >= 0)
                i = -1;
        std::queue<int> q;
        q.push(root);
        grid[root] = root;
        while (!q.empty()) {
            auto i = q.front();
            q.pop();
            for (int d : {-1, 1, -N, N}) {
                int j = i + d;
                if (j < 0 || j >= N * N || abs(i % N - j % N) > 1 || grid[j] != -1)
                    continue;
                grid[j] = i;
                q.push(j);
            }
        }
    }
    void reset() {
        pos = spawn;
        yaw = heading;
        pitch = zoom = delay = progress = reloading = cool = recoil = hit = hurt = stride = feed = 0;
        armed = false;
        time = float(rules.seconds);
        hp = rules.health;
        slot = 0;
        for (int i : {0, 1}) {
            ammo[i] = rules.guns[i].mag;
            spare[i] = ammo[i] * 3;
        }
        for (auto& b : bots)
            b = Bot{b.home, b.home};
    }
    Round(const Level& map, Rules r) : rules(r), scene(map), poses(map.matrices()) {
        int starts = 0, sites = 0;
        for (size_t i = 0; i < scene.objects.size(); i++) {
            auto& o = scene.objects[i];
            int k = kind(o);
            if (!k)
                continue;
            auto m = poses[i].m;
            Vec3 p{m[12], 0, m[14]};
            Box box{{p.x, m[13], p.z},
                    {len({m[0], m[1], m[2]}) * .5f, fabsf(m[5]) * .5f, len({m[8], m[9], m[10]}) * .5f},
                    directionOf({m[0], 0, m[2]}),
                    directionOf({m[8], 0, m[10]})};
            if (fabsf(m[1]) + fabsf(m[9]) > .001f)
                throw std::runtime_error("Only yaw rotation is supported on cover and markers");
            if (k == Start) {
                starts++;
                spawn = p;
                heading = atan2f(m[8], m[10]);
            }
            if (k == Guard)
                bots.push_back({p, p});
            if (k == Start || k == Guard) {
                o.visible = false;
                o.cast = false;
            }
            if (k == Site) {
                site = box;
                sites++;
            }
            if (k == Cover)
                walls.push_back(box);
        }
        if (starts != 1 || sites != 1 || bots.empty() || bots.size() > 12)
            throw std::runtime_error("Place one Start, one Site and 1-12 Guards");
        if (!freeAt(spawn))
            throw std::runtime_error("Start inside cover or outside +/-40 m");
        for (int i = 0; i < N * N; i++)
            if (!freeAt(point(i)))
                grid[i] = -2;
        reset();
        route();
        for (size_t i = 0; i < bots.size(); i++) {
            if (len(sub(spawn, bots[i].home)) < 1)
                throw std::runtime_error("Move Guard away from Start");
            for (size_t j = 0; j < i; j++)
                if (len(sub(bots[i].home, bots[j].home)) < .7f)
                    throw std::runtime_error("Separate overlapping Guards");
        }
        for (auto& b : bots)
            if (!freeAt(b.pos) || grid[cell(b.pos)] < 0)
                throw std::runtime_error("Blocked or unreachable Guard");
        bool reachable = false;
        for (int i = 0; i < N * N; i++)
            if (grid[i] >= 0 && site.contains(point(i)))
                reachable = true;
        if (!reachable)
            throw std::runtime_error("Unreachable Site");
        models();
    }
    Vec3 aim() const { return {sinf(yaw) * cosf(pitch), sinf(pitch), cosf(yaw) * cosf(pitch)}; }
    Vec3 eye() const { return add(pos, {0, eyeHeight, 0}); }
    void finish(bool victory, const char* why) {
        won = victory;
        reason = why;
        delay = 3;
        (won ? score : loss)++;
        sound = won ? 5 : 6;
    }
    void tick(Input in, float dt) {
        sound = 0;
        if (delay > 0) {
            if (!done() && (delay -= dt) <= 0)
                reset();
            return;
        }
        yaw += in.dx;
        pitch = std::clamp(pitch - in.dy, -1.45f, 1.45f);
        zoom += (float(in.ads && reloading <= 0) - zoom) * std::min(1.f, dt * 15);
        Vec3 side{cosf(yaw), 0, -sinf(yaw)}, fwd{sinf(yaw), 0, cosf(yaw)};
        Vec3 v = directionOf(add(mul(side, in.x), mul(fwd, in.z)));
        float speed = in.walk || in.ads ? 2.45f : slot ? 5.8f : 5.1f;
        move(pos, mul(v, dt * speed));
        stride += dt * speed * len(v) * 2.5f;
        cool -= dt;
        hurt -= dt;
        hit -= dt;
        feed -= dt;
        recoil *= expf(-dt * 12);
        if (in.switchTo >= 0 && in.switchTo != slot) {
            slot = in.switchTo;
            reloading = 0;
            cool = .26f;
        }
        auto g = rules.guns[slot];
        if (reloading > 0) {
            if ((reloading -= dt) <= 0) {
                int n = std::min(spare[slot], g.mag - ammo[slot]);
                ammo[slot] += n;
                spare[slot] -= n;
            }
        } else if ((in.reload || (!ammo[slot] && in.fire)) && ammo[slot] < g.mag && spare[slot]) {
            reloading = g.reload;
            sound = 3;
        } else if (in.fire && ammo[slot] && cool <= 0) {
            ammo[slot]--;
            cool = 60 / g.rpm;
            recoil = 1;
            sound = 1;
            float spread = (1 - zoom) * (.002f + len(v) * .021f);
            auto randf = [&]() { return std::uniform_real_distribution<float>(-spread, spread)(rng); };
            auto d = directionOf(add(aim(), add(mul(side, randf()), {0, randf(), 0})));
            float nearT = trace(eye(), d);
            Bot* victim = nullptr;
            bool skull = false;
            for (auto& b : bots)
                if (b.hp > 0)
                    for (bool high : {false, true}) {
                        Box body{add(b.pos, {0, high ? 1.63f : .72f, 0}),
                                 high ? Vec3{.19f, .19f, .19f} : Vec3{.31f, .72f, .31f}};
                        float t = body.ray(eye(), d);
                        if (t < nearT) {
                            nearT = t;
                            victim = &b;
                            skull = high;
                        }
                    }
            pitch = std::min(1.45f, pitch + .009f * g.kick * (1 - .5f * zoom));
            if (victim) {
                hit = .2f;
                head = skull;
                victim->hp -= g.damage * (skull ? 3 : 1);
                if (victim->hp <= 0) {
                    kills++;
                    feed = 2;
                    message = skull ? "HEADSHOT   +1" : "GUARD DOWN   +1";
                }
            }
        }
        int alive = 0;
        route();
        for (auto& b : bots)
            if (b.hp > 0) {
                alive++;
                auto diff = sub(pos, b.pos);
                auto distance = len(diff);
                b.flash -= dt;
                b.fire -= dt;
                b.sees = trace(add(b.pos, {0, eyeHeight, 0}), directionOf(diff)) >= distance;
                if (b.sees) {
                    if (distance < 1.6f)
                        move(b.pos, mul(directionOf(diff), -dt * 2.7f));
                    b.aim += dt;
                    if (b.aim >= rules.reaction && b.fire <= 0) {
                        b.fire = .64f;
                        b.flash = .09f;
                        if (!sound)
                            sound = 2;
                        if (int(rng() % 100) < (in.walk || len(v) < .1f ? 72 : 43) - distance * .95f) {
                            hp = std::max(0, hp - rules.damage);
                            hurt = .28f;
                        }
                    }
                } else {
                    b.aim = 0;
                    if (armed || time < rules.seconds - 6 || distance < 10) {
                        int j = grid[cell(b.pos)];
                        if (j >= 0) {
                            auto n = point(j);
                            if (len(sub(n, b.pos)) < .32f)
                                n = point(grid[j]);
                            move(b.pos, mul(directionOf(sub(n, b.pos)), dt * 2.15f));
                            b.step += dt * 9;
                        }
                    }
                }
            }
        time -= dt;
        if (!armed) {
            progress = in.use && site.contains(pos) ? progress + dt : 0;
            if (progress >= 2) {
                armed = true;
                time = rules.upload;
                sound = 4;
            }
        }
        if (!hp)
            finish(false, "Operator down");
        else if (!alive)
            finish(true, "Sector clear");
        else if (time <= 0)
            finish(armed, armed ? "Upload complete" : "Time expired");
    }

    size_t actors, gun, flash;
    std::vector<Matrix> local;
    void models() {
        auto part = [&](float x, float y, float z, float w, float h, float d, unsigned c, float angle = 0.f) {
            Object o;
            o.transform = {{x, y, z}, {angle, 0, 0}, {w, h, d}};
            o.material.color = c;
            o.material.roughness = .54f;
            o.cast = actors == gun;
            scene.objects.push_back(o);
            local.push_back(o.transform.matrix());
        };
        if (scene.objects.size() + bots.size() * 18 + 60 > maxObjects)
            throw std::runtime_error("Leave space for guards and weapons");
        actors = gun = poses.size();
        local = poses;
        constexpr unsigned dark = 0x070b10, gray = 0x24303b, accent = 0xef4505, cloth = 0x10212a;
        for (size_t i = 0; i < bots.size(); i++) {
            for (float s : {-1.f, 1.f})
                part(s * .16f, .43f, 0, .22f, .84f, .26f, cloth);
            part(0, 1.08f, 0, .56f, .71f, .34f, accent);
            part(0, 1.09f, .14f, .5f, .59f, .16f, dark);
            part(0, 1.61f, 0, .36f, .42f, .34f, dark);
            part(0, 1.78f, 0, .43f, .16f, .42f, gray);
            part(0, 1.64f, .18f, .34f, .106f, .05f, 0xff9002);
            for (float s : {-1.f, 1.f}) {
                part(s * .335f, 1.27f, .15f, .15f, .21f, .54f, accent);
                part(s * .31f, 1.27f, .44f, .14f, .16f, .16f, dark);
                part(s * .14f, .93f, .26f, .19f, .24f, .13f, gray);
            }
            part(-.22f, 1.38f, .51f, .135f, .16f, .72f, dark);
            part(-.22f, 1.38f, .93f, .08f, .08f, .17f, accent);
            scene.objects.back().material.emissive = {6, 2, 0};
        }
        gun = local.size();
        part(.04f, -.155f, -.15f, .103f, .105f, .4f, cloth, -.36f);
        part(.01f, -.089f, -.042f, .087f, .114f, .15f, dark);
        part(0, -.076f, 0, .057f, .17f, .067f, gray, .22f);
        part(0, 0, 0, .084f, .09f, .285f, gray);
        part(0, -.018f, .05f, .086f, .032f, .255f, dark);
        part(0, 0, -.145f, .078f, .075f, .024f, dark);
        part(0, .039f, -.13f, .069f, .027f, .08f, dark);
        for (float s : {-1.f, 1.f}) {
            part(s * .04f, .01f, -.016f, .009f, .018f, .181f, accent);
            part(s * .025f, .066f, -.13f, .012f, .026f, .034f, gray);
            part(s * .021f, .076f, -.148f, .007f, .006f, .004f, 0x24ffcc);
        }
        part(0, .061f, .13f, .009f, .047f, .013f, dark);
        part(0, .082f, .13f, .006f, .007f, .015f, accent);
        part(0, -.11f, .092f, .052f, .174f, .08f, dark, -.2f);
        part(-.13f, -.154f, .056f, .092f, .092f, .375f, cloth, -.54f);
        part(-.054f, -.061f, .176f, .091f, .1f, .13f, dark);
        part(0, 0, .24f, .071f, .073f, .232f, 0x69401c);
        for (int i = 0; i < 14; i++)
            part(0, .044f, .15f + .014f * i, .075f, .013f, .009f, dark);
        for (int i = 0; i < 5; i++)
            part(-.036f, .009f, .188f + .032f * i, .005f, .016f, .022f, dark);
        for (int i = 0; i < 4; i++)
            part(-.076f, -.019f, .145f + .023f * i, .036f, .077f, .018f, gray);
        part(0, 0, .393f, .04f, .04f, .12f, dark);
        part(0, 0, .46f, .051f, .05f, .06f, gray);
        flash = local.size();
        part(0, 0, .534f, .075f, .076f, .11f, accent);
        scene.objects.back().material.emissive = {9, 4, .4f};
        poses = local;
    }
    Camera draw() {
        auto place = [&](size_t i, Vec3 p, Vec3 r, Vec3 u, Vec3 f) {
            Matrix m{{r.x, r.y, r.z, 0, u.x, u.y, u.z, 0, f.x, f.y, f.z, 0, p.x, p.y, p.z, 1}};
            bx::mtxMul(poses[i].m, local[i].m, m.m);
        };
        size_t i = actors;
        for (auto& b : bots) {
            Vec3 f = engine::unit(sub(pos, b.pos)), r{f.z, 0, -f.x};
            for (int j = 0; j < 13; j++, i++) {
                scene.objects[i].visible = b.hp > 0 && (j != 12 || b.flash > 0);
                place(i, add(b.pos, mul(f, j < 2 ? sinf(b.step) * (j ? .13f : -.13f) : 0)), r, {0, 1, 0}, f);
            }
        }
        Camera cam;
        cam.eye = eye();
        cam.target = add(cam.eye, aim());
        cam.fov = 71 - 24 * zoom;
        cam.nearPlane = .025f;
        Vec3 r{cosf(yaw), 0, -sinf(yaw)}, f = aim(),
                                          u{-sinf(yaw) * sinf(pitch), cosf(pitch), -cosf(yaw) * sinf(pitch)};
        float reload = sinf(3.14159f * std::max(0.f, reloading) / rules.guns[slot].reload);
        Vec3 origin = add(eye(), add(mul(f, .39f - recoil * .04f),
                                     add(mul(r, (.148f + .007f * sinf(stride)) * (1 - zoom)),
                                         mul(u, -.158f + .075f * zoom + recoil * .018f - .17f * reload))));
        for (i = gun; i < poses.size(); i++) {
            scene.objects[i].visible = (i != flash || recoil > .55f) && (!slot || i < gun + 13 || i == flash);
            place(
                i, origin, r, u,
                add(f, add(mul(r, -.206f * (1 - zoom)), mul(u, .05f * (1 - zoom) + .13f * recoil + .54f * reload))));
            if (slot && i == flash)
                for (int j = 0; j < 3; j++)
                    poses[i].m[12 + j] -= .34f * poses[i].m[8 + j] / .11f;
        }
        return cam;
    }
};
} // namespace strike
