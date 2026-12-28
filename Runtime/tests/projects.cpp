// Tests of what holds a project together: links between objects, joining levels, checking and building.
#include "check.hpp"
#include "../src/internal.hpp"
#include <engine/addon.hpp>
#include <engine/animation.hpp>
#include <engine/checks.hpp>
#include <engine/explore.hpp>
#include <engine/merge.hpp>
#include <engine/shading.hpp>
#include <engine/tool.hpp>
#include <engine/world.hpp>
#include <deque>
#include <random>
static Object thing(const char* name, std::vector<Component> parts) { return thing(name, {}, {1, 1, 1}, Body::None, std::move(parts)); }
constexpr auto none = size_t(-1);
static size_t at(const Level& l, const std::string& name) {
    const auto it = std::ranges::find(l.objects, name, &Object::name);
    return it == l.objects.end() ? none : size_t(it - l.objects.begin());
}
static const Object& named(const Level& l, const std::string& name) { return l.objects.at(at(l, name)); }
static bool has(const std::string& text, std::string_view words) { return text.find(words) != text.npos; }
static std::string why(auto action) { // What the exception says. Empty: there is none.
    try {
        action();
    } catch (const std::exception& e) {
        return e.what();
    }
    return {};
}
struct Nothing : Behaviour {
    explicit Nothing(const Component&) {}
};
static void links() {
    registerComponent({.name = "TestTarget", .help = "For a test", .fields = {ComponentType::Field::object("target", "None: nobody")}, .make = makeBehaviour<Nothing>});
    const auto root = freshFolder("project-test");
    write(root / "a.brain", "say \"Gate\"");
    Level l;
    l.objects = {thing("Gate"), thing("Tree"), thing("Eye", {{"Camera", {}, "", "Gate"}}), thing("Screen", {{"Monitor", {}, "", "Gate"}}), thing("Hand", {{"HandReach", {}, "", "Gate, hand_l"}}),
                 thing("Area", {{"Scatter", {}, "", "Tree x3\nGate\r\nGateway"}}), thing("Look", {{"TestTarget", {}, "", "", {{"target", "Gate"}}}}), thing("Sign", {{"Button", {}, "", "Gate"}}),
                 thing("Mind", {{"Brain", {}, (root / "a.brain").string()}})};
    auto text = [&](size_t i) { return l.objects[i].components[0].text; };
    l.objects[0].name = "Old gate";
    CHECK(followName(l, 0, "Gate") == 5)
    CHECK(text(2) == "Old gate" && text(3) == "Old gate" && text(4) == "Old gate, hand_l" && text(5) == "Tree x3\nOld gate\r\nGateway" && text(7) == "Gate")
    CHECK(l.objects[6].components[0].words["target"] == "Old gate")
    l.objects[1].name = "Pine";
    CHECK(followName(l, 1, "Tree") == 1 && text(5) == "Pine x3\nOld gate\r\nGateway")
    CHECK(filesNaming(l, "Gate").size() == 1 && filesNaming(l, "Gat").empty())
    // Another object still has the name: the links mean that one too.
    l.objects.push_back(thing("Pine")), l.objects[1].name = "Fir";
    CHECK(followName(l, 1, "Pine") == 0)
}
static void ids() {
    const auto root = freshFolder("project-test");
    Level l;
    l.objects = {thing("A"), thing("A"), thing("B")};
    l.objects[2].parent = 0;
    l.save(root / "old.level"); // Without ids, as older versions wrote it.
    auto one = Level::load(root / "old.level"), two = Level::load(root / "old.level");
    for (size_t i = 0; i < 3; i++)
        CHECK(one.objects[i].id && one.objects[i].id == two.objects[i].id)
    CHECK(one.objects[0].id != one.objects[1].id)
    const auto a = one.objects[0].id, b = one.objects[2].id;
    one.objects[0].name = "Else";
    one.objects.push_back(one.objects[1]);
    const auto copies = duplicateObjects(one, {0, 2});
    giveIds(one);
    std::set<uint64_t> all;
    for (auto& o : one.objects)
        all.insert(o.id);
    CHECK(all.size() == one.objects.size() && !all.contains(0) && one.objects[0].id == a && one.objects[2].id == b && one.objects[size_t(copies[0])].id != a)
    std::swap(one.objects[1], one.objects[3]);
    const auto back = saved(one);
    CHECK(back.objects.size() == one.objects.size())
    for (size_t i = 0; i < back.objects.size(); i++)
        CHECK(back.objects[i].id == one.objects[i].id)
    // Parts of a prefab keep theirs when the file changes.
    Level p;
    p.objects = {thing("Root"), thing("Part")};
    p.objects[1].parent = 0;
    savePrefab(p, 0, root / "p.prefab");
    Level scene;
    scene.objects = loadPrefab(root / "p.prefab");
    linkPrefab(scene, 0, root / "p.prefab");
    giveIds(scene);
    const auto part = scene.objects[1].id;
    scene.save(root / "scene.level");
    p.objects[1].material.color = 0xff0000, p.objects.push_back(thing("More")), p.objects[2].parent = 0;
    savePrefab(p, 0, root / "p.prefab");
    const auto fresh = Level::load(root / "scene.level");
    CHECK(fresh.objects.size() == 3 && fresh.objects[1].id == part && fresh.objects[1].material.color == Color(0xff0000) && fresh.objects[2].id && fresh.objects[2].id != part)
}
static void merging() {
    Level base;
    base.objects = {thing("Floor"), thing("Crate"), thing("Lamp", {{"Lamp", {{"power", 10}, {"reach", 5}}}}), thing("Door"), thing("Tree"), thing("Ground")};
    base.objects[3].body = base.objects[1].body = Body::Dynamic;
    base.objects[3].joints = {{.to = 1}};
    base.objects[5].model = "@terrain";
    auto t = std::make_shared<Terrain>(32, 32.f);
    t->kinds = {{.object = 4}}, t->plants = {{1, 1, 0, 1, 0}};
    base.objects[5].terrain = t;
    giveIds(base);
    CHECK(compareLevels(base, base).empty())
    auto ours = base, theirs = base;
    ours.objects[1].transform.position = {5, 0, 0};
    ours.objects.insert(ours.objects.begin(), thing("Ours"));
    for (auto& o : ours.objects)
        mapReferences(o, [](int i) { return i + 1; });
    ours.objects[3].components[0].values["power"] = 20;
    ours.sunlight = 1;
    removeObjects(theirs, {0});
    theirs.objects[0].material.color = 0xff0000;
    theirs.objects[1].components[0].values["reach"] = 9;
    theirs.objects[1].components.push_back({"Spin", {}});
    theirs.objects.push_back(thing("Theirs"));
    theirs.objects.back().parent = 1;
    theirs.ambient = .9f;
    giveIds(ours), giveIds(theirs);
    const auto seen = compareLevels(base, theirs);
    CHECK(seen.size() == 5 && seen[0].kind == LevelChange::Kind::Scene && seen[1].fields == std::vector<std::string>{"color"} && seen.back().kind == LevelChange::Kind::Removed && seen.back().name == "Floor")
    auto [level, conflicts] = mergeLevels(base, ours, theirs);
    for (auto& c : conflicts)
        std::cerr << c << "\n";
    CHECK(conflicts.empty() && level.objects.size() == 7 && at(level, "Floor") == none)
    const auto &crate = named(level, "Crate"), &lamp = named(level, "Lamp"), &ground = named(level, "Ground");
    CHECK(crate.transform.position.x == 5 && crate.material.color == Color(0xff0000) && lamp.components.size() == 2)
    CHECK(lamp.components[0].values.at("power") == 20 && lamp.components[0].values.at("reach") == 9 && level.sunlight == 1 && level.ambient == .9f)
    CHECK(named(level, "Door").joints[0].to == int(at(level, "Crate")) && named(level, "Theirs").parent == int(at(level, "Lamp")))
    CHECK(ground.terrain->kinds[0].object == int(at(level, "Tree")) && ground.terrain->plants.size() == 1)
    // Both changed the same thing, one removed what the other changed, and both moved things into each other.
    ours = theirs = base;
    ours.objects[1].transform.position.x = 1, theirs.objects[1].transform.position.x = 2;
    ours.objects[4].name = "Oak", removeObjects(theirs, {4});
    ours.objects[2].parent = 0, removeObjects(theirs, {0});
    const auto clash = mergeLevels(base, ours, theirs);
    CHECK(clash.conflicts.size() == 3 && named(clash.level, "Crate").transform.position.x == 1 && at(clash.level, "Oak") != none)
    CHECK(named(clash.level, "Lamp").parent == int(at(clash.level, "Floor")))
    ours = theirs = base;
    ours.objects[2].parent = 0, theirs.objects[0].parent = 2, orderObjects(theirs);
    CHECK(mergeLevels(base, ours, theirs).level.objects.size() == base.objects.size())
    // One object of another version.
    auto mine = base;
    takeObject(mine, clash.level, base.objects[1].id);
    CHECK(mine.objects[1].transform.position.x == 1 && mine.objects[4].name == "Tree")
    theirs = base, removeObjects(theirs, {4});
    takeObject(mine, theirs, base.objects[4].id);
    CHECK(at(mine, "Tree") == none && mine.objects.size() == base.objects.size() - 1)
    takeObject(mine, base, base.objects[4].id);
    CHECK(at(mine, "Tree") == 4)
    // As Git calls it: the files lie elsewhere, and paths in them start at the place of the level.
    const auto root = freshFolder("project-test/levels"), git = freshFolder("project-test/git");
    write(root / "wood.png", "x");
    base.objects[0].material.texture = (root / "wood.png").string();
    ours = theirs = base, ours.objects[0].transform.position.y = 3, theirs.objects[1].name = "Box";
    for (auto [name, l] : {std::pair{"base", &base}, {"ours", &ours}, {"theirs", &theirs}})
        l->save(root / "x.level"), fs::copy_file(root / "x.level", git / name);
    CHECK(mergeFiles(git / "base", git / "ours", git / "theirs", root / "x.level").empty())
    fs::copy_file(git / "ours", root / "x.level", fs::copy_options::overwrite_existing);
    const auto joined = Level::load(root / "x.level");
    CHECK(joined.objects[0].transform.position.y == 3 && joined.objects[1].name == "Box" && fs::path(joined.objects[0].material.texture).lexically_normal() == fs::absolute(root / "wood.png").lexically_normal())
    CHECK(std::distance(fs::directory_iterator(root), {}) == 3) // The level, the picture and its id.
}
static void checks() {
    const auto root = freshFolder("project-test/checked");
    fs::create_directories(root / "Levels");
    Project p{.name = "Checked", .folder = root, .file = root / "Checked.aqua-proj"};
    p.save();
    Level l;
    l.objects = {thing("Floor", {0, -.5f, 0}, {20, 1, 20}, Body::Fixed), thing("Player start"), thing("Way out", {8, 1, 0}, {1, 1, 1}, Body::Fixed, {{"Exit", {}, (root / "Levels/Next.level").string()}}),
                 thing("Eye", {{"Camera", {}, "", "Floor"}}), thing("Lure", {{"Agent", {}, "", "player"}})};
    l.objects[2].trigger = true;
    auto next = l;
    next.objects.resize(2);
    next.save(root / "Levels/Next.level"), l.save(root / "Levels/Main.level");
    auto found = checkProject(p, true);
    for (auto& x : found)
        std::cerr << x.file << " " << x.object << ": " << x.text << "\n";
    CHECK(found.empty())
    { // Stories: an answer that nobody can give, and two people of one name with two stories.
        const auto story = [&](const char* name, const char* number) {
            write(root / name, std::string("story 1\nnode 1 start 0 0 0 0 \"\" \"\"\nway 2 \"\"\nnode 2 choose 0 0 0 0 \"\" \"\"\nway 3 \"Yes\"\nway 0 \"No\"\nif 0 5 \"trust\" \"\"\nnode 3 change 0 0 0 1 \"\" \"") + number + "\"\nway 0 \"\"\n");
            return (root / name).string();
        };
        auto a = next, b = next;
        a.objects.push_back(thing("Ada", {{"Story", {}, story("a.story", "trust")}})), b.objects.push_back(thing("Ada", {{"Story", {}, story("b.story", "luck")}}));
        a.save(root / "Levels/A.level"), b.save(root / "Levels/B.level");
        found = checkProject(p, false);
        CHECK(found.size() == 2 && found[0].serious && found[0].object == "Ada" && has(found[0].text, "A.level") && !found[1].serious && found[1].file == "a.story" && has(found[1].text, "\"No\""))
        for (auto* gone : {"Levels/A.level", "Levels/B.level", "a.story", "b.story"})
            fs::remove(root / gone);
    }
    // Five faults, and all are in the list.
    l.objects[0].material.texture = (root / "gone.png").string();
    l.objects[3].components[0].text = "Nobody";
    l.objects.push_back(thing("Odd", {{"Unknown", {}}}));
    l.save(root / "Levels/Main.level");
    next.objects[1].name = "Elsewhere", next.save(root / "Levels/Next.level");
    write(root / "Levels/Broken.level", "LEVEL11 5");
    found = checkProject(p, false);
    for (auto* words : {"gone.png", "Nobody", "Unknown", "Player start", "Invalid"})
        CHECK(std::ranges::any_of(found, [&](auto& x) { return x.serious && has(x.text, words); }))
    CHECK(found.size() == 5)
    const auto text = checkText({{"Levels", found, .5}, {"Good", {{false, "a \"b\".level", "x", "y <z>"}}, 1}});
    const auto again = readProblems(text);
    CHECK(again.size() == 6 && again[5].file == "a \"b\".level" && !again[5].serious && again[0].text == found[0].text && text.ends_with("1 of 2 passed\n"))
    const auto xml = checkJunit({{"Levels", found, .5}, {"Good", {{false, "a", "x", "y <z>"}}, 1}});
    CHECK(has(xml, "tests=\"2\" failures=\"1\"") && has(xml, "y &lt;z&gt;"))
}
static void drawnSize() { // Graphics cards with made-up times: a part that stays, and a part for each pixel. The answer comes 3 frames later.
    for (auto [fixed, pixels] : {std::pair{2., 6.}, {3., 16.}, {4., 25.}, {1., 60.}}) {
        DrawnSize pace;
        std::deque<double> late(3, 0.);
        std::set<int> ends;
        std::minstd_rand random(5);
        for (int i = 0; i < 3000; i++) {
            const double part = pace.steps / 20., noise = 1 + (double(random() % 1000) / 1000 - .5) * .06;
            late.push_back((fixed + pixels * part * part) * noise);
            pace.next(late.front(), 1000 / 60.);
            late.pop_front();
            if (i > 1500)
                ends.insert(pace.steps);
        }
        const double part = *ends.begin() / 20., takes = fixed + pixels * part * part, more = fixed + pixels * (part + .05) * (part + .05);
        std::cout << fixed << " + " << pixels << " ms: " << part << ", " << takes << " ms\n";
        CHECK(ends.size() == 1) // It does not swing.
        CHECK((takes < 1000 / 60. || part == .5) && (part == 1 || part == .5 || more > .8 * 1000 / 60.))
    }
}
static std::string testFiles; // The folder Runtime/tests.
// The FBX files of Blender have the same corners as the GLB of the same scene. tests/fbx/make.py makes them.
static void fbx() {
    struct Corner {
        Vec3 at, up;
        float u, v;
    };
    const auto file = [](const char* name) { return testFiles + "/fbx/" + name; };
    auto oneWay = [](const std::vector<Corner>& a, const std::vector<Corner>& b, bool look) { // Of each corner of a, to the nearest one of b.
        float most = 0;
        for (auto& p : a) {
            float best = INFINITY;
            for (auto& q : b)
                best = std::min(best, std::max(length(p.at - q.at), look ? std::max({length(p.up - q.up) * .05f, std::abs(p.u - q.u), std::abs(p.v - q.v)}) : 0.f));
            most = std::max(most, best);
        }
        return most;
    };
    auto away = [&](const std::vector<Corner>& a, const std::vector<Corner>& b, bool look) { return a.size() == b.size() ? std::max(oneWay(a, b, look), oneWay(b, a, look)) : INFINITY; };
    auto place = [](std::vector<Corner>& out, const std::vector<LitVertex>& mesh, const Matrix& m) {
        Matrix back, turned;
        bx::mtxInverse(back.m, m.m), bx::mtxTranspose(turned.m, back.m);
        auto by = [](Vec3 p, const float* m, float w) { return Vec3{p.x * m[0] + p.y * m[4] + p.z * m[8] + w * m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + w * m[13], p.x * m[2] + p.y * m[6] + p.z * m[10] + w * m[14]}; };
        for (auto& v : mesh)
            out.push_back({by(v.pos, m.m, 1), unit(by(v.normal, turned.m, 0)), v.u, v.v});
    };
    auto still = [&](const std::string& name) {
        Level l;
        l.objects = importGltf(name);
        const auto poses = l.matrices();
        std::vector<Corner> out;
        for (size_t i = 0; i < l.objects.size(); i++)
            if (!l.objects[i].model.empty())
                place(out, readModel(l.objects[i].model), poses[i]);
        return std::pair{out, l};
    };
    const auto [corners, table] = still(file("table.glb"));
    for (auto* name : {"table.fbx", "table-z-up.fbx"}) {
        const auto [own, l] = still(file(name));
        const float most = away(own, corners, true);
        std::cout << name << ": " << own.size() << " corners, " << most << " m away\n";
        CHECK(most < .001f)
        CHECK(std::ranges::count_if(l.objects, [](auto& o) { return o.name == "Cone \"tip\"" && o.parent >= 0; }) == 1)
        int same = 0;
        for (auto& o : l.objects)
            if (!o.model.empty()) {
                auto &a = o.material, &b = named(table, o.name).material;
                same++;
                CHECK(length(Vec3{a.color.r - b.color.r, a.color.g - b.color.g, a.color.b - b.color.b}) < .01f && std::abs(a.metallic - b.metallic) < .01f && std::abs(a.roughness - b.roughness) < .01f && a.texture.empty() == b.texture.empty())
                CHECK(a.texture.empty() || readImage(a.texture).pixels == readImage(b.texture).pixels)
            }
        CHECK(same == 3)
    }
    // The worm in its clips.
    const auto glb = file("worm.glb"), own = file("worm.fbx");
    auto worm = [&](const std::string& name, const Motion& motion = {}) {
        const auto rig = Rig::load(name);
        std::vector<Corner> out;
        for (auto& o : importGltf(name))
            if (isRigModel(o.model)) {
                std::vector<LitVertex> bent;
                deform(RigSkin::load(o.model), rig->solve(motion), bent);
                place(out, bent, {});
            }
        return out;
    };
    const auto a = Rig::load(glb), b = Rig::load(own);
    CHECK(a->clips.size() == 2 && b->clips.size() == 2)
    const auto rest = worm(glb), ownRest = worm(own);
    for (auto& clip : a->clips) {
        auto* same = b->find(clip.name);
        CHECK(same && std::abs(same->length - clip.length) < .001f)
        for (float part : {.13f, .5f, .92f}) {
            Motion motion;
            motion.layers = {{.clip = clip.name, .time = clip.length * part}};
            const auto bent = worm(glb, motion);
            const float most = away(bent, worm(own, motion), false);
            std::cout << clip.name << " at " << motion.layers[0].time << ": " << bent.size() << " corners, " << most << " m away\n";
            CHECK(most < .001f && oneWay(bent, rest, false) > .05f)
        }
    }
    CHECK(away(rest, ownRest, true) < .001f)
    const auto whole = readFile(own), changed = (fs::temp_directory_path() / "aqua-changed.fbx").string();
    { // The same file in the form of 7.5 and later, where places have 64 bits. Blender does not write it, but Autodesk does.
        std::string out = whole.substr(0, 23);
        const uint32_t version = 7700;
        out.append(reinterpret_cast<const char*>(&version), 4);
        auto number = [&](size_t at) {
            uint32_t v;
            std::memcpy(&v, whole.data() + at, 4);
            return v;
        };
        auto put = [&](size_t at, uint64_t v) { std::memcpy(out.data() + at, &v, 8); };
        auto copy = [&](auto& self, size_t at) -> size_t { // Gives the place after it.
            const size_t end = number(at), size = number(at + 8), start = out.size(), name = 1 + uint8_t(whole[at + 12]);
            out.append(24, '\0'), out += whole.substr(at + 12, name);
            if (!end)
                return at + 13;
            put(start + 8, number(at + 4)), put(start + 16, size);
            out += whole.substr(at + 12 + name, size);
            for (size_t k = at + 12 + name + size; k < end;)
                k = self(self, k);
            put(start, out.size());
            return end;
        };
        for (size_t at = 27; number(at);)
            at = copy(copy, at);
        out.append(25, '\0');
        write(changed, out);
        CHECK(away(worm(changed), ownRest, true) == 0 && Rig::load(changed)->clips.size() == 2)
    }
    // Damaged files give an error, or a file that is still right. Never a crash.
    std::minstd_rand random(3);
    int refused = 0;
    auto refuses = [&](const std::string& bytes) {
        write(changed, bytes), releaseImports();
        return rejects([&] {
            for (auto& o : importGltf(changed))
                if (!o.model.empty())
                    readModel(o.model);
        });
    };
    CHECK(!refuses(whole))
    auto form = whole; // Of a list: 0 is plain, 1 is packed, and there is no 2.
    form[form.find("Vertices") + 13] = 2;
    CHECK(refuses(form))
    for (int i = 0; i < 400; i++) {
        auto bytes = whole;
        if (i % 4 == 0)
            bytes.resize(random() % bytes.size());
        else
            for (int k = 0; k < 1 + i % 8; k++)
                bytes[(i % 2 ? random() % 3000 : random() % bytes.size())] = char(random());
        refused += refuses(bytes);
    }
    write(changed, "; FBX 7.4.0 project file\nFBXHeaderExtension:  {"), releaseImports();
    const auto text = why([&] { importGltf(changed); });
    fs::remove(changed);
    std::cout << refused << " of 400 damaged files refused\n";
    CHECK(refused > 200 && has(text, "text form"))
}
// Surfaces: every box makes code, files come back the same, and wrong ones say what is wrong.
static void surfaces() {
    const auto g = SurfaceGraph::fresh();
    CHECK(SurfaceGraph::parse(g.text()).text() == g.text() && g.code() == SurfaceGraph::parse(g.text()).code())
    auto ring = g;
    const int a = ring.add("math", 0, 0).id, b = ring.add("math", 0, 0).id;
    ring.find(a)->in[0].box = b;
    CHECK(!ring.below(a, b) && ring.below(b, a))
    ring.find(b)->in[1].box = a;
    CHECK(ring.below(a, b) && has(why([&] { ring.code(); }), "ring"))
    auto picture = g;
    const int p = picture.add("picture", 0, 0).id;
    picture.boxes[0].in[SurfaceGraph::Move].box = p;
    CHECK(why([&] { picture.check(); }) == "A picture cannot be used for Move corners")
    auto text = g.text();
    for (auto& bad : {text.substr(0, text.size() / 2), std::string("surface 2"), std::string("surface 1")})
        CHECK(rejects([&] { SurfaceGraph::parse(bad); }))
    text.replace(text.find(" 4 0 0 0 0"), 4, " 9 0"); // A line from a box that is not there.
    CHECK(has(why([&] { SurfaceGraph::parse(text); }), "not there"))
    auto less = g;
    less.remove(4), less.remove(1);
    CHECK(less.boxes.size() == 3 && !less.uses(SurfaceGraph::Glow))
    // One graph with all of them, through the compiler of the engine.
    SurfaceGraph all;
    all.add("surface", 0, 0);
    int sum = 0;
    auto more = [&](int box, int out = 0) {
        const int m = all.add("math", 0, 0).id;
        all.find(m)->in[0].box = box, all.find(m)->in[0].out = out, all.find(m)->in[1].box = sum;
        sum = m;
    };
    for (auto& kind : SurfaceGraph::kinds())
        for (int choice = 0; choice < std::max(int(kind.choices.size()), 1); choice++)
            if (std::string_view(kind.key) != "surface") {
                const int id = all.add(kind.key, 0, 0).id;
                auto* box = all.find(id);
                box->choice = choice;
                for (size_t k = 0; !kind.own && k < box->in.size() && sum; k++) // The first of numbers, and then of colors.
                    if ((choice + int(k)) % 2)
                        box->in[k].box = sum;
                for (size_t out = 0; out < kind.out.size(); out++)
                    more(id, int(out));
            }
    for (auto o : {SurfaceGraph::Color, SurfaceGraph::Metal, SurfaceGraph::Roughness, SurfaceGraph::Glow, SurfaceGraph::Bumps})
        all.boxes[0].in[o].box = sum;
    const int spots = all.add("noise", 0, 0).id;
    all.boxes[0].in[SurfaceGraph::Hole].box = all.boxes[0].in[SurfaceGraph::Move].box = spots;
    const auto folder = freshFolder(fs::temp_directory_path() / "aqua-surfaces"), file = folder / "all.surface";
    const fs::path shaders = testFiles + "/../shaders", engine = testFiles + "/../..";
    all.save(file);
    makeSurface(file, shaders, engine);
    CHECK(surfaceReady(file, shaders))
    // In a level and a material file, and an export takes the shaders along.
    Level l;
    l.objects = {{.name = "Ball", .model = "@sphere"}};
    auto& ball = l.objects[0].material;
    useSurface(ball, file), ball.dial2 = 3;
    l.save(folder / "Room.level"), saveMaterial(ball, folder / "ball.material");
    CHECK(Level::load(folder / "Room.level").objects[0].material == ball && loadMaterial(folder / "ball.material") == ball)
    CHECK(has(readFile(folder / "Room.level"), "graph \"all.surface\""))
    packLevel(l, folder / "first");
    fs::rename(folder / "first", folder / "out"); // A game can move.
    const auto packed = Level::load(folder / "out" / "game.level").objects[0].material.graph;
    CHECK(packed != ball.graph && surfaceReady(packed, shaders))
    // Another engine or damage: no shaders, and no crash.
    const auto made = readFile(madeSurface(file));
    std::minstd_rand random(2);
    for (int i = 0; i < 200; i++) {
        auto broken = made;
        if (i % 2)
            broken.resize(random() % made.size());
        else
            for (int k = 0; k < 20; k++)
                broken[random() % 200] = char(random());
        writeFile(madeSurface(file), broken);
        MadeSurface::load(file, shaders, "dxbc");
    }
    fs::remove_all(folder);
}
// The tools that come with AQUA, with a window that only presses buttons.
struct Hand : ToolWindow {
    Level scene;
    std::set<int> chosen;
    Camera eye;
    std::string press, said;
    std::map<std::string, float> numbers;
    std::map<std::string, std::string> texts;
    int steps = 0;
    void text(const std::string&) override {}
    bool button(const std::string& label) override { return label == press; }
    bool number(const std::string& label, float& v, float, float) override { return numbers.contains(label) && (v = numbers[label], true); }
    bool whole(const std::string& label, int& v, int, int) override { return numbers.contains(label) && (v = int(numbers[label]), true); }
    bool toggle(const std::string&, bool&) override { return false; }
    bool choice(const std::string& label, int& v, const std::vector<std::string>&) override { return numbers.contains(label) && (v = int(numbers[label]), true); }
    bool color(const std::string&, Color&) override { return false; }
    bool words(const std::string& label, std::string& v) override { return texts.contains(label) && (v = texts[label], true); }
    bool object(const std::string& label, std::string& v) override { return words(label, v); }
    const Level& level() const override { return scene; }
    const std::set<int>& selection() const override { return chosen; }
    void select(const std::set<int>& objects) override { chosen = objects; }
    Camera& camera() override { return eye; }
    void change(Level next, const std::string&) override { next.validate(), scene = std::move(next), steps++; }
    void say(const std::string& m) override { said = m; }
};
static void tools() {
    CHECK(toolTypes().size() == 2 && toolProblems().empty() && toolTypes()[0].file.ends_with("Tool.cpp"))
    ToolScript twice({"Rename many", "", toolTypes()[0].make}), none({"", "", toolTypes()[0].make});
    CHECK(toolTypes().size() == 2 && toolProblems().size() == 2)
    Hand hand;
    auto draw = [&](const char* name) { std::ranges::find(toolTypes(), name, &ToolType::name)->make()->draw(hand); };
    hand.scene.objects = {thing("Post", {4, 1, 3}), thing("Middle", {4, 0, 0}), thing("Flag", {0, 0, 1})};
    hand.scene.objects[2].parent = 0; // It points away from the middle.
    hand.chosen = {0}, hand.press = "Make the ring", hand.numbers = {{"Copies", 5}, {"Radius", 3}}, hand.texts = {{"Middle", "Middle"}};
    draw("Ring of copies");
    CHECK(hand.steps == 1 && hand.scene.objects.size() == 13 && hand.chosen.size() == 5)
    const auto poses = hand.scene.matrices();
    for (int i : hand.chosen) {
        const auto child = std::ranges::find(hand.scene.objects, i, &Object::parent) - hand.scene.objects.begin();
        const auto at = hand.scene.objects[size_t(i)].transform.position, flag = decompose(poses[size_t(child)]).position;
        CHECK(std::abs(std::hypot(at.x - 4, at.z) - 3) < .001f && std::abs(std::hypot(flag.x - 4, flag.z) - 4) < .001f && at.y == 1)
    }
    hand.press = "Rename", hand.texts = {{"Name", "Post #"}}, hand.numbers = {{"First number", 7}};
    draw("Rename many");
    CHECK(hand.steps == 2 && hand.scene.objects[size_t(*hand.chosen.begin())].name == "Post 7" && hand.scene.objects[0].name == "Post")
    hand.numbers = {{"How", 1}}, hand.texts = {{"Find", "Post"}, {"Replace with", "Lamp"}};
    draw("Rename many");
    CHECK(hand.steps == 3 && hand.scene.objects[size_t(*hand.chosen.rbegin())].name == "Lamp 11")
    hand.texts = {{"Find", "Absent"}};
    draw("Rename many");
    CHECK(hand.steps == 3 && !hand.said.empty())
}
static void addons() { // A released game, a patch for it, and a mod from a player. Then files that somebody made to do harm.
    const auto root = freshFolder("addon-test"), work = root / "work", data = root / "two/data";
    auto picture = [&](const fs::path& file, unsigned seed) { // Noise, so that nothing packs it.
        Image i{256, 256, {}};
        for (int k = 0; k < 256 * 256 * 4; k++)
            seed = seed * 1664525 + 1013904223, i.pixels.push_back(k % 4 == 3 ? 255 : uint8_t(seed >> 24));
        fs::create_directories(file.parent_path()), savePng(i, file);
    };
    auto fixed = [](const std::string& name, Vec3 at, Vec3 size = {1, 1, 1}, const fs::path& texture = {}) {
        auto o = thing(name, at, size, Body::Fixed);
        o.material.texture = texture.string();
        return o;
    };
    const auto floor = fixed("Floor", {0, -.5f, 0}, {30, 1, 30});
    Level level;
    level.objects = {floor, fixed("Player start", {})};
    for (int k = 0; k < 14; k++) {
        const auto file = work / ("wall" + std::to_string(k) + ".png");
        picture(file, unsigned(k) + 1);
        level.objects.push_back(fixed("Wall " + std::to_string(k), {float(k), 1, 0}, {1, 1, 1}, file));
    }
    auto release = [&](const Level& l, const std::string& folder, const std::string& program = "a program", const std::string& stamp = "1") {
        packLevel(l, root / "fresh");
        writeFile(root / "fresh/game.txt", "GAME1\n\"Cave\"\n0 0 0 0\n" + stamp + " mods\n");
        writeFile(root / "fresh/version.txt", versionOf(root / "fresh"));
        fs::create_directories(root / folder);
        writePack(root / "fresh", root / folder / "data.pack"), writeFile(root / folder / "Cave.exe", program);
        fs::remove_all(root / "fresh");
    };
    auto open = [&](const std::string& folder) { openPack(root / folder / "data.pack", root / folder / "data"); };
    auto stamp = [&] { return Game::load(root / "one/data").stamp; };
    auto contents = [&](const std::string& folder) {
        std::map<std::string, std::string> all;
        for (auto& [name, p] : openedFiles())
            all[name] = readFile(root / folder / "data" / name);
        return all;
    };
    release(level, "one");
    auto second = level; // One picture and the level. The first wall goes, so all others get another folder.
    picture(work / "wall5.png", 99);
    second.objects.erase(second.objects.begin() + 2), second.objects.back().transform.position.y = 7;
    release(second, "two", "a program", "2");
    release(second, "other program", "another program", "2");
    exportPatch(root / "one", root / "two", root / "one/Cave 2.patch");
    const auto small_ = fs::file_size(root / "one/Cave 2.patch"), whole = fs::file_size(root / "one/data.pack");
    std::cout << "A patch of " << small_ / 1024 << " KB for a game of " << whole / 1024 << " KB\n";
    CHECK(small_ < whole / 10)
    CHECK(rejects([&] { exportPatch(root / "one", root / "other program", root / "x.patch"); }) && rejects([&] { exportPatch(root / "two", root / "two", root / "x.patch"); }) && !fs::exists(root / "x.patch"))
    open("one");
    CHECK(stamp() == "1" && Game::load(root / "one/data").mods)
    CHECK(applyPatches(root / "one").empty() && stamp() == "2")
    const auto patched = contents("one");
    open("two");
    CHECK(patched == contents("two") && patched.size() > 15) // Each byte is that of a new export.
    { // Another version, a damaged one, and one from a second patch after the first.
        fs::copy_file(root / "one/Cave 2.patch", root / "two/Cave 2.patch");
        auto problems = applyPatches(root / "two");
        CHECK(problems.size() == 1 && has(problems[0], "another version"))
        fs::remove(root / "two/Cave 2.patch");
        auto third = second;
        third.objects.back().transform.position.y = 9;
        release(third, "three", "a program", "3");
        exportPatch(root / "two", root / "three", root / "one/Cave 3.patch");
        open("one");
        CHECK(applyPatches(root / "one").empty() && stamp() == "3")
        auto bytes = readFile(root / "one/Cave 3.patch");
        for (size_t at : {bytes.size() / 2, bytes.size() - 1}) {
            auto bad = bytes;
            bad[at] ^= 1;
            writeFile(root / "one/Cave 3.patch", bad);
            open("one");
            problems = applyPatches(root / "one");
            CHECK(problems.size() == 1 && has(problems[0], "damaged") && stamp() == "2")
        }
        writeFile(root / "one/Cave 3.patch", bytes.substr(0, bytes.size() / 3));
        open("one");
        CHECK(applyPatches(root / "one").size() == 1)
    }
    // A mod with a level that leads to a second one, and a picture in place of one of the game.
    picture(work / "replace/Wall3.png", 500), picture(work / "lamp.png", 501), picture(work / "replace/unknown.png", 502);
    Level hall, tower;
    tower.objects = {floor, fixed("Player start", {2, 0, 0})};
    tower.save(work / "tower.level");
    hall.objects = {fixed("Floor", {0, -.5f, 0}, {30, 1, 30}, work / "lamp.png"), fixed("Player start", {}), fixed("Gate", {5, 1, 0})};
    hall.objects[2].trigger = true, hall.objects[2].components = {{"Exit", {}, (work / "tower.level").string()}};
    exportMod(hall, {}, {"Old hall!", "Somebody", "Two rooms"}, work / "replace", root / "mods/hall.mod");
    CHECK(rejects([&] { exportMod({}, {}, {"Nothing"}, root / "no folder", root / "mods/no.mod"); }) && rejects([&] { exportMod(hall, {}, {"..."}, {}, root / "mods/no.mod"); }))
    auto mod = readMod(root / "mods/hall.mod");
    CHECK(mod.id() == "old-hall" && mod.level == "mod-old-hall.level" && mod.maker == "Somebody" && mod.about == "Two rooms")
    open("two");
    const auto same = Level::load(data / "game.level");
    const auto wall = named(same, "Wall 3").material.texture, other = named(same, "Wall 4").material.texture;
    const auto was = readFile(other);
    keepInside({});
    CHECK(addMod(mod) == std::vector<std::string>{"unknown.png"})
    CHECK(readFile(wall) != readFile(other) && readFile(other) == was)
    auto played = Level::load(data / mod.level);
    CHECK(playerStart(played) && hasFile(played.objects[0].material.texture) && playerStart(played = Level::load(played.objects[2].components[0].file))->position.x == 2)
    CHECK(!hasFile(work / "lamp.png") && rejects([&] { readFile(work / "lamp.png"); }) && rejects([] { readFile("//somewhere/else/x.png"); })) // They are on the disk, but not in the game.
    { // Made to do harm: each is refused, and the game stays as it was.
        keepInside({root}); // The test writes there.
        const auto good = openedFiles().size();
        auto forge = [&](const std::string& name, const std::string& bytes, const std::string& start = "") { // A whole mod with one more file. exportMod would not make it.
            const auto bad = freshFolder(root / "bad"), file = root / "bad.mod";
            writeFile(bad / "mod.txt", "MOD1\n\"Bad\" \"\" \"\" \"" + start + "\"\n");
            const bool leads = name.starts_with("..");
            const auto inside = bad / (leads ? "qq/" + name.substr(3) : name); // Its place is written over in the pack.
            fs::create_directories(inside.parent_path()), writeFile(inside, bytes);
            writePack(bad, file);
            auto text = readFile(file);
            if (leads)
                text.replace(text.find("qq/"), 3, "../");
            writeFile(file, text), sealFile(file);
        };
        auto fault = [&](bool adds = false) {
            return why([&] {
                const auto m = readMod(root / "bad.mod");
                if (adds)
                    addMod(m);
            });
        };
        forge("mods/bad/a.png", "x");
        CHECK(fault(true).empty())
        open("two"), keepInside({root}), addMod(mod);
        for (auto [name, reason] : {std::pair{"../x.png", "outside"}, {"mods/bad/run.exe", "program"}, {"shaders/dxbc/fs_lit.bin", "cannot have"}, {"game.level", "cannot have"}, {"mods/other/a.png", "cannot have"}, {"replace/a/b.png", "cannot have"}}) {
            forge(name, "x");
            CHECK(has(fault(), reason))
        }
        forge("mods/bad/a.png", "x", "game.level");
        CHECK(has(fault(), "missing"))
        for (auto [change, reason] : {std::pair<std::function<void(Object&)>, const char*>{[&](Object& o) { o.material.texture = (work / "lamp.png").string(); }, "not in the mod"},
                                      {[](Object& o) { o.components = {{"Rocket", {}}}; }, "script Rocket"}}) {
            Level l;
            l.objects = {floor}, change(l.objects[0]), l.save(work / "spy.level");
            forge("mod-bad.level", readFile(work / "spy.level"), "mod-bad.level");
            CHECK(has(fault(true), reason) && openedFiles().size() == good)
        }
        auto text = readFile(root / "mods/hall.mod");
        text[text.size() / 2] ^= 1, writeFile(root / "bad.mod", text);
        CHECK(has(fault(), "damaged"))
    }
    { // The list of the player.
        writeFile(root / "mods/b.mod", "x");
        auto list = ModList::load(root / "Mods.txt", root / "mods");
        CHECK((list.mods == std::vector<ModList::One>{{"b.mod"}, {"hall.mod"}}))
        std::swap(list.mods[0], list.mods[1]), list.mods[0].on = true;
        list.save(root / "Mods.txt"), fs::remove(root / "mods/b.mod"), writeFile(root / "mods/a.mod", "x");
        CHECK((ModList::load(root / "Mods.txt", root / "mods").mods == std::vector<ModList::One>{{"hall.mod", true}, {"a.mod"}}))
    }
    openedFiles().clear();
    fs::remove_all(root);
}
// A saved game goes on in a level that changed since then: other places in the list, other names, more and fewer objects.
static void saves() {
    struct Count : Behaviour {
        float n;
        explicit Count(const Component& c) : n(c.values.at("from")) {}
        void update(float) override { n++; }
        std::vector<float> save() const override { return {n}; }
        void load(const std::vector<float>& v) override { n = v.at(0); }
    };
    struct Spawn : Behaviour {
        bool did = false;
        explicit Spawn(const Component&) {}
        void update(float) override {
            if (!std::exchange(did, true))
                world->copy(size_t(find("Pot")));
        }
        void made(size_t i) override { world->bring(i, {6, 1, 0}); }
        int find(const char* name) const {
            for (size_t i = 0;; i++)
                if (world->object(i).name == name)
                    return int(i);
        }
        std::vector<float> save() const override { return {float(did)}; }
        void load(const std::vector<float>& v) override { did = v.at(0) > 0; }
    };
    registerComponent({.name = "TestCount", .help = "", .fields = {{"from", 0, 0, 1000}}, .make = makeBehaviour<Count>});
    registerComponent({.name = "TestSpawn", .help = "", .make = makeBehaviour<Spawn>});
    const auto root = freshFolder("saves-test");
    auto count = [](float from) { return Component{"TestCount", {{"from", from}}}; };
    auto fixed = [](const char* name, Vec3 at, std::vector<Component> parts) { return thing(name, at, {1, 1, 1}, Body::Fixed, std::move(parts)); };
    auto hollow = [](const char* name, Component part) {
        auto o = thing(name, {part});
        o.model = "";
        return o;
    };
    auto region = [&](const char* file) { return hollow(file, {"Region", {{"distance", 500}}, (root / file).string()}); };
    Level east, west, first;
    east.objects = {thing("Floor", {0, -.5f, 0}, {5, 1, 5}, Body::Fixed), fixed("Bell", {0, 1, 0}, {count(100)})};
    west.objects = {fixed("Bell", {9, 1, 0}, {count(200)})};
    giveIds(east), giveIds(west), east.save(root / "east.level"), west.save(root / "west.level");
    first.objects = {thing("Floor", {0, -.5f, 0}, {50, 1, 50}, Body::Fixed), thing("Ball", {0, .5f, 0}, {1, 1, 1}, Body::Dynamic), fixed("Coin", {3, 1, 0}, {count(0), count(50)}), fixed("Pot", {5, 1, 0}, {count(10)}),
                     fixed("Gone", {7, 1, 0}, {count(0)}), hollow("Maker", {"TestSpawn"}), region("east.level"), region("west.level")};
    giveIds(first);
    struct Play {
        Level level;
        Physics sim;
        Components parts;
        Sounds sounds{level, false};
        Jobs jobs;
        Regions world{level, sim, parts, sounds, jobs};
        size_t own;
        Play(Level l, const Progress* p) : level(std::move(l)), sim(level), parts((p ? placeBodies(sim, level, *p) : void(), sim), {}, p ? &p->own.memory : nullptr), own(level.objects.size()) {
            if (p)
                world.restoreCopies(p->copies), world.restore(p->regions);
            world.update({}, true);
        }
        void run(int steps) {
            for (int i = 0; i < steps; i++)
                parts.step(1 / 60.f), world.update({}, true);
        }
        std::vector<float> counts(const std::string& name, size_t which = 0) {
            for (size_t i = 0; i < level.objects.size(); i++)
                if (level.objects[i].name == name && !which--) {
                    std::vector<float> out;
                    for (auto& v : parts.memory({i}).saved)
                        out.push_back(v.at(0));
                    return out;
                }
            return {};
        }
    };
    Progress p;
    {
        Play play(first, nullptr);
        play.sim.pose(1, {{2, .5f, 4}, {0, 0, 0, 1}, {}, {}});
        play.run(30), play.parts.show(2, false);
        p = progressOf("x", play.own, play.sim, play.parts, &play.world);
        p.save(root / "p.txt"), p = Progress::load(root / "p.txt");
        CHECK(p.copies == std::vector<int>{3} && p.sizes == std::vector<size_t>{1} && p.own.rows.size() == p.own.poses.size() && p.regions.at(1).file == (root / "west.level").string())
    }
    CHECK(fit(first, p).text() == p.text())
    auto next = first;
    next.objects.erase(next.objects.begin() + 4);                                 // Gone.
    std::swap(next.objects[1], next.objects[2]);                                  // The coin stands before the ball.
    std::swap(next.objects[5], next.objects[6]);                                  // And west before east.
    next.objects[1].name = "Big ball", next.objects[2].name = "Ball 2";
    next.objects[1].components.insert(next.objects[1].components.begin(), {"Spin"}); // Of the coin.
    next.objects.insert(next.objects.begin(), fixed("New", {-3, 1, 0}, {count(500)}));
    giveIds(next);
    std::swap(east.objects[0], east.objects[1]), east.objects.insert(east.objects.begin(), fixed("Sign", {1, 1, 0}, {count(700)})), giveIds(east), east.save(root / "east.level");
    const auto q = fit(next, p);
    CHECK(q.copies == std::vector<int>{4} && q.own.poses.size() == next.objects.size() + 1 && q.own.memory.fresh == std::set<size_t>{0} && q.own.memory.hidden == std::set<size_t>{2})
    addCopies(next, q);
    Play play(next, &q);
    CHECK(play.level.objects[2].name == "Big ball" && play.parts.hidden().contains(2) && play.parts.hidden().size() == 1 && near(play.sim.position(3), {2, .5f, 4}, .05f))
    const auto coin = play.counts("Big ball"), was = p.own.memory.saved.at(0);
    CHECK(coin.size() == 3 && coin[1] == was[0] && coin[2] == p.own.memory.saved.at(1)[0] && play.counts("Pot")[0] == p.own.memory.saved.at(2)[0] && play.counts("New")[0] == 500)
    CHECK(play.counts("Pot", 1)[0] == p.own.memory.saved.back()[0] && play.counts("Bell", 0).size() == 1)
    std::set<float> bells{play.counts("Bell", 0)[0], play.counts("Bell", 1)[0]};
    CHECK(bells == std::set<float>({p.regions[0].memory.saved.at(0)[0], p.regions[1].memory.saved.at(0)[0]}) && play.counts("Sign")[0] == 700)
    play.run(5);
    CHECK(play.level.objects.size() == next.objects.size() + 4 && play.counts("New")[0] == 505) // No second copy, and all go on.
    // A file of an older version has no rows, so only the same level can use it.
    p.own.rows.clear();
    CHECK(rejects([&] { addCopies(next, fit(next, p)); }))
    fs::remove_all(root);
}
// A test player finds a pit without a way out, a hole in the floor and a coin that nobody can reach, and nothing in a level without faults.
static void explorer() {
    auto build = [](bool faults) {
        Level l;
        auto add = [&](const char* name, Vec3 at, Vec3 size, bool trigger = false) {
            auto o = thing(name, at, size, Body::Fixed);
            if ((o.trigger = trigger))
                o.components = {{"Vanish"}};
            l.objects.push_back(o);
        };
        for (int x = 0; x < 5; x++)
            for (int z = 0; z < 5; z++) {
                const bool pit = faults && x == 3 && z == 3, hole = faults && x == 1 && z == 3;
                if (!hole)
                    add("Tile", {float(x * 4 - 8), pit ? -5.f : -2.f, float(z * 4 - 8)}, {4, 4, 4});
            }
        for (float s : {-1.f, 1.f})
            add("Wall", {s * 10.5f, 0, 0}, {1, 8, 22}), add("Wall", {0, 0, s * 10.5f}, {22, 8, 1});
        add("Coin", {4, .6f, 0}, {.6f, .6f, .6f}, true), add("Far coin", {-8, .6f, -8}, {.6f, .6f, .6f}, true);
        if (faults)
            for (float s : {-1.f, 1.f})
                add("Room", {-8 + s * 1.2f, 1.5f, -8}, {.3f, 3, 2.7f}), add("Room", {-8, 1.5f, -8 + s * 1.2f}, {2.7f, 3, .3f});
        add("Player start", {0, 0, -4}, {1, 1, 1}), l.objects.back().body = Body::None;
        return l;
    };
    const auto root = freshFolder("explore-test");
    const auto bad = build(true), good = build(false);
    auto show = [](const Exploration& e) {
        std::cout << e.seconds << " s of play, " << e.places.size() << " cells, whole " << e.whole << "\n";
        for (auto& f : e.found)
            std::cout << "  " << findingNames[size_t(f.kind)] << " " << f.at.x << " " << f.at.y << " " << f.at.z << " " << f.object << ": " << f.text << "\n";
    };
    const auto from = std::chrono::steady_clock::now();
    std::vector<Exploration> all{explore(bad, "bad.level", 1, 7200), explore(bad, "bad.level", 2, 7200)};
    std::cout << std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() << " s\n";
    for (auto& e : all)
        show(e);
    all[0].save(root / "a.txt"), all[0] = Exploration::load(root / "a.txt");
    const auto e = joined(all);
    show(e);
    auto of = [&](Finding::Kind kind) {
        std::vector<Finding> out;
        std::ranges::copy_if(e.found, std::back_inserter(out), [&](auto& f) { return f.kind == kind; });
        return out;
    };
    const auto stuck = of(Finding::Kind::Stuck), fell = of(Finding::Kind::Fell), missed = of(Finding::Kind::Missed);
    CHECK(stuck.size() == 1 && std::abs(stuck[0].at.x - 4) < 2 && std::abs(stuck[0].at.z - 4) < 2 && stuck[0].at.y < -2.5f)
    CHECK(all[1].whole && !fell.empty() && fell.size() < 4 && std::ranges::all_of(fell, [](auto& f) { return std::abs(f.at.x + 4) < 4 && std::abs(f.at.z - 4) < 4; }))
    CHECK(missed.size() == 1 && missed[0].object == "Far coin" && e.found.size() == 2 + fell.size())
    for (auto& f : {stuck[0], fell[0]})
        CHECK(checkPlay(*f.how, bad).empty())
    CHECK(near(stuck[0].how->places.back(), stuck[0].at, 4))
    CHECK(explore(bad, "bad.level", 1, 20).places.size() == explore(bad, "bad.level", 1, 20).places.size())
    const auto fine = explore(good, "good.level", 3, 7200);
    show(fine);
    CHECK(fine.found.empty() && fine.whole)
    fs::remove_all(root);
}
int main(int argc, char** argv) { // The assets, then the names of the tests to run. None: all of them.
    testFiles = std::string(argc > 1 ? argv[1] : "Runtime/assets") + "/../tests";
    return runTests(argc, argv, 2, {{"links", links}, {"ids", ids}, {"merging", merging}, {"checks", checks}, {"drawn", drawnSize}, {"fbx", fbx}, {"surfaces", surfaces}, {"tools", tools}, {"addons", addons}, {"saves", saves}, {"explorer", explorer}});
}
