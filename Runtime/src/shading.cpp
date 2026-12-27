#include "internal.hpp"
#include <engine/shading.hpp>
#include <engine/log.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <format>
#include <future>
#include <iomanip>
#include <set>
#include <sstream>
#include <thread>
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace engine {
// From Blender's Cycles, src/kernel/tables.h and src/kernel/svm/math_util.h (svm_math_blackbody_color_rec709), Apache License 2.0,
// Copyright 2011-2022 Blender Foundation. Changed: the types. See Docs/Borrowed-code.md.
// clang-format off
static constexpr float blackbody_table_r[][3] = {
 {1.61919106e+03f, -2.05010916e-03f, 5.02995757e+00f},
 {2.48845471e+03f, -1.11330907e-03f, 3.22621544e+00f},
 {3.34143193e+03f, -4.86551192e-04f, 1.76486769e+00f},
 {4.09461742e+03f, -1.27446582e-04f, 7.25731635e-01f},
 {4.67028036e+03f, 2.91258199e-05f, 1.26703442e-01f},
 {4.59509185e+03f, 2.87495649e-05f, 1.50345020e-01f},
 {3.78717450e+03f, 9.35907826e-06f, 3.99075871e-01f}
};
static constexpr float blackbody_table_g[][3] = {
 {-4.88999748e+02f, 6.04330754e-04f, -7.55807526e-02f},
 {-7.55994277e+02f, 3.16730098e-04f, 4.78306139e-01f},
 {-1.02363977e+03f, 1.20223470e-04f, 9.36662319e-01f},
 {-1.26571316e+03f, 4.87340896e-06f, 1.27054498e+00f},
 {-1.42529332e+03f, -4.01150431e-05f, 1.43972784e+00f},
 {-1.17554822e+03f, -2.16378048e-05f, 1.30408023e+00f},
 {-5.00799571e+02f, -4.59832026e-06f, 1.09098763e+00f}
};
static constexpr float blackbody_table_b[][4] = {
 {5.96945309e-11f, -4.85742887e-08f, -9.70622247e-05f, -4.07936148e-03f},
 {2.40430366e-11f, 5.55021075e-08f, -1.98503712e-04f, 2.89312858e-02f},
 {-1.40949732e-11f, 1.89878968e-07f, -3.56632824e-04f, 9.10767778e-02f},
 {-3.61460868e-11f, 2.84822009e-07f, -4.93211319e-04f, 1.56723440e-01f},
 {-1.97075738e-11f, 1.75359352e-07f, -2.50542825e-04f, -2.22783266e-02f},
 {-1.61997957e-13f, -1.64216008e-08f, 3.86216271e-04f, -7.38077418e-01f},
 {6.72650283e-13f, -2.73078809e-08f, 4.24098264e-04f, -7.52335691e-01f}
};
static Color blackbody(const float t)
{
  /* Calculate color in range 800..12000 using an approximation
   * a/x+bx+c for R and G and ((at + b)t + c)t + d) for B.
   *
   * The result of this can be negative to support gamut wider than
   * than rec.709, just needs to be clamped. */

  if (t >= 12000.0f) {
    return Color(0.8262954810464208f, 0.9945080501520986f, 1.566307710274283f);
  }
  if (t < 800.0f) {
    /* Arbitrary lower limit where light is very dim, matching OSL. */
    return Color(5.413294490189271f, -0.20319390035873933f, -0.0822535242887164f);
  }

  const int i = (t >= 6365.0f) ? 6 :
                (t >= 3315.0f) ? 5 :
                (t >= 1902.0f) ? 4 :
                (t >= 1449.0f) ? 3 :
                (t >= 1167.0f) ? 2 :
                (t >= 965.0f)  ? 1 :
                                 0;

  const float *r = blackbody_table_r[i];
  const float *g = blackbody_table_g[i];
  const float *b = blackbody_table_b[i];

  const float t_inv = 1.0f / t;
  return Color(r[0] * t_inv + r[1] * t + r[2],
                     g[0] * t_inv + g[1] * t + g[2],
                     ((b[0] * t + b[1]) * t + b[2]) * t + b[3]);
}
// clang-format on
Color warmth(float kelvin) {
    const Color c = blackbody(kelvin);
    const float most = std::max({c.r, c.g, c.b});
    return {std::max(c.r, 0.f) / most, std::max(c.g, 0.f) / most, std::max(c.b, 0.f) / most};
}
namespace {
constexpr const char* apis[]{"dxbc", "glsl", "spirv"};
constexpr const char* profiles[]{"s_5_0", "330", "spirv"};
uint64_t sumOf(const std::string& bytes) { // FNV-1a: the same in every build of the engine.
    uint64_t h = 14695981039346656037u;
    for (unsigned char c : bytes)
        h = (h ^ c) * 1099511628211u;
    return h;
}
uint64_t engineSum(const std::filesystem::path& shaders, const std::string& api) { // Another lit shader needs other surfaces.
    return sumOf(readFile(shaders / api / "fs_litcut.bin") + readFile(shaders / api / "vs_lit.bin"));
}
std::string number(float v) {
    auto s = std::format("{:.9g}", v);
    return s.find_first_of(".e") == s.npos ? s + ".0" : s;
}
std::string three(const std::array<float, 3>& v) { return "vec3(" + number(v[0]) + "," + number(v[1]) + "," + number(v[2]) + ")"; }
// Writes the lines for one function of the shader.
struct Writer {
    const SurfaceGraph& graph;
    const char* what;
    bool pictures, material; // Can this function have them?
    std::string lines;
    std::map<int, char> done; // The type of what a box gives, for its first output.
    std::set<int> images{};
    static std::string as(const std::string& s, char from, char to) {
        return from == to ? s : to == 'c' ? "vec3_splat(" + s + ")" : "dot(" + s + ",vec3_splat(0.333333))";
    }
    std::pair<std::string, char> input(const SurfaceGraph::Box& b, size_t k) {
        auto& in = b.in[k];
        auto& socket = b.kind->in[k];
        if (!in.box)
            return socket.type == 'c' ? std::pair{socket.open ? std::string(socket.open[0] == 'O' ? "uv_" : "p_") : three(in.value), 'c'} : std::pair{number(in.value[0]), 'n'};
        auto& from = *graph.find(in.box);
        visit(from);
        const char type = from.kind->out[size_t(in.out)].type;
        return {std::format("b{}_{}", in.box, in.out), type == 'a' ? done.at(in.box) : type};
    }
    std::string of(const SurfaceGraph::Box& b, size_t k, char type) {
        auto [s, is] = input(b, k);
        return as(s, is, type);
    }
    void visit(const SurfaceGraph::Box& b) {
        if (done.contains(b.id))
            return;
        const std::string key = b.kind->key;
        auto give = [&](int out, char type, const std::string& s) { lines += std::format("    {} b{}_{}={};\n", type == 'c' ? "vec3" : "float", b.id, out, s); };
        char type = b.kind->out[0].type;
        auto refuse = [&](const char* name) { throw std::runtime_error(std::format("{} cannot be used for {}", name, what)); };
        if (key == "number")
            give(0, 'n', of(b, 0, 'n'));
        else if (key == "color")
            give(0, 'c', of(b, 0, 'c'));
        else if (key == "dial")
            give(0, 'n', std::format("u_own[0].{}", "xyzw"[b.choice]));
        else if (key == "time")
            give(0, 'n', "u_own[1].x*" + of(b, 0, 'n'));
        else if (key == "place")
            give(0, 'c', b.choice ? "uv_" : "p_");
        else if (key == "normal")
            give(0, 'c', "n_");
        else if (key == "edge")
            give(0, 'n', "pow(1.0-abs(dot(n_,v_)),max(" + of(b, 0, 'n') + ",0.01))");
        else if (key == "material") {
            if (!material)
                refuse("The color of the material");
            give(0, 'c', "base_");
        } else if (key == "picture") {
            if (!pictures)
                refuse("A picture");
            images.insert(b.choice);
            static constexpr const char* names[]{"s_base", "s_surface", "s_normal", "s_occlusion", "s_emission"};
            const auto at = of(b, 0, 'c');
            lines += std::format("    vec4 t{}=texture2D({},({}).xy);\n", b.id, names[b.choice], at);
            give(0, 'c', b.choice == 0 || b.choice == 4 ? std::format("pow(t{}.rgb,vec3_splat(2.2))", b.id) : std::format("t{}.rgb", b.id)), give(1, 'n', std::format("t{}.a", b.id));
        } else if (key == "noise")
            give(0, 'n', std::format("{}(({})/max({},0.0001))", b.choice == 0 ? "ownSoft" : b.choice == 1 ? "ownRich" : "ownCells", of(b, 0, 'c'), of(b, 1, 'n')));
        else if (key == "math") {
            auto [a, ta] = input(b, 0);
            auto [c, tc] = input(b, 1);
            const int op = b.choice;
            const bool one = op >= 10; // Only A counts.
            const char wide = ta == 'c' || (!one && tc == 'c') ? 'c' : 'n';
            a = as(a, ta, wide), c = as(c, tc, wide);
            const std::string few = wide == 'c' ? "vec3_splat(" : "(";
            type = op == 8 || op == 9 ? 'n' : wide;
            // Through nothing: 0.
            static constexpr const char* forms[]{"{0}+{1}", "{0}-{1}", "{0}*{1}", "{0}/({1}+step(abs({1}),{2}1e-5)))*step({2}1e-5),abs({1}))", "pow(max({0},{2}0.0)),{1})", "min({0},{1})", "max({0},{1})",
                                                 "{0}-{1}*floor({0}/({1}+step(abs({1}),{2}1e-5))))", "dot({0},{1})", "length({0}-{1})", "sin({0})", "abs({0})", "fract({0})", "floor({0})", "{2}1.0)-{0}", "saturate({0})", "sqrt(max({0},{2}0.0)))"};
            a = "(" + a + ")", c = "(" + c + ")";
            give(0, type, std::vformat(forms[op], std::make_format_args(a, c, few)));
        } else if (key == "step") {
            const auto low = of(b, 0, 'n'), high = of(b, 1, 'n'), x = of(b, 2, 'n');
            // Also from a high to a low one, which smoothstep leaves open.
            lines += std::format("    float s{0}={2}-({1});\n    s{0}=saturate((({3})-({1}))/(abs(s{0})<0.00001?0.00001:s{0}));\n", b.id, low, high, x);
            give(0, 'n', std::format("s{0}*s{0}*(3.0-2.0*s{0})", b.id));
        } else if (key == "mix") {
            auto [a, ta] = input(b, 0);
            auto [c, tc] = input(b, 1);
            type = ta == 'c' || tc == 'c' ? 'c' : 'n';
            give(0, type, std::format("mix({},{},{})", as(a, ta, type), as(c, tc, type), of(b, 2, 'n')));
        } else if (key == "split") {
            const auto s = of(b, 0, 'c');
            for (int k = 0; k < 3; k++)
                give(k, 'n', std::format("({}).{}", s, "xyz"[k]));
        } else if (key == "join") {
            const auto x = of(b, 0, 'n'), y = of(b, 1, 'n'), z = of(b, 2, 'n');
            give(0, 'c', std::format("vec3({},{},{})", x, y, z));
        }
        done[b.id] = type;
    }
};
} // namespace
const std::vector<SurfaceGraph::Kind>& SurfaceGraph::kinds() {
    static const std::vector<Kind> all{
        {"surface", "Surface", "What the object shows. An input without a line leaves what the material says.",
         {{"Color", 'c', 0, "Of the material"}, {"Metal", 'n', 0, "Of the material"}, {"Roughness", 'n', 0, "Of the material"}, {"Glow", 'c', 0, "Of the material"}, {"Bumps", 'n', 0, "None"}, {"Hole", 'n', 0, "None"}, {"Move corners", 'c', 0, "Nowhere"}}, {}},
        {"number", "Number", "", {{"Value", 'n', 1}}, {{"", 'n'}}, {}, true},
        {"color", "Color", "", {{"Color", 'c', 1}}, {{"", 'c'}}, {}, true},
        {"dial", "Changing number", "A number of the material that scripts and the component SurfaceNumber can change while the game plays", {{"At first", 'n', 0}}, {{"", 'n'}}, {"Number 1", "Number 2", "Number 3", "Number 4"}, true},
        {"time", "Time", "Seconds since the start, times the speed", {{"Speed", 'n', 1}}, {{"", 'n'}}, {}},
        {"place", "Place", "In the world, in meters, or on the picture, 0 to 1", {}, {{"", 'c'}}, {"In the world", "On the picture"}},
        {"normal", "Way it faces", "The way that the surface points, as X, Y and Z from -1 to 1", {}, {{"", 'c'}}, {}},
        {"edge", "Edge", "1 at the edge of the object as you see it, 0 in the middle. A larger power makes the edge thinner", {{"Power", 'n', 3}}, {{"", 'n'}}, {}},
        {"material", "Color of the material", "Its color and picture, also when a component tints it", {}, {{"", 'c'}}, {}},
        {"picture", "Picture", "One of the pictures of the material", {{"Place", 'c', 0, "On the picture"}}, {{"Color", 'c'}, {"Alpha", 'n'}}, {"Color picture", "Roughness picture", "Normal picture", "Occlusion picture", "Glow picture"}},
        {"noise", "Noise", "Spots from 0 to 1. Size: of one spot, in meters or in parts of the picture", {{"Place", 'c', 0, "In the world"}, {"Size", 'n', 1}}, {{"", 'n'}}, {"Soft", "Rich", "Cells"}},
        {"math", "Calculate", "", {{"A", 'a', 0}, {"B", 'a', 1}}, {{"", 'a'}},
         {"A + B", "A - B", "A x B", "A / B", "A to the power B", "The smaller", "The larger", "What is left of A / B", "A along B", "From A to B", "Sine of A", "A without its sign", "A after the point", "A before the point", "1 - A", "A from 0 to 1", "Root of A"}},
        {"step", "Between", "0 where the value is at From, 1 at To, and soft between them", {{"From", 'n', 0}, {"To", 'n', 1}, {"Value", 'n', .5f}}, {{"", 'n'}}, {}},
        {"mix", "Mix", "A at 0, B at 1", {{"A", 'a', 0}, {"B", 'a', 1}, {"Part", 'n', .5f}}, {{"", 'a'}}, {}},
        {"split", "Split", "The three parts of a color or a place", {{"From", 'c', 0}}, {{"X, red", 'n'}, {"Y, green", 'n'}, {"Z, blue", 'n'}}, {}},
        {"join", "Join", "A color or a place from three numbers", {{"X, red", 'n', 0}, {"Y, green", 'n', 0}, {"Z, blue", 'n', 0}}, {{"", 'c'}}, {}}};
    return all;
}
const SurfaceGraph::Kind* SurfaceGraph::kindOf(const std::string& key) {
    auto it = std::ranges::find_if(kinds(), [&](auto& k) { return key == k.key; });
    return it == kinds().end() ? nullptr : &*it;
}
SurfaceGraph::Box* SurfaceGraph::find(int id) {
    auto it = std::ranges::find(boxes, id, &Box::id);
    return it == boxes.end() ? nullptr : &*it;
}
SurfaceGraph::Box& SurfaceGraph::add(const std::string& kind, float x, float y) {
    Box b;
    for (auto& other : boxes)
        b.id = std::max(b.id, other.id);
    b.id++, b.x = x, b.y = y, b.kind = kindOf(kind);
    if (!b.kind)
        throw std::runtime_error("Unknown box " + kind);
    for (auto& s : b.kind->in)
        b.in.push_back({0, 0, {s.usual, s.usual, s.usual}});
    if (kind == "dial") { // The first that is free.
        const auto used = dial();
        b.choice = int(std::ranges::find(used, nullptr) - used.begin()) % dials, b.name = "Number " + std::to_string(b.choice + 1);
    }
    return boxes.emplace_back(std::move(b));
}
void SurfaceGraph::remove(int id) {
    if (boxes.empty() || boxes[0].id == id)
        return;
    std::erase_if(boxes, [&](auto& b) { return b.id == id; });
    for (auto& b : boxes)
        for (auto& in : b.in)
            if (in.box == id)
                in.box = in.out = 0;
}
bool SurfaceGraph::below(int box, int of) const {
    std::set<int> seen;
    std::function<bool(int)> look = [&](int at) {
        if (at == box)
            return true;
        auto* b = seen.insert(at).second ? find(at) : nullptr;
        return b && std::ranges::any_of(b->in, [&](auto& in) { return in.box && look(in.box); });
    };
    return look(of);
}
std::array<const SurfaceGraph::Box*, SurfaceGraph::dials> SurfaceGraph::dial() const {
    std::array<const Box*, dials> out{};
    for (auto& b : boxes)
        if (std::string_view(b.kind->key) == "dial" && !out[size_t(b.choice)])
            out[size_t(b.choice)] = &b;
    return out;
}
void SurfaceGraph::check() const { code(); }
std::string SurfaceGraph::code() const {
    for (auto& b : boxes)
        for (auto& in : b.in)
            if (in.box && below(b.id, in.box))
                throw std::runtime_error(std::format("The lines go in a ring through the box {}", b.kind->name));
    auto& top = boxes.at(0);
    std::string out;
    if (uses(Move)) {
        Writer w{*this, "Move corners", false, false};
        const auto s = w.of(top, Move, 'c');
        // The way it faces, from two places beside the corner. shortcut: only what depends on the place in the world turns it.
        out += "#ifdef OWN_CORNERS\nvec3 ownMove(vec3 p_,vec3 n_,vec3 uv_,vec3 v_){\n" + w.lines + "    return " + s + ";\n}\n"
               "void ownCorner(inout vec3 p,inout vec3 n,vec2 uv){\n"
               "    vec3 v=normalize(u_own[1].yzw-p+vec3(0.0,1e-9,0.0)),t=normalize(cross(n,abs(n.y)<0.9?vec3(0.0,1.0,0.0):vec3(1.0,0.0,0.0))),b=cross(n,t),q=vec3(uv,0.0);\n"
               "    vec3 a=ownMove(p,n,q,v),c=ownMove(p+t*0.01,n,q,v)-a,d=ownMove(p+b*0.01,n,q,v)-a;\n"
               "    p+=a,n=normalize(cross(t*0.01+c,b*0.01+d));\n}\n#endif\n";
    }
    std::string pictures;
    if (uses(Hole)) {
        Writer w{*this, "Hole", true, false};
        const auto s = w.of(top, Hole, 'n');
        static constexpr const char* names[]{"", "SAMPLER2D(s_surface,3);\n", "SAMPLER2D(s_normal,2);\n", "SAMPLER2D(s_occlusion,4);\n", "SAMPLER2D(s_emission,5);\n"};
        for (int k : w.images)
            pictures += names[k];
        out += "#ifndef OWN_CORNERS\n" + (pictures.empty() ? "" : "#ifndef OWN_LIT\n" + pictures + "#endif\n") + "bool ownHole(vec3 p_,vec3 n_,vec2 uv){\n    vec3 uv_=vec3(uv,0.0),v_=normalize(u_own[1].yzw-p_);\n" + w.lines + "    return " + s + ">0.5;\n}\n#endif\n";
    } else
        out += "#ifndef OWN_CORNERS\nbool ownHole(vec3 p_,vec3 n_,vec2 uv){return false;}\n#endif\n";
    Writer w{*this, "it", true, true};
    std::string ends;
    auto end = [&](Output o, char type, const char* form) {
        if (uses(o)) {
            const auto s = w.of(top, o, type);
            ends += "    " + std::vformat(form, std::make_format_args(s)) + "\n";
        }
    };
    end(Color, 'c', "base=saturate({});"), end(Metal, 'n', "metal=saturate({});"), end(Roughness, 'n', "rough=clamp({},0.04,1.0);");
    end(Glow, 'c', "shine=clamp({},vec3_splat(0.0),vec3_splat(1000.0));");
    // Bumps from how the height changes over the screen (Mikkelsen, "Bump Mapping Unparametrized Surfaces on the GPU", 2010).
    end(Bumps, 'n', "float h={};\n    vec3 px=dFdx(p_),py=dFdy(p_),r1=cross(py,n),r2=cross(n,px);\n    float area=dot(px,r1);\n    if(abs(area)>1e-12) n=normalize(abs(area)*n-(area<0.0?-1.0:1.0)*(dFdx(h)*r1+dFdy(h)*r2));");
    out += "#ifdef OWN_LIT\nvoid ownSurface(vec3 p_,vec2 uv,inout vec3 n,inout vec3 base,inout float metal,inout float rough,inout vec3 shine){\n"
           "    vec3 uv_=vec3(uv,0.0),n_=n,base_=base,v_=normalize(u_own[1].yzw-p_);\n" + w.lines + ends + "}\n#endif\n";
    return out;
}
std::string SurfaceGraph::text() const {
    std::ostringstream out;
    out << "surface 1\n";
    for (auto& b : boxes) {
        out << std::format("box {} {:.6g} {:.6g} {} {} ", b.id, b.x, b.y, b.kind->key, b.choice) << std::quoted(b.name) << " " << b.in.size();
        for (auto& in : b.in)
            out << std::format(" {} {} {:.6g} {:.6g} {:.6g}", in.box, in.out, in.value[0], in.value[1], in.value[2]);
        out << "\n";
    }
    return out.str();
}
SurfaceGraph SurfaceGraph::parse(const std::string& text, const std::string& file) {
    SurfaceGraph out;
    std::istringstream in(text);
    auto fail = [&](const std::string& why) { throw std::runtime_error(file + ": " + why); };
    std::string word, kind;
    int version = 0;
    if (!(in >> word >> version) || word != "surface" || version != 1)
        fail("this is not a surface, or it needs a later AQUA");
    while (in >> word) {
        Box b;
        size_t inputs = 0;
        if (word != "box" || !(in >> b.id >> b.x >> b.y >> kind >> b.choice >> std::quoted(b.name) >> inputs))
            fail(std::format("a wrong box after {} boxes", out.boxes.size()));
        b.kind = kindOf(kind);
        if (!b.kind || inputs != b.kind->in.size() || b.choice < 0 || b.choice >= std::max(int(b.kind->choices.size()), 1) || !std::isfinite(b.x) || !std::isfinite(b.y))
            fail(std::format("the box {} is not one that this AQUA knows", kind));
        if (b.id < 1 || b.id > 1'000'000 || out.find(b.id) || out.boxes.size() >= 256)
            fail(std::format("the number {} is wrong or used twice, or there are more than 256 boxes", b.id));
        if ((kind == "surface") != out.boxes.empty())
            fail("the first box must be the surface, and the only one");
        b.in.resize(inputs);
        for (auto& i : b.in)
            if (!(in >> i.box >> i.out >> i.value[0] >> i.value[1] >> i.value[2]) || !std::ranges::all_of(i.value, [](float v) { return std::abs(v) <= 1e6f; }))
                fail(std::format("the box {} has a wrong input", kind));
        out.boxes.push_back(std::move(b));
    }
    if (out.boxes.empty())
        fail("it has no boxes");
    for (auto& b : out.boxes)
        for (auto& i : b.in)
            if (auto* from = i.box ? out.find(i.box) : nullptr; i.box && (b.kind->own || !from || i.out < 0 || i.out >= int(from->kind->out.size())))
                fail(std::format("a line to {} comes from a box that is not there", b.kind->name));
    return out;
}
SurfaceGraph SurfaceGraph::load(const std::filesystem::path& file) { return parse(readFile(file), file.filename().string()); }
void SurfaceGraph::save(const std::filesystem::path& file) const { writeFile(file, text()); }
SurfaceGraph SurfaceGraph::fresh() { // The color of the material with an edge that glows.
    SurfaceGraph g;
    g.add("surface", 640, 0);
    const int edge = g.add("edge", 40, 90).id, color = g.add("color", 40, 220).id, glow = g.add("math", 340, 130).id;
    g.find(color)->in[0].value = {.1f, .6f, 1};
    g.find(glow)->choice = 2, g.find(glow)->in[0].box = edge, g.find(glow)->in[1].box = color;
    g.boxes[0].in[Glow].box = glow;
    return g;
}
void useSurface(Material& m, const std::filesystem::path& file) {
    std::array<float, SurfaceGraph::dials> first{};
    if (!file.empty()) {
        const auto graph = SurfaceGraph::load(file);
        const auto boxes = graph.dial();
        for (size_t k = 0; k < first.size(); k++)
            first[k] = boxes[k] ? boxes[k]->in[0].value[0] : 0;
    }
    m.graph = file.empty() ? "" : std::filesystem::absolute(file).lexically_normal().string();
    m.dial1 = first[0], m.dial2 = first[1], m.dial3 = first[2], m.dial4 = first[3];
}
std::filesystem::path madeSurface(const std::filesystem::path& file) {
    auto name = file.filename();
    name += ".made";
    return file.parent_path() / ".surfaces" / name;
}
// The file: "made <sum of the code> <holes> <moves>", then for each API "<api> <sum of the engine> <count>" and for each shader
// "<name> <size>", each on a line, with the bytes after it.
MadeSurface MadeSurface::load(const std::filesystem::path& file, const std::filesystem::path& shaders, const std::string& api) {
    MadeSurface out;
    if (!hasFile(madeSurface(file)))
        return out;
    const auto bytes = readFile(madeSurface(file));
    size_t at = 0;
    auto line = [&] {
        const auto end = std::min(bytes.find('\n', at), bytes.size());
        std::istringstream words(bytes.substr(at, end - at));
        at = std::min(end + 1, bytes.size());
        return words;
    };
    std::string word;
    uint64_t sum = 0;
    auto head = line();
    if (!(head >> word >> sum >> out.holes >> out.moves) || word != "made")
        return {};
    while (at < bytes.size()) {
        std::string name;
        uint64_t engine = 0;
        size_t count = 0;
        auto part = line();
        if (!(part >> name >> engine >> count) || count > 8)
            return {};
        const bool wanted = name == api && engine == engineSum(shaders, api);
        while (count--) {
            size_t size = 0;
            auto one = line();
            if (!(one >> name >> size) || size > bytes.size() - at)
                return {};
            if (wanted)
                out.shaders[name] = bytes.substr(at, size);
            at += size;
        }
    }
    out.now = !out.shaders.empty() && sumOf(SurfaceGraph::load(file).code()) == sum;
    return out;
}
bool surfaceReady(const std::filesystem::path& file, const std::filesystem::path& shaders) {
    return std::ranges::all_of(apis, [&](auto* api) { return MadeSurface::load(file, shaders, api).now; });
}
void makeSurface(const std::filesystem::path& file, const std::filesystem::path& shaders, const std::filesystem::path& engine) {
    ENGINE_PROFILE("Make a surface");
    namespace fs = std::filesystem;
    const auto graph = SurfaceGraph::load(file);
    const auto code = graph.code(); // Throws when it is wrong.
    wchar_t program[MAX_PATH]{};
    GetModuleFileNameW(nullptr, program, MAX_PATH);
    const fs::path tool = "build/bgfx.cmake/bin/shaderc.exe", home = fs::absolute(fs::exists(engine / tool) ? engine : fs::path(program).parent_path()); // AQUA can run in another folder than its own.
    const auto compiler = home / tool, sources = fs::absolute(shaders);
    if (!fs::exists(compiler) || !fs::exists(sources / "lit.sh"))
        throw std::runtime_error("The surface " + file.filename().string() + " needs the shader compiler of the engine: " + compiler.string() + ". Run Scripts/build.cmd once");
    static std::atomic<int> turn = 0;
    const auto work = fs::temp_directory_path() / std::format("aqua-surface-{}-{}", GetCurrentProcessId(), turn++);
    struct Clean {
        fs::path folder;
        ~Clean() {
            std::error_code ec;
            fs::remove_all(folder, ec);
        }
    } clean{work};
    fs::create_directories(work);
    writeFile(work / "own_code.sh", code);
    struct Job {
        size_t api;
        const char *name, *source;
        std::string result{}, said{};
    };
    std::vector<Job> all;
    for (size_t a = 0; a < std::size(apis); a++) {
        all.push_back({a, "fs", "fs_litcut"}), all.push_back({a, "fs_depth", "fs_prepasscut"});
        if (graph.uses(SurfaceGraph::Move))
            for (auto* vertex : {"vs_lit", "vs_many", "vs_skin"})
                all.push_back({a, vertex, vertex});
    }
    std::atomic<size_t> next = 0;
    auto run = [&] {
        for (size_t i; (i = next++) < all.size();) {
            auto& job = all[i];
            const auto out = work / std::format("{}.bin", i), log = work / std::format("{}.txt", i);
            auto line = std::format(L"\"{}\" -f \"{}.sc\" -o \"{}\" --type {} --platform windows -p {} -i \"{}\" -i \"{}\" -i \"{}\" --varyingdef \"{}\" --define SURFACE=1", compiler.wstring(), (sources / job.source).wstring(), out.wstring(),
                                    job.name[0] == 'v' ? L"vertex" : L"fragment", fs::path(profiles[job.api]).wstring(), work.wstring(), sources.wstring(), (home / "ThirdParty/bgfx/src").wstring(), (sources / "varying.def.sc").wstring());
            SECURITY_ATTRIBUTES share{sizeof(share), nullptr, TRUE};
            const HANDLE said = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &share, CREATE_ALWAYS, 0, nullptr);
            // Only this handle goes to the compiler: others would stay open while it runs.
            SIZE_T size = 0;
            InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
            std::string list(size, '\0');
            STARTUPINFOEXW start{};
            start.StartupInfo.cb = sizeof(start), start.StartupInfo.dwFlags = STARTF_USESTDHANDLES, start.StartupInfo.hStdOutput = start.StartupInfo.hStdError = said;
            start.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list.data());
            HANDLE only[]{said};
            InitializeProcThreadAttributeList(start.lpAttributeList, 1, 0, &size);
            UpdateProcThreadAttribute(start.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, only, sizeof(only), nullptr, nullptr);
            PROCESS_INFORMATION process{};
            DWORD result = 1;
            if (CreateProcessW(compiler.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS | EXTENDED_STARTUPINFO_PRESENT, nullptr, sources.c_str(), &start.StartupInfo, &process)) {
                if (WaitForSingleObject(process.hProcess, 120000) != WAIT_OBJECT_0)
                    TerminateProcess(process.hProcess, 1), WaitForSingleObject(process.hProcess, INFINITE);
                GetExitCodeProcess(process.hProcess, &result);
                CloseHandle(process.hThread), CloseHandle(process.hProcess);
            }
            DeleteProcThreadAttributeList(start.lpAttributeList);
            CloseHandle(said);
            std::error_code ec;
            if (!result && fs::exists(out, ec))
                job.result = readFile(out);
            else
                job.said = fs::exists(log, ec) ? readFile(log) : "";
        }
    };
    {
        std::vector<std::jthread> crew;
        for (unsigned i = 0; i < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 6u); i++)
            crew.emplace_back(run);
    }
    std::string bytes = std::format("made {} {} {}\n", sumOf(code), int(graph.uses(SurfaceGraph::Hole)), int(graph.uses(SurfaceGraph::Move)));
    for (size_t a = 0; a < std::size(apis); a++) {
        bytes += std::format("{} {} {}\n", apis[a], engineSum(shaders, apis[a]), all.size() / std::size(apis));
        for (auto& job : all)
            if (job.api == a) {
                if (job.result.empty())
                    throw std::runtime_error(std::format("The shader of {} cannot be made for {}: {}", file.filename().string(), apis[a], job.said.substr(0, 600)));
                bytes += std::format("{} {}\n", job.name, job.result.size()) + job.result;
            }
    }
    fs::create_directories(madeSurface(file).parent_path());
    writeFile(madeSurface(file), bytes);
}
} // namespace engine
