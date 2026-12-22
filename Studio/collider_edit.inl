    // Slot 0 is the editable primary primitive. Other slots match the sensor callback.
    int shapeOwner = -1, shapeSlot = -1;
    void finishShapeEdit() {
        shapeOwner = shapeSlot = -1;
    }
    void editShape(int slot) {
        shapeOwner = selected;
        shapeSlot = slot;
        showColliders = true;
        tool = 1;
    }
    static ColliderPart* partAt(Object& o, int slot) {
        if (slot == 0 && o.customShape)
            return &*o.customShape;
        return slot > 0 && size_t(slot) <= o.colliders.size() ? &o.colliders[slot - 1] : nullptr;
    }
    void editPrimary(Object& o) {
        history(level);
        if (o.collider == Collider::Auto)
            o.collider = o.model == "@sphere" ? Collider::Sphere : o.model == "@bean" ? Collider::Capsule : Collider::Box;
        o.customShape = fittedPart(o, o.collider);
        editShape(0);
    }
    void shapeButton(int slot) {
        bool active = selected == shapeOwner && shapeSlot == slot;
        if (ui::SmallButton(active ? "Done editing" : "Edit in viewport")) {
            if (active)
                finishShapeEdit();
            else
                editShape(slot);
        }
    }
    // A selector also works for coincident shapes, or a sensor entirely inside a solid.
    void shapePalette(Object& o) {
        if (!showColliders || o.body == Body::None || o.terrain || (o.collider > Collider::Capsule && o.colliders.empty()) || o.role != GameRole::None) {
            finishShapeEdit();
            return;
        }
        if (shapeOwner != selected || !partAt(o, shapeSlot))
            finishShapeEdit();
        auto label = [&](int slot) {
            auto* p = partAt(o, slot);
            if (!p)
                return std::string("Edit collider");
            bool trigger = slot == 0 ? o.trigger : p->trigger;
            return std::format("{} {}  /  {}", trigger ? "Trigger" : "Collider",
                               slot == 0 ? "main" : std::to_string(slot), shapeNames[int(p->kind)]);
        };
        ui::SetNextWindowPos({vx + 9, vy + 9});
        ui::SetNextWindowBgAlpha(.94f);
        ui::Begin("##shapePalette", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                  ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
        ui::SetNextItemWidth(200 * scaleFactor());
        if (ui::BeginCombo("##shapeTarget", label(shapeSlot).c_str())) {
            if (!o.customShape && o.collider <= Collider::Capsule) {
                if (ui::Selectable("Edit primary shape"))
                    editPrimary(o);
                check.mark("edit primary");
            }
            for (int i = o.customShape ? 0 : 1; i <= int(o.colliders.size()); ++i)
                if (ui::Selectable(label(i).c_str(), shapeSlot == i))
                    editShape(i);
            ui::EndCombo();
        } else
            check.mark("shape selector");
        if (auto* p = partAt(o, shapeSlot)) {
            ui::SameLine();
            if (ui::Button("Done"))
                finishShapeEdit();
            ui::TextDisabled("%s", p->kind == Collider::Sphere ? (tool == 2 ? "No rotation for spheres" : "W Move   R Radius   Esc Done") :
                p->kind == Collider::Capsule && tool == 3 ? "X/Z Radius   Y Height   Esc Done" : "W Move   E Rotate   R Scale   Esc Done");
        }
        ui::End();
    }
    static Vec3 shapeSize(const ColliderPart& p) {
        if (p.kind == Collider::Box)
            return p.size;
        float diameter = p.size.x * 2;
        return {diameter, p.kind == Collider::Sphere ? diameter : p.size.y, diameter};
    }
    static void resizeShape(ColliderPart& p, const ColliderPart& start, Vec3 s) {
        auto limit = [](float v) { return std::clamp(v, .01f, 10000.f); };
        if (p.kind == Collider::Box) {
            p.size = {limit(s.x), limit(s.y), limit(s.z)};
            return;
        }
        // ImGuizmo measures scale from mouse-down. Keep both radial axes tied to that same start.
        float d = start.size.x * 2;
        float diameter = std::abs(s.x - d) > std::abs(s.z - d) ? s.x : s.z;
        if (p.kind == Collider::Sphere && std::abs(s.y - d) > std::abs(diameter - d))
            diameter = s.y;
        p.size.x = std::clamp(diameter * .5f, .01f, 5000.f);
        if (p.kind == Collider::Capsule)
            p.size.y = std::max(2 * p.size.x, limit(s.y));
    }
    // Draw the principal contours. A triangulated sphere hides the handles behind its edges.
    void shapeLines(const Matrix& pose, Vec3 scale, const ColliderPart& p, ImU32 color) {
        Matrix body = pose, m;
        for (int i = 0; i < 3; ++i) {
            body.m[i] /= scale.x;
            body.m[i + 4] /= scale.y;
            body.m[i + 8] /= scale.z;
        }
        Transform t{p.center, p.rotation * (pi / 180.f)};
        bx::mtxMul(m.m, t.matrix().m, body.m);
        if (p.kind == Collider::Box) {
            boxLines(m, {}, p.size * .5f, color);
            return;
        }
        float r = p.size.x;
        Vec3 c = along(m, {}), x = along(m, {r, 0, 0}, 0), y = along(m, {0, r, 0}, 0), z = along(m, {0, 0, r}, 0);
        if (p.kind == Collider::Sphere || p.size.y <= 2 * r) {
            circle(c, x, y, color), circle(c, y, z, color), circle(c, x, z, color);
            return;
        }
        auto offset = along(m, {0, p.size.y * .5f - r, 0}, 0);
        for (float sign : {-1.f, 1.f}) {
            auto end = c + offset * sign;
            circle(end, x, z, color);
            for (auto v : {x, z}) {
                line(c + v * sign - offset, c + v * sign + offset, color);
                auto last = end + v;
                for (int k = 1; k <= 16; ++k) {
                    float a = pi * k / 16;
                    auto next = end + v * std::cos(a) + y * (sign * std::sin(a));
                    line(last, next, color);
                    last = next;
                }
            }
        }
    }
    bool shapeGizmo(Object& o, ColliderPart& p, const Matrix& view, const Matrix& projection,
                    ImGuizmo::OPERATION operation, float* steps) {
        // Physics uses meters relative to the body origin, even on a non-uniformly scaled model.
        auto body = o.transform;
        body.scale = {1, 1, 1};
        Matrix basis = body.matrix(), world;
        Transform t{p.center, p.rotation * (pi / 180.f), shapeSize(p)};
        bx::mtxMul(world.m, t.matrix().m, basis.m);
        if (check.colliderCheck) {
            aim(camera);
            check.where["shape center"] = screenPoint(along(world, {}) - camera.eye);
            check.where["shape ring"] = {std::max(vw, vh) * .06f, 0};
        }
        if (tool == 2 && p.kind == Collider::Sphere)
            return false;
        if (ImGuizmo::Manipulate(view.m, projection.m, operation, worldAxes && tool != 3 ? ImGuizmo::WORLD : ImGuizmo::LOCAL,
                                 world.m, nullptr, steps)) {
            if (!dragging) {
                dragStart = level;
                dragging = true;
            }
            Matrix inverse, relative;
            bx::mtxInverse(inverse.m, basis.m);
            bx::mtxMul(relative.m, world.m, inverse.m);
            auto next = decompose(relative);
            if (tool == 1)
                p.center = next.position;
            else if (tool == 2)
                p.rotation = next.rotation * (180.f / pi);
            else
                resizeShape(p, *partAt(dragStart.objects[selected], shapeSlot), next.scale);
        }
        if (dragging && !ui::IsMouseDown(0)) {
            history(std::move(dragStart));
            dragging = false;
        }
        return ImGuizmo::IsOver() || ImGuizmo::IsUsing();
    }
