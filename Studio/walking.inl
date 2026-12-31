    // Where agents can walk, over the scene. Part of class Studio, see navigation.hpp.
    bool showWalkable = false;
    bool terrainHorizon = true;
    bool occlusion = true; // Of the view, see Lighting::occlusion.
    std::vector<std::shared_ptr<WalkMap>> walkable; // While nothing plays.
    size_t walkableOf = 0;                          // The scene that they are of.
    std::string walkProblem;
    size_t bodiesNow() const { // Another number when a body or the Navigation of the scene changes.
        size_t now = 1;
        auto mix = [&](auto v) { now = now * 1099511628211u ^ std::hash<decltype(v)>{}(v); };
        for (auto& o : level.objects) {
            auto& t = o.transform;
            for (auto* v : {&t.position, &t.rotation, &t.scale})
                mix(v->x), mix(v->y), mix(v->z);
            mix(int(o.body)), mix(int(o.collider)), mix(o.trigger), mix(o.model), mix(o.colliders.size()), mix(o.terrain.get());
            for (auto& c : o.components) {
                mix(c.type);
                if (c.type == "Navigation")
                    for (auto& [name, v] : c.values)
                        mix(v);
            }
        }
        return now;
    }
    void findWalkable() {
        const size_t now = bodiesNow();
        if (now == walkableOf || ui::IsAnyItemActive() || ui::IsMouseDown(0)) // Not at each move of a drag.
            return;
        walkableOf = now, walkable.clear(), walkProblem.clear();
        try {
            std::optional<Physics> bodies;
            for (size_t i = 0; i < level.objects.size(); i++)
                for (auto c : level.objects[i].components)
                    if (c.type == "Navigation") {
                        for (auto& f : findComponent(c.type)->fields)
                            c.values.emplace(f.name, f.value);
                        if (!bodies)
                            bodies.emplace(level);
                        auto at = framePoses.size() > i ? along(framePoses[i], {}) : level.objects[i].transform.position;
                        auto map = walkMap(*bodies, level, at, c);
                        for (size_t k = 0; k < level.objects.size(); k++)
                            for (auto& other : level.objects[k].components)
                                if (other.type == "Obstacle" && level.objects[k].body != Body::None)
                                    if (auto box = bodies->box(k))
                                        map->block(*box, 1);
                        walkable.push_back(std::move(map));
                    }
        } catch (const std::exception& e) {
            walkProblem = e.what();
        }
    }
    void walkLines(const std::vector<Matrix>& poses) {
        if (!showWalkable)
            return;
        auto paint = [&](const WalkMap& map) {
            for (auto& a : map.areas()) {
                ImVec2 p[4];
                bool front = true;
                for (int k = 0; k < 4 && front; k++) {
                    auto at = a[size_t(k)] + Vec3{0, .03f, 0} - lens.eye;
                    front = dot(at, lens.forward) > .05f, p[k] = screenPoint(at);
                }
                if (front)
                    canvas()->AddQuadFilled(p[0], p[1], p[2], p[3], IM_COL32(60, 200, 255, 70));
            }
        };
        if (parts) {
            for (auto& [object, map] : parts->navigation()->maps())
                paint(*map);
            for (auto& [object, route] : parts->navigation()->routes)
                for (size_t k = 1; k < route.points.size(); k++)
                    line(route.points[k - 1].at + Vec3{0, .1f, 0}, route.points[k].at + Vec3{0, .1f, 0}, route.complete ? IM_COL32(255, 220, 80, 255) : IM_COL32(255, 110, 90, 255), 3);
        } else if (!sim) {
            findWalkable();
            for (auto& map : walkable)
                paint(*map);
        }
        for (size_t i = 0; i < level.objects.size() && i < poses.size(); i++)
            for (auto& c : level.objects[i].components)
                if (c.type == "Link") {
                    auto of = [&](const char* name, float otherwise) { return c.values.contains(name) ? c.values.at(name) : otherwise; };
                    auto at = along(poses[i], {});
                    line(at, at + Vec3{of("x", 0), of("y", 0), of("z", 3)}, IM_COL32(120, 255, 150, 255), 3);
                }
    }
