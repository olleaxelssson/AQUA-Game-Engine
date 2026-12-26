#include <engine/world.hpp>
#include <fstream>
#include <iomanip>
#include <sstream>
namespace engine {
namespace {
struct Out {
    std::ostringstream f;
    void put(float v) { f << v << " "; }
    void put(Vec3 v) { put(v.x), put(v.y), put(v.z); }
    void put(const Progress::Part& p) {
        f << "\nPART " << p.poses.size() << "\n";
        for (auto& pose : p.poses) {
            put(pose.position);
            for (float v : pose.rotation)
                put(v);
            put(pose.velocity), put(pose.spin), f << "\n";
        }
        auto& m = p.memory;
        f << m.moved.size() << "\n";
        for (auto& [n, t] : m.moved)
            f << n << " ", put(t.position), put(t.rotation), put(t.scale), f << "\n";
        f << m.hidden.size() << " ";
        for (auto n : m.hidden)
            f << n << " ";
        f << "\n" << m.saved.size() << "\n";
        for (auto& values : m.saved) {
            f << values.size() << " ";
            for (float v : values)
                put(v);
            f << "\n";
        }
        put(p.ground.first), put(p.ground.second);
        f << m.sent.size() << " ";
        for (auto& [channel, count] : m.sent)
            f << channel << " " << count << " ";
        if (!m.clips.empty())
            f << "\nCLIPS " << m.clips.size();
        for (auto& [n, l] : m.clips) {
            f << "\n" << n << " " << std::quoted(l.clip) << " " << l.loop << " ", put(l.speed), put(l.fade), put(l.time), f << l.also.size() << " ";
            for (auto& a : l.also)
                f << std::quoted(a.clip) << " ", put(a.part);
        }
        if (p.rows.empty())
            return;
        f << "\nROWS " << std::quoted(p.file);
        for (auto& r : p.rows) {
            f << "\n" << r.id << " " << std::quoted(r.name) << " " << r.types.size();
            for (auto& type : r.types)
                f << " " << std::quoted(type);
        }
    }
    void state(const Progress& p) {
        put(p.own);
        f << "\n" << p.regions.size();
        for (auto& r : p.regions)
            put(r);
        if (!p.copies.empty()) {
            f << "\nCOPIES " << p.copies.size();
            for (int root : p.copies)
                f << " " << root;
            if (p.sizes.size() == p.copies.size()) {
                f << "\nSIZES";
                for (auto n : p.sizes)
                    f << " " << n;
            }
        }
    }
};
struct In {
    std::istringstream f;
    [[noreturn]] static void bad() { throw std::runtime_error("The file with the progress is not complete"); }
    void word(const char* wanted) {
        std::string w;
        if (!(f >> w) || w != wanted)
            bad();
    }
    std::string quoted() {
        std::string s;
        if (!(f >> std::quoted(s)))
            bad();
        return s;
    }
    float any() { // Also endless: something that never comes back. A stream cannot read that.
        std::string w;
        f >> w;
        char* end = nullptr;
        float v = std::strtof(w.c_str(), &end);
        if (w.empty() || *end || std::isnan(v))
            bad();
        return v;
    }
    float number() {
        float v = any();
        return std::isfinite(v) ? v : (bad(), 0.f);
    }
    Vec3 vector() {
        Vec3 v;
        v.x = number(), v.y = number(), v.z = number();
        return v;
    }
    int whole(int low, int high) {
        int v = 0;
        if (!(f >> v) || v < low || v > high)
            bad();
        return v;
    }
    size_t count() { return size_t(whole(0, 1 << 24)); } // Lists grow while they are read, so a wrong count ends at the end.
    Progress::Part part() {
        Progress::Part p;
        word("PART");
        const size_t objects = count();
        for (size_t i = 0; i < objects; i++) {
            auto& pose = p.poses.emplace_back();
            pose.position = vector();
            for (float& v : pose.rotation)
                v = number();
            pose.velocity = vector(), pose.spin = vector();
        }
        auto object = [&] { return size_t(whole(0, int(objects) - 1)); };
        auto& m = p.memory;
        for (size_t n = count(); n--;) {
            auto& t = m.moved[object()];
            t.position = vector(), t.rotation = vector(), t.scale = vector();
        }
        for (size_t n = count(); n--;)
            m.hidden.insert(object());
        for (size_t n = count(); n--;) {
            auto& values = m.saved.emplace_back();
            for (size_t k = count(); k--;)
                values.push_back(any());
        }
        p.ground.first = vector(), p.ground.second = vector();
        for (size_t n = count(); n--;) {
            int channel = whole(1, INT_MAX);
            m.sent[channel] = whole(-100000, 100000);
        }
        for (size_t n = follows("CLIPS") ? count() : 0; n--;) {
            auto& l = m.clips[object()];
            l.clip = quoted(), l.loop = whole(0, 1), l.speed = number(), l.fade = number(), l.time = number();
            for (size_t k = count(); k--;) {
                auto name = quoted();
                l.also.push_back({name, number()});
            }
        }
        if (follows("ROWS")) {
            p.file = quoted();
            for (size_t i = 0; i < objects; i++) {
                auto& r = p.rows.emplace_back();
                if (!(f >> r.id))
                    bad();
                r.name = quoted();
                for (size_t k = count(); k--;)
                    r.types.push_back(quoted());
            }
        }
        return p;
    }
    bool follows(const char* word) { // Older files do not have all words.
        const auto here = f.tellg();
        std::string next;
        if (f >> next && next == word)
            return true;
        f.clear(), f.seekg(here);
        return false;
    }
    std::string state(Progress& p) { // Returns the word after it.
        p.own = part();
        for (size_t n = count(); n--;)
            p.regions.push_back(part());
        std::string next;
        f >> next;
        if (next == "COPIES") {
            for (size_t n = count(); n--;)
                p.copies.push_back(whole(0, int(maxObjects) - 1));
            for (size_t n = follows("SIZES") ? p.copies.size() : 0; n--;)
                p.sizes.push_back(size_t(whole(1, int(maxObjects))));
            f >> next;
        }
        return next;
    }
};
} // namespace
void Progress::save(const std::filesystem::path& file) const {
    if (file.has_parent_path())
        std::filesystem::create_directories(file.parent_path());
    writeFile(file, text());
}
std::string Progress::text() const {
    Out out;
    out.f << std::setprecision(9) << "PROGRESS1\n" << std::quoted(game) << " " << std::quoted(level) << "\n";
    out.put(feet), out.put(home), out.put(yaw);
    out.f << "\n" << kept.size() << "\n";
    for (auto& [name, value] : kept)
        out.f << std::quoted(name) << " ", out.put(value), out.f << "\n";
    out.state(*this);
    for (auto& l : left)
        out.f << "\nLEFT " << std::quoted(l.level), out.state(l);
    out.f << "\nEND\n";
    return out.f.str();
}
Progress Progress::load(const std::filesystem::path& file) { return read(readText(file)); }
Progress Progress::read(const std::string& text) {
    In in{std::istringstream(text)};
    Progress p;
    in.word("PROGRESS1");
    p.game = in.quoted(), p.level = in.quoted();
    p.feet = in.vector(), p.home = in.vector(), p.yaw = in.number();
    for (size_t n = in.count(); n--;) {
        auto name = in.quoted();
        p.kept[name] = in.number();
    }
    auto next = in.state(p);
    while (next == "LEFT") {
        auto& l = p.left.emplace_back();
        l.level = in.quoted(), next = in.state(l);
    }
    if (next != "END")
        in.bad();
    return p;
}
} // namespace engine
