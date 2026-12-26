#include <engine/math.hpp>
#include <engine/tool.hpp>
#include <format>
using namespace engine;
namespace {
struct Code : Tool {
    int count = 8;
    float radius = 5, part = 360;
    bool turn = true;
    std::string middle;
    void draw(ToolWindow& window) override {
        window.text("Puts copies of the selected objects in a ring. Without a middle, the ring begins at the object and lies to its left.");
        window.whole("Copies", count, 1, 200);
        window.number("Radius", radius, .1f, 1000);
        window.number("Degrees", part, 1, 360);
        window.toggle("Turn them", turn);
        window.object("Middle", middle);
        if (!window.button("Make the ring"))
            return;
        std::vector<int> from;
        for (int i : window.selection())
            if (window.level().objects[size_t(i)].parent < 0)
                from.push_back(i);
        if (from.empty())
            return window.say("Select an object that is in no other object");
        Level next = window.level();
        std::set<int> made;
        for (int i : from) {
            const auto start = next.objects[size_t(i)].transform;
            Vec3 center = start.position - Vec3{radius, 0, 0};
            float first = 0;
            for (auto& o : window.level().objects)
                if (!middle.empty() && o.name == middle) {
                    center = o.transform.position;
                    const auto away = start.position - center;
                    first = std::hypot(away.x, away.z) > .001f ? std::atan2(away.z, away.x) : 0;
                    break;
                }
            std::vector<int> whole;
            size_t at = 0;
            for (int k = 0; k < int(window.level().objects.size()); k++)
                for (int up = k; up >= 0; up = window.level().objects[size_t(up)].parent)
                    if (up == i) {
                        if (k == i)
                            at = whole.size();
                        whole.push_back(k);
                        break;
                    }
            const int steps = part >= 360 ? count + 1 : count;
            for (int k = 1; k <= count; k++) {
                const float by = part / 180 * pi * float(k) / float(steps), angle = first + by;
                const auto copy = duplicateObjects(next, whole)[at];
                auto& t = next.objects[size_t(copy)].transform;
                t = start;
                t.position = {center.x + std::cos(angle) * radius, start.position.y, center.z + std::sin(angle) * radius};
                if (turn)
                    t.rotation.y += by;
                made.insert(copy);
            }
        }
        window.change(std::move(next), std::format("{} copies", made.size()));
        window.select(made);
    }
};
ToolScript tool({"Ring of copies", "Puts copies of an object in a ring or an arc", makeTool<Code>});
}
