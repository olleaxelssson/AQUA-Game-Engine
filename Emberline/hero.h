#pragma once
// Tove: a skeleton, a body modelled as smooth distance fields and skinned at load, and the choice of animation.
#include "shape.h"
#include "world.h"
#include <engine/animation.hpp>
namespace ember {
struct Part { // A tapered capsule on a joint. squash flattens it along the joint's axes.
    int joint;
    Vec3 a, b;
    float ra, rb;
    Vec3 squash{1, 1, 1};
};
struct Garment {
    std::string name;
    Color color;
    float roughness, metallic;
    Skin skin;
    std::vector<LitVertex> posed;
};
class Hero {
  public:
    Skeleton bones{{{"hips", -1, {0, .95f, 0}}, {"spine", 0, {0, .11f, 0}}, {"chest", 1, {0, .17f, 0}}, {"neck", 2, {0, .235f, -.01f}}, {"head", 3, {0, .085f, .012f}},
                    {"l_arm", 2, {-.165f, .165f, 0}}, {"l_fore", 5, {0, -.27f, 0}}, {"l_hand", 6, {0, -.245f, 0}},
                    {"r_arm", 2, {.165f, .165f, 0}}, {"r_fore", 8, {0, -.27f, 0}}, {"r_hand", 9, {0, -.245f, 0}},
                    {"l_thigh", 0, {-.088f, -.04f, 0}}, {"l_shin", 11, {0, -.425f, 0}}, {"l_foot", 12, {0, -.405f, 0}},
                    {"r_thigh", 0, {.088f, -.04f, 0}}, {"r_shin", 14, {0, -.425f, 0}}, {"r_foot", 15, {0, -.405f, 0}}}};
    std::vector<Garment> garments;
    WorldPose world;
    int steps = 0; // Counts footfalls.

    explicit Hero(const std::filesystem::path& clipsFile) : clips(Clip::load(clipsFile)) {
        for (auto& [name, clip] : clips)
            clip.sample(bones, 0); // Finds misspelled joints now.
        Pose arms = Pose::rest(bones);
        arms.turns[5] = Quat::euler({0, 0, -48});
        arms.turns[8] = Quat::euler({0, 0, 48});
        arms.turns[11] = Quat::euler({0, 0, -5});
        arms.turns[14] = Quat::euler({0, 0, 5});
        bind = solve(bones, arms);
        model();
        frozen = current = clips.at("idle").sample(bones, 0);
    }
    void update(const World& w, float dt) {
        time += dt;
        std::string name;
        float at = 0;
        float speed = length(flat(w.velocity));
        if (auto* s = w.sequence()) {
            auto frame = s->sample(w.sceneTime);
            auto a = frame.actors.find("tove");
            name = a == frame.actors.end() ? "idle" : a->second.clip;
            at = name == "walk" ? stride(w, 1.45f, "walk") : a == frame.actors.end() ? time : a->second.clipTime;
        } else if (w.state == State::Ground) {
            if (w.landing > 5.5f || (playing == "land" && since < .3f && speed < 2))
                name = "land", at = playing == "land" ? since : 0;
            else if (speed > 2.6f)
                name = "run", at = stride(w, 3.2f, "run");
            else if (speed > .25f)
                name = "walk", at = stride(w, 1.45f, "walk");
            else
                name = "idle", at = time;
        } else if (w.state == State::Air)
            name = w.velocity.y < -11 ? "fall" : "air", at = w.velocity.y < -11 ? time : w.stateTime;
        else if (w.state == State::Hang)
            name = "hang", at = time;
        else if (w.state == State::Leap)
            name = "air", at = w.stateTime * 1.6f;
        else if (w.state == State::Mantle)
            name = "mantle", at = w.stateTime;
        else if (w.state == State::Use)
            name = w.usingMirror() ? "use" : "kneel", at = w.stateTime;
        else
            name = "fall", at = time;
        if (name != playing) {
            frozen = current;
            playing = name;
            since = 0;
        }
        since += dt;
        Pose next = clips.at(name).sample(bones, at);
        float fade = name == "land" ? .07f : name == "mantle" || name == "hang" ? .16f : .2f;
        current = blend(frozen, next, ease(since / fade));
        Pose shown = current;
        Quat turn = Quat::axis({0, 1, 0}, w.yaw);
        // Lean into turns.
        float rate = dt > 0 ? wrap(w.yaw - lastYaw) / dt : 0;
        lastYaw = w.yaw;
        lean = mix(lean, std::clamp(rate * speed * .012f, -.22f, .22f), approach(7, dt));
        turn = turn * Quat::axis({0, 0, 1}, -lean);
        if (w.state == State::Hang || (w.state == State::Mantle && w.stateTime < .55f) || (w.state == State::Leap && w.stateTime > .25f)) {
            auto& l = w.ledges[w.ledge];
            Vec3 along = unit(cross({0, 1, 0}, -l.out));
            float hold = w.state == State::Hang ? 1 : w.state == State::Leap ? ease((w.stateTime - .25f) / .17f) : 1 - ease((w.stateTime - .35f) / .2f);
            float phase = std::fmod(std::abs(dot(w.grip, along)) * 2.2f, 1.f);
            for (int side = 0; side < 2; side++) {
                float s = side ? 1.f : -1.f, lift = std::abs(w.shimmy) > .1f ? std::max(0.f, std::sin((phase + side * .5f) * 2 * pi)) * .07f : 0;
                Vec3 hand = w.grip + along * (s * .2f) + l.out * .035f + Vec3{0, -.03f + lift, 0};
                reach(bones, shown, w.feet, turn, side ? 10 : 7, hand, along * s + Vec3{0, -.8f, 0} + l.out * .4f, hold);
            }
        }
        world = solve(bones, shown, w.feet, turn);
        // A footfall for each half of a stride.
        bool moving = name == "run" || name == "walk";
        int half = int(std::floor(at / clips.at(name).length * 2));
        if (moving && half != lastHalf)
            steps++;
        lastHalf = half;
        for (auto& g : garments)
            deform(g.skin, bind, world, g.posed);
    }
    const std::string& clip() const { return playing; }

  private:
    std::map<std::string, Clip> clips;
    WorldPose bind;
    Pose current, frozen;
    std::string playing = "idle";
    float time = 0, since = 9, lastYaw = 0, lean = 0;
    int lastHalf = 0;
    float stride(const World& w, float meters, const char* name) const { return w.distance / meters * clips.at(name).length; }
    float measure(const Part& p, Vec3 at) const {
        Vec3 q = bind.turns[p.joint].inverse().rotate(at - bind.points[p.joint]);
        auto flatten = [&](Vec3 v) { return Vec3{v.x / p.squash.x, v.y / p.squash.y, v.z / p.squash.z}; };
        return capsule(flatten(q), flatten(p.a), flatten(p.b), p.ra, p.rb) * std::min({p.squash.x, p.squash.y, p.squash.z});
    }
    float together(const std::vector<Part>& parts, Vec3 p, float k) const {
        float d = 1e9f;
        for (auto& part : parts)
            d = blendMin(d, measure(part, p), k);
        return d;
    }
    void sew(const std::string& name, Color color, float rough, float metal, const std::vector<Part>& bodies, float cell,
             const std::function<float(Vec3)>& field) {
        Vec3 lo{9, 9, 9}, hi{-9, -9, -9};
        for (auto& p : bodies)
            for (Vec3 end : {p.a, p.b}) {
                Vec3 c = bind.points[p.joint] + bind.turns[p.joint].rotate(end);
                float r = std::max(p.ra, p.rb) * std::max({1.f, p.squash.x, p.squash.y, p.squash.z}) + .04f;
                lo = {std::min(lo.x, c.x - r), std::min(lo.y, c.y - r), std::min(lo.z, c.z - r)};
                hi = {std::max(hi.x, c.x + r), std::max(hi.y, c.y + r), std::max(hi.z, c.z + r)};
            }
        Garment g{name + std::to_string(garments.size()), color, rough, metal};
        g.skin.vertices = surface(field, lo, hi, cell);
        g.skin.joints.resize(g.skin.vertices.size());
        g.skin.weights.resize(g.skin.vertices.size());
        spread(int(g.skin.vertices.size()), [&](int at) {
            auto& v = g.skin.vertices[at];
            // Each joint pulls by how close its nearest part is, measured in that part's own thickness.
            std::map<int, float> pull;
            for (auto& p : bodies) {
                float near = std::max(measure(p, v.pos) / std::max(p.ra, p.rb) + 1, .3f);
                pull[p.joint] = std::max(pull[p.joint], std::pow(near, -9.f));
            }
            std::vector<std::pair<float, int>> best;
            for (auto [joint, w] : pull)
                best.push_back({w, joint});
            std::sort(best.rbegin(), best.rend());
            best.resize(4);
            float sum = 0;
            for (auto& b : best)
                sum += b.first;
            std::array<uint8_t, 4> joints;
            std::array<float, 4> weights;
            for (int i = 0; i < 4; i++)
                joints[i] = uint8_t(best[i].second), weights[i] = best[i].first / sum;
            g.skin.joints[at] = joints;
            g.skin.weights[at] = weights;
        });
        garments.push_back(std::move(g));
    }
    void plain(const std::string& name, Color color, float rough, float metal, const std::vector<Part>& parts, float cell, float k) {
        sew(name, color, rough, metal, parts, cell, [&](Vec3 p) { return together(parts, p, k); });
    }
    void model() {
        auto both = [](std::vector<Part> left) { // Copies left side parts to the right.
            size_t n = left.size();
            for (size_t i = 0; i < n; i++) {
                Part p = left[i];
                p.joint += p.joint >= 5 ? 3 : 0;
                p.a.x = -p.a.x, p.b.x = -p.b.x;
                left.push_back(p);
            }
            return left;
        };
        auto with = [](std::vector<Part> a, const std::vector<Part>& b) {
            a.insert(a.end(), b.begin(), b.end());
            return a;
        };
        const Vec3 torso{1, 1, .7f};
        // An oilskin jacket, belted, with a strap across the chest.
        auto jacket = with({{0, {0, -.05f, 0}, {0, .06f, 0}, .17f, .15f, {1, 1, .92f}},
                            {1, {0, 0, 0}, {0, .1f, 0}, .135f, .142f, {1, 1, .74f}},
                            {2, {0, 0, 0}, {0, .11f, 0}, .15f, .16f, torso},
                            {2, {-.045f, .07f, .045f}, {.045f, .07f, .045f}, .082f, .082f},
                            {2, {-.12f, .165f, -.005f}, {.12f, .165f, -.005f}, .066f, .066f},
                            {3, {0, -.03f, -.005f}, {0, .012f, 0}, .078f, .07f}},
                           both({{5, {0, .005f, 0}, {0, -.25f, 0}, .066f, .052f}, {6, {0, 0, 0}, {0, -.2f, 0}, .053f, .043f}, {6, {0, -.19f, 0}, {0, -.215f, 0}, .046f, .047f}}));
        auto cloth = with(jacket, both({{11, {0, .02f, 0}, {0, -.12f, 0}, .1f, .1f}})); // The hem moves with the legs.
        sew("jacket", 0xb9791f, .62f, 0, cloth, .011f, [&](Vec3 p) {
            float folds = (fbm({p.x * 9, p.y * 22, p.z * 9}, 3) - .44f) * .016f;
            return std::max(together(jacket, p, .045f) - folds, .838f - p.y); // Cut straight at the hem.
        });
        auto trousers = with({{0, {-.05f, -.03f, 0}, {.05f, -.03f, 0}, .125f, .125f, {1, 1, .74f}}},
                             both({{11, {0, 0, 0}, {0, -.4f, 0}, .092f, .062f}, {12, {0, 0, 0}, {0, -.18f, -.008f}, .062f, .06f}, {12, {0, -.18f, -.008f}, {0, -.33f, 0}, .06f, .046f}}));
        plain("trousers", 0x2d333c, .85f, 0, trousers, .015f, .04f);
        auto boots = both({{12, {0, -.25f, 0}, {0, -.36f, 0}, .062f, .052f}, {13, {0, .02f, -.012f}, {0, -.012f, -.02f}, .05f, .05f},
                           {13, {0, -.025f, -.02f}, {0, -.034f, .135f}, .044f, .036f, {1.05f, 1, 1}}});
        plain("boots", 0x4a2f1f, .6f, 0, boots, .011f, .03f);
        auto hands = both({{7, {0, .02f, 0}, {0, -.02f, 0}, .026f, .028f}, {7, {0, -.02f, .004f}, {0, -.075f, .006f}, .036f, .03f, {.55f, 1, 1}},
                           {7, {0, -.085f, .008f}, {.006f, -.145f, .014f}, .03f, .02f, {.5f, 1, 1.1f}}, {7, {0, -.02f, .03f}, {.004f, -.075f, .056f}, .013f, .011f}});
        plain("hands", 0xd9a07c, .55f, 0, hands, .008f, .012f);
        std::vector<Part> head{{3, {0, -.02f, 0}, {0, .1f, .005f}, .05f, .048f},
                               {4, {0, .115f, .0f}, {0, .125f, -.012f}, .098f, .1f, {.84f, 1.04f, .98f}},
                               {4, {0, .06f, .032f}, {0, .035f, .056f}, .064f, .038f, {.92f, 1, 1}},
                               {4, {0, .108f, .1f}, {0, .072f, .117f}, .009f, .0125f},
                               {4, {-.03f, .118f, .086f}, {.03f, .118f, .086f}, .014f, .014f},
                               {4, {-.04f, .068f, .066f}, {.04f, .068f, .066f}, .024f, .024f},
                               {4, {-.018f, .041f, .092f}, {.018f, .041f, .092f}, .0085f, .0085f},
                               {4, {-.083f, .095f, -.002f}, {-.085f, .07f, .002f}, .015f, .01f, {.5f, 1, 1}},
                               {4, {.083f, .095f, -.002f}, {.085f, .07f, .002f}, .015f, .01f, {.5f, 1, 1}}};
        const Vec3 eye{.033f, .094f, .0815f};
        auto local = [&](Vec3 p) { return p - bind.points[4]; };
        auto skin = [&](Vec3 p) {
            Vec3 q = local(p), e{std::abs(q.x) - eye.x, q.y - eye.y, q.z - eye.z};
            // Lids: a shell around each eye. An almond opening goes through lids and skin.
            float face = blendMin(together(head, p, .03f), length(e) - .0196f, .008f);
            float open = std::max(std::abs(e.y - e.x * .1f) * 1.75f + std::abs(e.x) * .72f - .0132f, -q.z);
            return std::max(face, -open);
        };
        sew("face", 0xd9a07c, .52f, 0, head, .0055f, skin);
        for (float s : {-1.f, 1.f}) {
            Vec3 c{s * eye.x, eye.y, eye.z}, iris = c + Vec3{0, -.001f, .0108f};
            plain("eye", 0xe8e4dc, .2f, 0, {{4, c, c, .0172f, .0172f}}, .004f, .001f);
            plain("iris", 0x3b5a3c, .15f, 0, {{4, iris, iris, .0081f, .0081f, {1, 1, .85f}}}, .0022f, .001f);
            Vec3 pupil = c + Vec3{0, -.001f, .0152f};
            plain("pupil", 0x060606, .1f, 0, {{4, pupil, pupil, .0036f, .0036f, {1, 1, .8f}}}, .0012f, .001f);
        }
        // Lips and brows follow the skin: a thin layer over it, cut to their outline.
        auto layer = [&](const char* name, Color c, float thick, auto outline) {
            sew(name, c, .55f, 0, {{4, {-.055f, .04f, .09f}, {.055f, .125f, .09f}, .03f, .03f}}, .0028f, [&](Vec3 p) {
                Vec3 q = local(p);
                return std::max({skin(p) - thick, outline(Vec3{std::abs(q.x), q.y, 0}), .05f - q.z});
            });
        };
        layer("lips", 0xad6353, .0028f, [](Vec3 q) { return std::abs(q.y - .0415f) + q.x * .28f - .0074f; });
        layer("brows", 0x5a2c16, .0026f, [](Vec3 q) { return capsule(q, {.017f, .1205f, 0}, {.05f, .1225f, 0}, .0046f, .0022f); });
        std::vector<Part> hair{{4, {0, .13f, -.012f}, {0, .125f, -.022f}, .111f, .112f, {.87f, 1.03f, 1}}, {4, {0, .13f, -.125f}, {0, .125f, -.14f}, .034f, .03f},
                               {4, {0, .12f, -.145f}, {0, .03f, -.175f}, .034f, .038f}, {4, {0, .03f, -.175f}, {0, -.07f, -.165f}, .038f, .014f},
                               {4, {0, .07f, -.07f}, {0, .04f, -.05f}, .05f, .03f},
                               {4, {-.079f, .15f, .042f}, {-.0805f, .045f, .042f}, .01f, .0035f}, {4, {.079f, .15f, .042f}, {.0805f, .045f, .042f}, .01f, .0035f}};
        sew("hair", 0x8a3f1c, .42f, 0, hair, .0052f, [&](Vec3 p) {
            Vec3 q = local(p);
            // Combed back: grooves run from the forehead to the tie. They bend with a little noise.
            float around = std::atan2(q.x, q.y - .09f), comb = std::sin(around * 21 + fbm(q * 28, 2) * 3) * .0021f;
            float cap = std::max(measure(hair[0], p) + comb, .74f * (q.z - .03f) - .67f * (q.y - .131f) - std::abs(q.x) * .1f);
            float tail = blendMin(measure(hair[2], p), measure(hair[3], p), .02f) + std::sin(q.x * 330 + q.y * 25) * .0024f;
            float d = blendMin(blendMin(cap, measure(hair[1], p), .015f), measure(hair[4], p) + comb, .03f);
            return std::min({blendMin(d, tail, .008f), measure(hair[5], p), measure(hair[6], p)});
        });
        // Leather hugs the jacket: a thin shell around it, cut to a band.
        sew("leather", 0x3d2417, .55f, 0, jacket, .0085f, [&](Vec3 p) {
            float shell = together(jacket, p, .045f) - .012f;
            Vec3 c = p - bind.points[2];
            float belt = std::abs(p.y - .985f) - .021f;
            float strap = std::max(std::abs(dot(c, unit(Vec3{.62f, .78f, 0})) - .045f) - .019f, std::abs(p.x) - .16f);
            return std::max({shell, std::min(belt, strap), std::abs(p.x) - .19f});
        });
        plain("satchel", 0x5b3a24, .7f, 0, {{0, {.17f, -.05f, -.075f}, {.17f, .03f, -.075f}, .075f, .07f, {.55f, 1, 1.15f}}, {0, {.185f, .02f, -.12f}, {.185f, .02f, -.03f}, .035f, .035f, {.8f, 1, 1}}}, .011f, .02f);
        plain("brass", 0xc9963f, .3f, .9f, {{0, {0, .035f, .118f}, {0, .035f, .124f}, .02f, .02f, {1.2f, 1, .5f}}, {2, {-.095f, .1f, .118f}, {-.095f, .135f, .114f}, .013f, .013f}}, .005f, .002f);
    }
};
} // namespace ember
