s=open('../../Runtime/src/lighting.cpp',newline='').read().replace('\r\n','\n')
def r(a,b,n=1):
    global s
    assert s.count(a)==n,(s.count(a),a)
    s=s.replace(a,b)
r('#include "internal.hpp"\n','#include "internal.hpp"\n#include "lab.hpp"\n')
# prepass / color / shadows of batches
r('bgfx::setState(depth ? BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS : lit | (wire ? BGFX_STATE_PT_LINES : 0));\n        d.setSway();',
 'const uint64_t faces = lab.cull && !holes && !blades && !flat && !look.fading ? lab.cull == 1 ? BGFX_STATE_CULL_CW : BGFX_STATE_CULL_CCW : 0;\n        bgfx::setState((depth ? BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS : lit | (wire ? BGFX_STATE_PT_LINES : 0)) | faces);\n        if (lab.nothing & (depth ? 2 : 1))\n            bgfx::setScissor(0, 0, 1, 1);\n        if (lab.skip & (flat ? 2 : 1)) { bgfx::discard(); continue; }\n        d.setSway();')
r('bgfx::setState(state);\n        if (blades)','bgfx::setState(state | (lab.cull && !look.material && !blades ? lab.cull == 1 ? BGFX_STATE_CULL_CW : BGFX_STATE_CULL_CCW : 0));\n        if (lab.nothing & 4)\n            bgfx::setScissor(0, 0, 1, 1);\n        if (blades)')
# program choice
r('flat ? d.extra.at(depth ? "depth" :','flat ? d.extra.at(depth ? lab.ge ? "depth ge" : "depth" :')
r('depth ? "many depth" : "many")','depth ? lab.pos ? "many shadow" : "many depth" : lab.flat & 1 ? "many depth" : "many")')
r('one ? (depth ? d.prepass : d.lit)','one ? (depth || lab.flat & 1 ? d.prepass : d.lit)')
r('d.extra["depth"] = program(root, "farpass", "impostor");','d.extra["depth"] = program(root, "farpass", "impostor");\n    d.extra["depth ge"] = program(root, "farpassge", "impostor");')
# position stream
r('        if (auto m = models.find(key); m != models.end()) {\n            auto& l = shapes.at(key).levels.at(level);','        if (auto m = depthOnly && lab.pos && places.contains(key) ? places.find(key) : models.find(key); m != models.end() && m != places.end()) {\n            auto& l = shapes.at(key).levels.at(level);')
r('        auto h = bgfx::createVertexBuffer(bgfx::copy(upload.data(), uint32_t(upload.size() * sizeof(LitVertex))), layout);\n',
'''        auto h = bgfx::createVertexBuffer(bgfx::copy(upload.data(), uint32_t(upload.size() * sizeof(LitVertex))), layout);
        if (shape.grassCounts.empty()) {
            std::vector<Vec3> only;
            for (auto& p : upload)
                only.push_back(p.pos);
            bgfx::VertexLayout three;
            three.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
            if (places.contains(key))
                bgfx::destroy(places[key]);
            places[key] = bgfx::createVertexBuffer(bgfx::copy(only.data(), uint32_t(only.size() * sizeof(Vec3))), three);
        }
''')
r('    void bind(const std::string& key, uint8_t level, bool depthOnly = false) const {','    std::map<std::string, bgfx::VertexBufferHandle> places;\n    void bind(const std::string& key, uint8_t level, bool depthOnly = false) const {')
# order
r('        std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return *a.look < *b.look; });','''        if (lab.near_)
            std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return std::tuple(a.look->impostor != nullptr, a.look->level) < std::tuple(b.look->impostor != nullptr, b.look->level); });
        else
        std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return *a.look < *b.look; });''')
# far cascade
r('    for (uint16_t c = 0; c < 3; c++) {\n        auto view = uint16_t(first + c);\n        bgfx::setViewName(view, c == 0','    lab.frame++;\n    const uint16_t suns = lab.farSun == 2 || (lab.farSun == 1 && lab.frame & 1) ? 2 : 3;\n    if (suns == 2)\n        bgfx::setViewClear(uint16_t(first + 2), BGFX_CLEAR_NONE);\n    for (uint16_t c = 0; c < suns; c++) {\n        auto view = uint16_t(first + c);\n        bgfx::setViewName(view, c == 0')
r('        for (uint16_t c = 0; c < 3; c++)\n            draws += drawCasters(','        for (uint16_t c = 0; c < suns; c++)\n            draws += drawCasters(')
r('auto pickShadow = [&](const Shape& s, int n, float scale, int c) { return coarser(s, n, texel[c] / scale); };','auto pickShadow = [&](const Shape& s, int n, float scale, int c) { return coarser(s, n, texel[c] / scale); };\n        for (auto& t : texel)\n            t *= float(std::max(1, lab.texelBias));\n        if (lab.texelBias < 0)\n            texel[2] *= float(-lab.texelBias);')
# hdr
r('                          : desc.format == F::RGBA16F ? bgfx::TextureFormat::RGBA16F','                          : desc.format == F::RGBA16F ? lab.hdr ? bgfx::TextureFormat::RG11B10F : bgfx::TextureFormat::RGBA16F')
r('    bool changed = d.targets.size() != plan.slots.size()','    static int labHdr = 0;\n    bool changed = std::exchange(labHdr, lab.hdr) != lab.hdr || d.targets.size() != plan.slots.size()')
r('vec4("u_upper", picked.upper, 0, 0, 0);','auto& e = d.bounds.at(picked.model).extent;\n            const float by = lab.trim ? 1 / d.shapes.at(picked.model).radius : 0;\n            vec4("u_upper", picked.upper, e[0] * by, e[1] * by, e[2] * by);\n            if (lab.trim == 2) { static std::set<std::string> told; if (told.insert(picked.model).second) printf("BOX %s extent %.2f %.2f %.2f radius %.2f\\n", picked.model.c_str(), e[0], e[1], e[2], 1 / by); }')
r('other ? d.lit : o.terrain ? d.ground :','other ? d.lit : o.terrain ? (lab.flat & 2 ? d.prepass : d.ground) :')
r('        if (cam.ortho <= 0 && !over) { // The environment','        if (cam.ortho <= 0 && !over && !(lab.flat & 4)) { // The environment')
r('    d.extra["depth"] = program(root, "farpass", "impostor");','    d.extra["far2"] = program(root, "farlit2", "impostor"), d.extra["far3"] = program(root, "farlit3", "impostor"), d.extra["far4"] = program(root, "farlit4", "impostor");\n    d.extra["depth"] = program(root, "farpass", "impostor");')
r('nearest != UINT16_MAX ? "color after depth" : "color")','nearest != UINT16_MAX ? lab.imp == 1 ? "far2" : lab.imp == 3 ? "far4" : lab.imp == 2 ? "far3" : "color after depth" : "color")')
r('        post.ssao = false, post.contact = 0;\n    if (!levels.rays)','        lab.pre ? (post.aoStrength = 0) : float(post.ssao = false), post.contact = 0;\n    if (!levels.rays)')
r('            size_t unique = meshopt_generateVertexRemap(order.data(), nullptr, v.size(), v.data(), v.size(), sizeof(LitVertex));','''            size_t unique = meshopt_generateVertexRemap(order.data(), nullptr, v.size(), v.data(), v.size(), sizeof(LitVertex));
            if (getenv("MESHES")) {
                printf("MESH %s all levels %zu corners, %zu unique;", key.c_str(), v.size(), unique);
                for (auto& l : mesh.levels) {
                    std::vector<unsigned> o(l.count);
                    auto* f = v.data() + l.first;
                    const size_t full = meshopt_generateVertexRemap(o.data(), nullptr, l.count, f, l.count, sizeof(LitVertex));
                    std::vector<Vec3> at; for (size_t i = 0; i < l.count; i++) at.push_back(f[i].pos);
                    const size_t place = meshopt_generateVertexRemap(o.data(), nullptr, l.count, at.data(), l.count, sizeof(Vec3));
                    struct Less { Vec3 p, n; float u, v; }; std::vector<Less> less; for (size_t i = 0; i < l.count; i++) less.push_back({f[i].pos, f[i].normal, f[i].u, f[i].v});
                    const size_t noTangent = meshopt_generateVertexRemap(o.data(), nullptr, l.count, less.data(), l.count, sizeof(Less));
                    printf(" [%u tris %zu full %zu without tangent %zu places]", l.count / 3, full, noTangent, place);
                }
                printf("\\n");
            }''')
r('''                if (by >> (1 + c) & 1)
                    casters[c][{pick.model, steps[c], nullptr, holesOf(o.material)}].push_back(instance(poses[i].m, o.material));''','''                if (by >> (1 + c) & 1) {
                    if (lab.fast & 1) {
                        const auto* holes = holesOf(o.material);
                        auto& last = lastCast[c];
                        if (!last.to || last.model != pick.model || last.level != steps[c] || last.holes != holes)
                            last = {pick.model, steps[c], holes, &casters[c][{pick.model, steps[c], nullptr, holes}]};
                        last.to->push_back(instance(poses[i].m, o.material));
                    } else
                    casters[c][{pick.model, steps[c], nullptr, holesOf(o.material)}].push_back(instance(poses[i].m, o.material));
                }''')
r('''        std::vector<bool> visible;
''','''        struct LastCast { const std::string* model = nullptr; int level = 0; const Material* holes = nullptr; std::vector<Instance>* to = nullptr; } lastCast[3];
        const Material* wantedLast = nullptr;
        lastSeen = {};
        std::vector<bool> visible;
''')
r('''        seen[lookOf(c, m)].push_back(one);
''','''        const Look look = lookOf(c, m);
        if (lab.fast & 2) {
            if (!lastSeen.to || lastSeen.look < look || look < lastSeen.look)
                lastSeen = {look, &seen[look]};
            lastSeen.to->push_back(one);
            return;
        }
        seen[look].push_back(one);
''')
r('    void queue(const Choice& c, const Material& m, Instance one) {','    struct LastSeen { Look look{}; std::vector<Instance>* to = nullptr; } lastSeen;\n    void queue(const Choice& c, const Material& m, Instance one) {')
r('        for (auto* key : {&m.texture, &m.surface, &m.normal, &m.occlusion, &m.emission})\n            want(*key, pixels, uv);','        if (lab.fast & 4)\n            return;\n        for (auto* key : {&m.texture, &m.surface, &m.normal, &m.occlusion, &m.emission})\n            want(*key, pixels, uv);')
r('''        seen.clear(), others.clear()''','''        if (lab.fast & 8)
            for (auto* all : {&seen, &casters[0], &casters[1], &casters[2]})
                for (auto& [look, copies] : *all)
                    copies.clear(), spare.push_back(std::move(copies));
        seen.clear(), others.clear()''')
r('    struct LastSeen { Look look{};','''    // The memory of batches of the last picture. The largest is used first.
    std::vector<std::vector<Instance>> spare;
    std::vector<Instance>& slot(Batches& all, const Look& look) {
        auto [it, fresh] = all.try_emplace(look);
        if (fresh && !spare.empty()) {
            auto best = std::ranges::max_element(spare, {}, [](auto& v) { return v.capacity(); });
            it->second = std::move(*best), spare.erase(best);
        }
        return it->second;
    }
    struct LastSeen { Look look{};''')
r('holes, &casters[c][{pick.model, steps[c], nullptr, holes}]};','holes, &slot(casters[c], {pick.model, steps[c], nullptr, holes})};')
r('lastSeen = {look, &seen[look]};','lastSeen = {look, &slot(seen, look)};')
r('        std::vector<Plain> plains(poses.size());','        static std::vector<Plain> keptPlains;\n        std::vector<Plain> ownPlains;\n        auto& plains = lab.fast & 8 ? keptPlains : ownPlains;\n        plains.resize(poses.size());\n        if (lab.fast & 8)\n            for (auto& p : plains) p = {};')
r('        std::vector<Seen> inView; // Until','        static std::vector<Seen> keptView;\n        std::vector<Seen> ownView;\n        auto& inView = lab.fast & 8 ? keptView : ownView;\n        inView.clear(); // Until')
r('    bgfx::setViewRect(color, 0, 0, w, h);\n    if (framebuffer','    bgfx::setViewMode(color, lab.seq && mode == Mode::Depth ? bgfx::ViewMode::Sequential : bgfx::ViewMode::Default);\n    bgfx::setViewRect(color, 0, 0, w, h);\n    if (framebuffer')
# roots
r('const float row[12]{r.at.x, r.at.y, r.at.z, r.size, std::cos(r.turn), std::sin(r.turn), shadeOf(r), float(r.index), float(r.kind), float(s)};\n                        std::copy(row, row + 12, out);\n                    }',
'''const float row[12]{r.at.x, r.at.y, r.at.z, r.size, std::cos(r.turn), std::sin(r.turn), shadeOf(r), float(r.index), float(r.kind), float(s), lab.hide && r.index < lab.hidden.size() && lab.hidden[r.index] ? 1.f : 0.f};
                        std::copy(row, row + 12, out);
                    }
                if (lab.sortRoots) {
                    struct Row { float v[12]; };
                    auto* rows = reinterpret_cast<Row*>(memory->data);
                    std::sort(rows, rows + roots.size(), [&](const Row& a, const Row& b) {
                        auto away = [&](const Row& r) { return std::hypot(r.v[0] - labEye[0], r.v[1] - labEye[1], r.v[2] - labEye[2]); };
                        return away(a) < away(b);
                    });
                }''')
r('        bgfx::VertexBufferHandle card = BGFX_INVALID_HANDLE; // The roots, for cs_plants.sc.','        float labEye[3]{};\n        int labWas = 0;\n        bgfx::VertexBufferHandle card = BGFX_INVALID_HANDLE; // The roots, for cs_plants.sc.')
r('        const auto startPick = sample ? Clock::now() : Clock::time_point{};','''        if (const int now = lab.hide * 2 + lab.sortRoots; now != ground.labWas) {
            ground.labWas = now;
            bx::store(ground.labEye, eye); // The ground of the test levels stands at 0.
            if (bgfx::isValid(ground.card))
                bgfx::destroy(ground.card), ground.card = BGFX_INVALID_HANDLE;
        }
        if (lab.find && !lab.depth.empty()) {
            lab.find = false, lab.tested = lab.gone = lab.inView = lab.goneMeshes = lab.inMeshes = 0;
            lab.hidden.assign(ground.roots.size(), 0);
            const int w = lab.w, h = lab.h;
            for (auto& r : ground.roots) {
                if (r.index >= plantLimit)
                    continue;
                auto& kind = kinds[size_t(r.kind)];
                const auto at = bx::mul(vec(r.at), pose.m);
                const float away = bx::length(bx::sub(at, eye)), size = r.size * std::min(1.f, (kind.distance - away) / (kind.distance * .15f));
                if (size <= 0)
                    continue;
                const float c = std::cos(r.turn) * size, s = std::sin(r.turn) * size;
                bool any = false, shows = false;
                float biggest = 0;
                for (auto& p : parts[size_t(r.kind)]) {
                    const auto o = p.center;
                    const bx::Vec3 center{o.x * c - o.z * s + at.x, o.y * size + at.y, o.z * c + o.x * s + at.z};
                    const float round = p.radius * size + kind.sway * reach[size_t(r.kind)] * size;
                    if (!camera.sees(center, round))
                        continue;
                    any = true;
                    biggest = std::max(biggest, 2 * p.radius * size * lens.perMeter / bx::length(bx::sub(center, eye)));
                    // The nearest place of the ball, and a box around it on the screen.
                    float lo[2]{1e9f, 1e9f}, hi[2]{-1e9f, -1e9f}, closest = 1;
                    bool crosses = false;
                    for (int k = 0; k < 8 && !crosses; k++) {
                        const float q[4]{center.x + (k & 1 ? round : -round), center.y + (k & 2 ? round : -round), center.z + (k & 4 ? round : -round), 1};
                        float v[4];
                        bx::vec4MulMtx(v, q, labVP.m);
                        if (v[3] < .1f || v[2] < 0) { crosses = true; break; }
                        const float x = (v[0] / v[3] * .5f + .5f) * w, y = (.5f - v[1] / v[3] * .5f) * h;
                        lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x), lo[1] = std::min(lo[1], y), hi[1] = std::max(hi[1], y), closest = std::min(closest, v[2] / v[3]);
                    }
                    if (crosses) { shows = true; continue; }
                    for (int y = std::max(0, int(lo[1]) - 1); y <= std::min(h - 1, int(hi[1]) + 1) && !shows; y++)
                        for (int x = std::max(0, int(lo[0]) - 1); x <= std::min(w - 1, int(hi[0]) + 1); x++)
                            if (lab.depth[size_t(y) * size_t(w) + size_t(x)] >= closest) { shows = true; break; }
                }
                lab.tested++, lab.inView += any, lab.gone += any && !shows;
                const bool mesh = biggest > detail * stretch * used * picture;
                lab.inMeshes += any && mesh, lab.goneMeshes += any && mesh && !shows;
                if (r.index < lab.hidden.size())
                    lab.hidden[r.index] = any && !shows;
            }
        }
        const auto startPick = sample ? Clock::now() : Clock::time_point{};''')
r('        const Sides camera(cameraVP, homogeneous);\n        auto sun = bx::normalize(vec(level.sun));','        const Sides camera(cameraVP, homogeneous);\n        labVP = cameraVP;\n        auto sun = bx::normalize(vec(level.sun));')
r('    std::optional<size_t> gather(','    Matrix labVP;\n    std::optional<size_t> gather(')
r('            screen(c, "Nearest depth", "copy", w, h, {depth}, {w, h}, clamp | BGFX_SAMPLER_POINT);','''            screen(c, "Nearest depth", "copy", w, h, {depth}, {w, h}, clamp | BGFX_SAMPLER_POINT);
            if (lab.grab) {
                lab.grab = false, lab.w = w, lab.h = h;
                const auto back = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::R32F, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
                bgfx::blit(200, {.handle = back}, {.handle = bgfx::TextureHandle{c.texture(*copied)}});
                lab.back = back.idx;
            }''')
# timers in gather
def mark(before,n):
    r(before,f'        labMark({n});\n'+before)
r('        ENGINE_PROFILE("Collect draws");','''        ENGINE_PROFILE("Collect draws");
        auto labLast = Clock::now();
        auto labMark = [&](int n) { const auto now = Clock::now(); lab.t[n] = elapsed(labLast), labLast = now; };''')
mark('        static std::vector<Plain> keptPlains;\n',0)
mark('        std::vector<bool> visible;\n        for (size_t i = 0; i < poses.size(); i++) {',1)
mark('        for (auto& [i, ground] : grounds)\n            if (visible[i])\n                testable +=',2)
mark('        // The coverage grid is complete.',3)
mark('        for (auto& s : inView)\n            if (s.hidden)',4)
mark('        shown = visible;\n',5)
r('radius_, seen_','radius_, seen_',1)
r('mostKinds> sizes;','mostKinds> sizes;')
open('lighting.cpp','w').write(s)
