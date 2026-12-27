#include <engine/take.hpp>
#include <bx/math.h>
#include <cctype>
#include <cstring>
namespace engine {
TakeWalk TakeWalk::next(Vec3 to, float turn, float seconds) const {
    // Not at each small change of the speed: it begins later than it ends.
    const float speed = length(flat(to - feet)) / seconds;
    const Way now = speed > (way == Runs ? 4.2f : 4.8f) ? Runs : speed > (way == Stands ? .5f : .2f) ? Walks : Stands;
    return now == way ? TakeWalk{to, turn, way, before, since + seconds} : TakeWalk{to, turn, now, way, 0};
}
static Matrix between(const Matrix& a, const Matrix& b, float part) {
    if (!std::memcmp(&a, &b, sizeof(Matrix)))
        return b;
    Matrix out = b;
    for (int row = 0; row < 4; row++) {
        const auto *p = &a.m[row * 4], *q = &b.m[row * 4];
        const Vec3 from{p[0], p[1], p[2]}, to{q[0], q[1], q[2]};
        if (row == 3 && length(to - from) > 5) // More than 600 m/s: it jumps to another place.
            return b;
        auto now = mix(from, to, part);
        if (row < 3) // It turns, and keeps its size.
            now = unit(now, to) * mix(length(from), length(to), part);
        out.m[row * 4] = now.x, out.m[row * 4 + 1] = now.y, out.m[row * 4 + 2] = now.z;
    }
    return out;
}
TakeStep between(const TakeStep& a, const TakeStep& b, float part) {
    auto out = b;
    if (part >= 1)
        return out;
    for (size_t i = 0; i < std::min(a.poses.size(), b.poses.size()); i++)
        out.poses[i] = between(a.poses[i], b.poses[i], part);
    const auto back = [&](Motion::Layer& now, const Motion::Layer& was) {
        if (now.clip == was.clip && now.time >= was.time) // Else it began again.
            now.time = mix(was.time, now.time, part), now.weight = mix(was.weight, now.weight, part);
    };
    for (auto& [i, motion] : out.motions)
        if (auto was = a.motions.find(i); was != a.motions.end()) {
            for (size_t k = 0; k < std::min(motion.layers.size(), was->second.layers.size()); k++)
                back(motion.layers[k], was->second.layers[k]);
            for (size_t k = 0; k < std::min(motion.parts.size(), was->second.parts.size()); k++)
                back(motion.parts[k].layer, was->second.parts[k].layer);
            if (motion.nodes.size() == was->second.nodes.size())
                for (size_t k = 0; k < motion.nodes.size(); k++)
                    motion.nodes[k] = between(was->second.nodes[k], motion.nodes[k], part);
        }
    const bool jumps = length(b.walk.feet - a.walk.feet) > 5;
    if (!jumps) {
        out.walk.feet = mix(a.walk.feet, b.walk.feet, part), out.walk.yaw = a.walk.yaw + wrap(b.walk.yaw - a.walk.yaw) * part;
        out.eye.eye = mix(a.eye.eye, b.eye.eye, part), out.eye.target = mix(a.eye.target, b.eye.target, part), out.eye.fov = mix(a.eye.fov, b.eye.fov, part);
    }
    return out;
}
TakeFigure::TakeFigure(Level& level, const std::string& name, const std::function<std::vector<std::string>(size_t)>& clips) {
    if (name.empty())
        return;
    const auto found = std::ranges::find(level.objects, name, &Object::name);
    if (found == level.objects.end())
        throw std::runtime_error("The scene has no object " + name + " for the figure of the player");
    found->visible = true;
    object = size_t(found - level.objects.begin());
    const auto all = clips(*object);
    const auto pick = [&](std::initializer_list<const char*> words) {
        for (std::string word : words)
            for (auto& clip : all)
                if (std::search(clip.begin(), clip.end(), word.begin(), word.end(), [](unsigned char a, char b) { return std::tolower(a) == b; }) != clip.end())
                    return clip;
        return std::string{};
    };
    names[TakeWalk::Stands] = pick({"idle", "stand"}), names[TakeWalk::Walks] = pick({"walk", "run"}), names[TakeWalk::Runs] = pick({"run", "sprint", "walk"});
}
void TakeFigure::put(const Level& level, TakeStep& step, float seconds) const {
    if (!object || *object >= step.poses.size())
        return;
    const auto& o = level.objects[*object];
    const auto ahead = heading(step.walk.yaw);
    const auto old = step.poses[*object];
    const auto size = [&](int row) { return length(Vec3{old.m[row * 4], old.m[row * 4 + 1], old.m[row * 4 + 2]}); };
    const Vec3 at = step.walk.feet + Vec3{0, o.model.starts_with('@') ? size(1) / 2 : 0, 0};
    const Vec3 rows[]{Vec3{ahead.z, 0, -ahead.x} * size(0), Vec3{0, size(1), 0}, ahead * size(2), at};
    Matrix now = old, inverse, by;
    for (int row = 0; row < 4; row++)
        now.m[row * 4] = rows[row].x, now.m[row * 4 + 1] = rows[row].y, now.m[row * 4 + 2] = rows[row].z;
    bx::mtxInverse(inverse.m, old.m), bx::mtxMul(by.m, inverse.m, now.m);
    for (size_t i = *object; i < std::min(level.objects.size(), step.poses.size()); i++) {
        int up = int(i);
        while (up >= 0 && size_t(up) != *object)
            up = level.objects[size_t(up)].parent;
        if (up >= 0) {
            const auto was = step.poses[i];
            bx::mtxMul(step.poses[i].m, was.m, by.m);
        }
    }
    auto& w = step.walk;
    if (names[w.way].empty())
        return;
    auto& layers = step.motions[*object].layers;
    layers.clear();
    if (const auto& last = names[w.before]; !last.empty() && w.since < .2f)
        layers.push_back({last, 1, 0, true, seconds, 1});
    layers.push_back({names[w.way], 1, 0, true, seconds, layers.empty() ? 1 : w.since / .2f});
}
Sequence::Place placesOf(const Level& level, const TakeStep& step) {
    return [&](const std::string& name) -> std::optional<Matrix> {
        if (name == "Player")
            return pose(step.walk.feet, Quat::axis({0, 1, 0}, step.walk.yaw));
        const auto found = std::ranges::find(level.objects, name, &Object::name);
        const auto i = size_t(found - level.objects.begin());
        return found == level.objects.end() || i >= step.poses.size() ? std::nullopt : std::optional{step.poses[i]};
    };
}
} // namespace engine
