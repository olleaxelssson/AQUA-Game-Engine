#include <algorithm>
#include <cmath>
#include <engine/effect.hpp>
#include <engine/math.hpp>
#include <format>
#include <iomanip>
#include <sstream>
namespace engine {
float Curve::at(float t) const {
    if (t <= points.front().at)
        return points.front().value;
    for (size_t k = 1; k < points.size(); k++)
        if (auto &a = points[k - 1], &b = points[k]; t < b.at) {
            const float h = b.at - a.at, x = (t - a.at) / h, straight = b.value - a.value;
            const float from = a.slope ? *a.slope * h : straight, to = b.slope ? *b.slope * h : straight;
            return a.value + x * (from + x * (3 * straight - 2 * from - to + x * (from + to - 2 * straight)));
        }
    return points.back().value;
}
Color Effect::Part::color(float t) const {
    for (size_t k = 1; k < colors.size(); k++)
        if (auto &a = colors[k - 1], &b = colors[k]; t < b.at) {
            const float x = std::clamp((t - a.at) / (b.at - a.at), 0.f, 1.f);
            return {mix(a.color.r, b.color.r, x), mix(a.color.g, b.color.g, x), mix(a.color.b, b.color.b, x)};
        }
    return colors.back().color;
}
const std::vector<Effect::Field>& Effect::fields() {
    using P = Part;
    static const std::vector<Field> all{
        {"delay", &P::delay, 0, 60, false, "pls", "Seconds after the start of the effect"},
        {"seconds", &P::seconds, 0, 600, false, "pls", "How long it makes new ones, with rate"},
        {"rate", &P::rate, 0, 5000, false, "pls", "New ones each second. On the way: of each particle that makes them"},
        {"burst", &P::burst, 0, 5000, true, "pls", "New ones at once"},
        {"most", &P::most, 1, 5000, true, "pls", "No new ones while there are this many"},
        {"life", &P::life, .02f, 60, false, "pl", "Seconds until it is gone"},
        {"speed", &P::speed, 0, 200, false, "pl", "Meters per second at the start"},
        {"cone", &P::cone, 0, 180, false, "pl", "Degrees from the up direction. 180: to all sides"},
        {"outward", &P::outward, 0, 1, false, "pl", "1: away from the middle of the shape, and not up"},
        {"inherit", &P::inherit, 0, 1, false, "pl", "The part of the speed of the particle that makes it"},
        {"vary", &P::vary, 0, 1, false, "pls", "How much life, speed, size, turn and pitch differ"},
        {"wide", &P::wide, 0, 200, false, "pls", "Meters across of the shape where they begin"},
        {"high", &P::high, 0, 200, false, "pls", "Meters up of the box"},
        {"deep", &P::deep, 0, 200, false, "pls", "Meters along of the box"},
        {"gravity", &P::gravity, -50, 50, false, "pl", "Meters per second squared, down. Below 0: rises"},
        {"drag", &P::drag, 0, 20, false, "pl", "How fast the air stops them"},
        {"swirl", &P::swirl, -1440, 1440, false, "pl", "Degrees per second around the up direction"},
        {"curl", &P::curl, 0, 50, false, "pl", "Meters per second of whirls in the air that carry them about"},
        {"curl_size", &P::curlSize, .05f, 100, false, "pl", "Meters across of a whirl"},
        {"pull", &P::pull, -200, 200, false, "pl", "Meters per second squared to the middle of the effect. Below 0: away from it"},
        {"pull_reach", &P::pullReach, .05f, 500, false, "pl", "Meters. Those that are further away feel no pull"},
        {"pull_fade", &P::pullFade, 0, 8, false, "pl", "0: the same up to its reach. 1: weaker with the distance"},
        {"pull_line", &P::pullLine, 0, 1, true, "pl", "To the line that goes up through the middle, not to the middle: with swirl a tornado or a beam"},
        {"solid", &P::solid, 0, 1, true, "pl", "They hit the ground and other bodies"},
        {"bounce", &P::bounce, 0, 1, false, "pl", "For solid: the part of the speed that is left after a hit"},
        {"size", &P::size, .005f, 100, false, "p", "Meters across"},
        {"opacity", &P::opacity, 0, 1, false, "p", "1: covers what is behind"},
        {"glow", &P::glow, 0, 100, false, "p", "0: lit by the scene. More: it shines, and adds to what is behind"},
        {"stretch", &P::stretch, 0, 1, false, "p", "Draws a streak of this many seconds along its way"},
        {"trail", &P::trail, 0, 10, false, "p", "Seconds of a tail that stays where the particle was, and fades"},
        {"turn", &P::turn, -1440, 1440, false, "p", "Degrees per second"},
        {"columns", &P::columns, 1, 32, true, "p", "Pictures beside each other in the file"},
        {"rows", &P::rows, 1, 32, true, "p", "Pictures below each other in the file"},
        {"rounds", &P::rounds, 0, 100, false, "p", "Times that they all show in one life. 0: each particle keeps one, by chance"},
        {"bright", &P::bright, 0, 10000, false, "l", "Brightness of the light. The curve of opacity goes over it"},
        {"reach", &P::reach, 0, 1000, false, "ls", "Meters. Light: 0 is by its brightness. Sound: 0 is everywhere"},
        {"volume", &P::volume, 0, 1, false, "s", "How loud"},
        {"pitch", &P::pitch, .1f, 4, false, "s", "2 is an octave higher"},
    };
    return all;
}
static constexpr const char *kindNames[]{"particles", "light", "sound"}, *startNames[]{"point", "ball", "box", "ring", "model"}, *bornNames[]{"effect", "birth", "way", "hit", "end"};
float Effect::length() const {
    if (loop)
        return seconds;
    std::vector<float> ends; // Of the lives of each part.
    float last = 0;
    for (auto& p : parts) {
        const float life = p.kind == Kind::Sound ? 0 : p.life * (1 + p.vary), before = p.parent >= 0 ? ends[size_t(p.parent)] : p.delay + (p.rate > 0 ? p.seconds : 0);
        ends.push_back(before + life), last = std::max(last, ends.back());
    }
    return std::max(last, .1f);
}
void Effect::remove(int part) {
    for (int k = int(parts.size()) - 1; k > part; k--)
        if (parts[size_t(k)].parent == part)
            remove(k);
    parts.erase(parts.begin() + part);
    for (auto& p : parts)
        p.parent -= p.parent > part;
}
std::vector<std::string*> Effect::files() {
    std::vector<std::string*> out;
    for (auto& p : parts)
        for (auto* key : {&p.file, &p.model})
            if (!key->empty() && key->front() != '@')
                out.push_back(key);
    return out;
}
void Effect::check() const {
    auto must = [](bool yes, const std::string& why) {
        if (!yes)
            throw std::runtime_error(why);
    };
    must(seconds >= .05f && seconds <= 600, "an effect takes 0.05 to 600 seconds");
    must(parts.size() <= 32, "an effect has 32 parts at most");
    for (size_t k = 0; k < parts.size(); k++) {
        auto& p = parts[k];
        must((p.parent < 0) == (p.born == Born::Effect) && p.parent < int(k) && p.parent >= -1, p.name + ": what makes it must stand before it");
        must(p.parent < 0 || parts[size_t(p.parent)].kind != Kind::Sound, p.name + ": a sound makes no particles");
        for (auto& f : fields())
            must(p.*f.value >= f.low && p.*f.value <= f.high, std::format("{}: {} goes from {:g} to {:g}", p.name, f.name, f.low, f.high));
        for (auto* c : {&p.sizes, &p.opacities, &p.speeds}) {
            must(!c->points.empty() && c->points.size() <= 32, p.name + ": a curve has 1 to 32 points");
            for (size_t i = 0; i < c->points.size(); i++) {
                auto& at = c->points[i];
                must(at.at >= 0 && at.at <= 1 && (!i || at.at > c->points[i - 1].at) && std::abs(at.value) <= 100 && std::abs(at.slope.value_or(0)) <= 1000, p.name + ": the points of a curve go from 0 to 1");
            }
        }
        must(!p.colors.empty() && p.colors.size() <= 32, p.name + ": it has 1 to 32 colors");
        for (size_t i = 0; i < p.colors.size(); i++) {
            auto& [at, c] = p.colors[i];
            must(at >= 0 && at <= 1 && (!i || at > p.colors[i - 1].at) && std::min({c.r, c.g, c.b}) >= 0 && std::max({c.r, c.g, c.b}) <= 100, p.name + ": the colors go from 0 to 1");
        }
    }
}
std::string Effect::text() const {
    std::ostringstream out;
    out << std::format("effect 1\nround {:.6g} {}\n", seconds, int(loop));
    static const Part plain;
    for (auto& p : parts) {
        out << "part " << kindNames[size_t(p.kind)] << " " << startNames[size_t(p.start)] << " " << bornNames[size_t(p.born)] << " " << p.parent << " " << std::quoted(p.name) << " "
            << std::quoted(p.file) << " " << std::quoted(p.model) << "\n";
        for (auto& f : fields())
            if (p.*f.value != plain.*f.value)
                out << std::format("  {} {:.6g}\n", f.name, p.*f.value);
        for (auto [name, c] : {std::pair{"sizes", &p.sizes}, {"opacities", &p.opacities}, {"speeds", &p.speeds}})
            if (*c != plain.sizes) {
                out << "  " << name << " " << c->points.size();
                for (auto& at : c->points)
                    out << std::format("  {:.6g} {:.6g} ", at.at, at.value) << (at.slope ? std::format("{:.6g}", *at.slope) : "-");
                out << "\n";
            }
        out << "  colors " << p.colors.size();
        for (auto& [at, c] : p.colors)
            out << std::format("  {:.6g} {:.6g} {:.6g} {:.6g}", at, c.r, c.g, c.b);
        out << "\n";
    }
    return out.str();
}
Effect Effect::parse(const std::string& text, const std::string& name) {
    std::istringstream in(text);
    auto wrong = [&](const std::string& why) { return std::runtime_error(name + ": " + why); };
    std::string word;
    int version = 0;
    if (!(in >> word >> version) || word != "effect" || version != 1)
        throw wrong("not an effect of this version");
    Effect e;
    auto choose = [&](auto& to, auto& names) {
        in >> word;
        const auto it = std::ranges::find(names, word);
        if (it == std::end(names))
            throw wrong("unknown word " + word);
        to = std::remove_reference_t<decltype(to)>(it - std::begin(names));
    };
    auto count = [&] {
        size_t n = 0;
        if (!(in >> n) || !n || n > 32)
            throw wrong("a wrong number of points");
        return n;
    };
    while (in >> word && word != "ASSETS") {
        if (word == "round")
            in >> e.seconds >> e.loop;
        else if (word == "part") {
            auto& p = e.parts.emplace_back();
            choose(p.kind, kindNames), choose(p.start, startNames), choose(p.born, bornNames);
            in >> p.parent >> std::quoted(p.name) >> std::quoted(p.file) >> std::quoted(p.model);
        } else if (e.parts.empty())
            throw wrong("unknown word " + word);
        else if (auto& p = e.parts.back(); word == "colors") {
            p.colors.assign(count(), Shade{0, {1, 1, 1}});
            for (auto& [at, c] : p.colors)
                in >> at >> c.r >> c.g >> c.b;
        } else if (word == "sizes" || word == "opacities" || word == "speeds") {
            auto& points = (word == "sizes" ? p.sizes : word == "opacities" ? p.opacities : p.speeds).points;
            points.assign(count(), Curve::Point{});
            for (auto& at : points) {
                std::string slope;
                in >> at.at >> at.value >> slope;
                if (slope != "-")
                    try {
                        at.slope = std::stof(slope);
                    } catch (const std::exception&) {
                        throw wrong("a wrong slope");
                    }
            }
        } else if (const auto f = std::ranges::find(fields(), word, [](auto& f) { return std::string(f.name); }); f != fields().end())
            in >> p.*f->value;
        else
            throw wrong("unknown word " + word);
        if (!in)
            throw wrong("it ends too soon, or a number is wrong");
    }
    try {
        e.check();
    } catch (const std::exception& why) {
        throw wrong(why.what());
    }
    return e;
}
const std::vector<std::string>& Effect::ready() {
    static const std::vector<std::string> names{"Boom", "Fire", "Smoke", "Sparks", "Magic", "Splash"};
    return names;
}
Effect Effect::of(const std::string& file) {
    static constexpr const char* texts[]{
        // Boom
        R"(effect 1
round 3 0
part particles ball effect -1 "Flash" "" ""
  rate 0  burst 6  life .16  speed 0  wide .4  size 3.4  glow 9  vary .4
  sizes 2  0 .4 -  1 1 -
  opacities 2  0 1 -  1 0 -
  colors 2  0 1 .85 .55  1 1 .45 .15
part particles ball effect -1 "Fire" "@puffs" ""
  rate 0  burst 34  life .75  speed 7  outward 1  wide .7  drag 4.5  gravity -1.5  size 1.5  turn 60  glow 3.2  columns 4  rows 4  vary .4
  sizes 3  0 .35 -  .3 1 .8  1 1.25 0
  opacities 3  0 .9 -  .4 .6 -  1 0 -
  colors 4  0 1 .8 .42  .3 1 .42 .1  .7 .5 .1 .02  1 .1 .02 .01
part particles ball effect -1 "Smoke" "@puffs" ""
  delay .08  rate 0  burst 26  life 2.4  speed 3.6  outward .8  wide 1  drag 2.4  gravity -.7  size 2  turn 25  opacity .5  columns 4  rows 4  vary .4
  sizes 2  0 .5 3  1 1.9 .4
  opacities 3  0 0 -  .12 1 -  1 0 -
  colors 2  0 .16 .14 .13  1 .36 .35 .34
part particles point effect -1 "Pieces" "" ""
  rate 0  burst 22  life 1.6  speed 10  cone 80  gravity 9.81  drag .3  solid 1  bounce .35  size .07  stretch .02  glow 7  vary .5
  opacities 3  0 1 -  .6 1 -  1 0 -
  colors 3  0 1 .75 .35  .5 1 .3 .06  1 .4 .05 .02
part particles point way 3 "Tails" "@puffs" ""
  rate 26  life .7  speed .2  cone 180  gravity -.4  size .22  opacity .35  columns 4  rows 4  most 900
  sizes 2  0 .5 -  1 2.2 -
  opacities 2  0 1 -  1 0 -
  colors 1  0 .3 .29 .28
part particles ring effect -1 "Dust" "@puffs" ""
  rate 0  burst 40  life 1.3  speed 8  outward 1  wide .8  drag 4  size .9  opacity .28  columns 4  rows 4
  sizes 2  0 .4 -  1 1.8 -
  opacities 2  0 1 -  1 0 -
  colors 1  0 .55 .5 .44
part light point effect -1 "Light" "" ""
  rate 0  burst 1  life .5  speed 0  bright 260  reach 22  vary 0
  opacities 2  0 1 -4  1 0 0
  colors 2  0 1 .7 .35  1 1 .35 .1
part sound point effect -1 "Bang" "@Explosion" ""
  rate 0  burst 1  reach 80  vary .15
)",
        // Fire
        R"(effect 1
round 1 1
part particles ball effect -1 "Flames" "@puffs" ""
  rate 34  life .85  speed 1.7  cone 9  wide .45  gravity -1.6  drag .8  size .62  turn 40  glow 2.6  columns 4  rows 4
  sizes 3  0 .5 -  .25 1 0  1 .3 -
  opacities 3  0 0 -  .15 .8 -  1 0 -
  colors 4  0 1 .75 .36  .35 1 .4 .08  .75 .7 .12 .02  1 .2 .03 .01
part particles ball effect -1 "Smoke" "@puffs" ""
  rate 7  life 2.6  speed 1.3  cone 12  wide .3  gravity -.5  drag .5  size .7  turn 22  opacity .22  columns 4  rows 4
  sizes 2  0 .6 -  1 2.4 -
  opacities 3  0 0 -  .3 1 -  1 0 -
  colors 1  0 .2 .19 .18
part particles ball effect -1 "Embers" "" ""
  rate 9  life 1.5  speed 2.2  cone 24  wide .4  gravity -.8  drag .6  swirl 50  size .03  glow 9  vary .5
  opacities 3  0 1 -  .7 .8 -  1 0 -
  colors 2  0 1 .6 .2  1 1 .2 .04
part light point effect -1 "Light" "" ""
  rate 12  seconds 1  most 3  life .25  speed 0  bright 6  reach 9  vary .5
  opacities 3  0 0 -  .5 1 0  1 0 -
  colors 1  0 1 .5 .16
)",
        // Smoke
        R"(effect 1
round 1 1
part particles ball effect -1 "Smoke" "@puffs" ""
  rate 13  life 4  speed 1.4  cone 10  wide .4  gravity -.25  drag .35  size .8  turn 18  opacity .42  columns 4  rows 4
  sizes 2  0 .5 2.5  1 3 1.5
  opacities 3  0 0 -  .12 1 -  1 0 0
  colors 2  0 .3 .29 .28  1 .6 .6 .6
)",
        // Sparks
        R"(effect 1
round 1.4 0
part particles point effect -1 "Sparks" "" ""
  rate 0  burst 36  life .9  speed 6.5  cone 65  gravity 9.81  drag .5  solid 1  bounce .45  size .025  stretch .035  glow 14  vary .55
  opacities 3  0 1 -  .6 .9 -  1 0 -
  colors 3  0 1 .9 .6  .5 1 .55 .15  1 .8 .15 .03
part particles point hit 0 "Splinters" "" ""
  rate 0  burst 3  life .22  speed 2.2  cone 80  gravity 9.81  size .015  stretch .03  glow 10  most 200
  colors 1  0 1 .7 .3
part light point effect -1 "Light" "" ""
  rate 0  burst 1  life .18  speed 0  bright 14  reach 7  vary 0
  opacities 2  0 1 -  1 0 -
  colors 1  0 1 .75 .4
)",
        // Magic
        R"(effect 1
round 2 1
part particles ring effect -1 "Ring" "" ""
  rate 60  seconds 2  life 1.5  speed .7  cone 5  wide 1.4  swirl 130  gravity -.3  size .06  glow 8  vary .4
  sizes 3  0 0 -  .2 1 0  1 0 -
  colors 3  0 .35 .75 1  .5 .6 .4 1  1 1 .4 .85
part particles point way 0 "Dust" "" ""
  rate 7  life .7  speed .12  cone 180  size .022  glow 7  most 1500
  opacities 2  0 1 -  1 0 -
  colors 2  0 .7 .85 1  1 .7 .4 1
part particles ball effect -1 "Haze" "@puffs" ""
  rate 6  seconds 2  life 1.8  speed .3  cone 180  wide .7  size 1.1  turn 40  glow .55  opacity .35  columns 4  rows 4
  opacities 3  0 0 -  .5 1 0  1 0 -
  colors 2  0 .25 .45 1  1 .7 .3 1
part light point effect -1 "Light" "" ""
  rate 4  seconds 2  most 3  life .5  speed 0  bright 4  reach 7  vary .2
  opacities 3  0 0 -  .5 1 0  1 0 -
  colors 1  0 .5 .55 1
)",
        // Splash
        R"(effect 1
round 1.6 0
part particles ring effect -1 "Crown" "" ""
  rate 0  burst 60  life .9  speed 4.6  cone 14  outward .25  wide .5  gravity 9.81  drag .4  solid 1  bounce 0  size .07  stretch .03  opacity .75  vary .4
  sizes 2  0 1 -  1 .5 -
  opacities 3  0 1 -  .7 .8 -  1 0 -
  colors 1  0 .78 .9 1
part particles point hit 0 "Drops" "" ""
  rate 0  burst 2  life .3  speed 1.1  cone 60  gravity 9.81  size .025  opacity .7  most 300
  colors 1  0 .85 .94 1
part particles ball effect -1 "Mist" "@puffs" ""
  rate 0  burst 14  life .9  speed 1.8  cone 50  wide .5  drag 2.5  size .7  turn 30  opacity .3  columns 4  rows 4
  sizes 2  0 .5 -  1 1.7 -
  opacities 2  0 1 -  1 0 -
  colors 1  0 .85 .93 1
)"};
    for (size_t k = 0; k < ready().size(); k++)
        if (file == "@" + ready()[k])
            return parse(texts[k], ready()[k]);
    if (file.starts_with('@'))
        throw std::runtime_error("No effect of the engine has the name " + file.substr(1));
    return load(file);
}
Image puffs() {
    constexpr int cells = 4, side = 128, whole = cells * side;
    auto random = [](int x, int y, int z) { // The same on every computer.
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u;
        h = (h ^ h >> 13) * 1274126177u;
        return float((h ^ h >> 16) & 65535) / 65535;
    };
    auto noise = [&](float x, float y, int z) {
        const int i = int(std::floor(x)), j = int(std::floor(y));
        float u = x - float(i), v = y - float(j);
        u *= u * (3 - 2 * u), v *= v * (3 - 2 * v);
        return mix(mix(random(i, j, z), random(i + 1, j, z), u), mix(random(i, j + 1, z), random(i + 1, j + 1, z), u), v);
    };
    Image out{whole, whole, std::vector<uint8_t>(size_t(whole) * whole * 4, 255)};
    for (int y = 0; y < whole; y++)
        for (int x = 0; x < whole; x++) {
            const float t = float(y / side * cells + x / side) / (cells * cells - 1);
            const float u = (float(x % side) + .5f) / side * 2 - 1, v = (float(y % side) + .5f) / side * 2 - 1, far = std::sqrt(u * u + v * v);
            float n = 0, part = .5f, often = 2.2f; // It drifts out and breaks up as it gets older.
            for (int k = 0; k < 5; k++, part *= .5f, often *= 2)
                n += part * noise((u / (1 + .35f * t) + 9) * often, (v / (1 + .35f * t) + 9 + .3f * t) * often, k);
            const float body = 1 - far * 1.08f + (n - .5f) * 1.15f, thick = std::clamp((body - .42f * t) * mix(2.4f, 1.5f, t), 0.f, 1.f);
            auto* p = &out.pixels[(size_t(y) * whole + x) * 4];
            const float shade = std::clamp(.72f + (n - .45f) * 1.1f - v * .14f, 0.f, 1.f); // Lighter at the top.
            p[0] = p[1] = p[2] = uint8_t(255 * shade), p[3] = uint8_t(255 * thick * thick * (3 - 2 * thick) * std::clamp((1 - far) * 8, 0.f, 1.f));
        }
    return out;
}
} // namespace engine
