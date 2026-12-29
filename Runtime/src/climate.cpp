// The weather that changes by itself, and what floats on its sea.
#include "engine/climate.hpp"
#include "engine/component.hpp"
#include "engine/flat.hpp"
#include "engine/log.hpp"
#include "engine/math.hpp"
#include <bx/math.h>
#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <sstream>
#include <stdexcept>
namespace engine {
const std::array<WeatherQuantity, WeatherPlan::Count> weatherQuantities{{
    {"clouds", 0, 0, 1, false},     // The part of the sky.
    {"gloom", 0, 0, 1, false},      // How dark the clouds make the day.
    {"rain", 0, 0, 1, true},
    {"wind", 5, 0, 60, false},      // Meters per second.
    {"gusts", .3f, 0, 1, false},    // How much the wind changes.
    {"fog", 0, 0, .05f, false},     // More of it in each meter of air.
    {"sea", 1, 0, 10, false},       // Times the height of the waves of the level.
    {"lightning", 0, 0, 60, true},  // Flashes in a minute.
    {"colors", 1, 0, 2, false},     // Strength of the colors of the picture.
    {"warmth", 0, -1, 1, false},    // Of the picture.
}};
float WeatherPlan::Sound::at(float x) const {
    if (x <= points.front().first)
        return points.front().second;
    for (size_t i = 1; i < points.size(); i++)
        if (auto [b, high] = points[i]; x < b) {
            auto [a, low] = points[i - 1];
            return low + (high - low) * (x - a) / (b - a);
        }
    return points.back().second;
}
static std::string trimmed(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\xef\xbb\xbf");
    return a == s.npos ? "" : s.substr(a, s.find_last_not_of(" \t\r") + 1 - a);
}
static float numberOf(const std::string& text) {
    const auto s = trimmed(text);
    float out = 0;
    const auto [end, wrong] = std::from_chars(s.data(), s.data() + s.size(), out);
    if (wrong != std::errc{} || end != s.data() + s.size() || !std::isfinite(out))
        throw std::runtime_error(s.empty() ? "a number is missing" : "\"" + s + "\" is not a number");
    return out;
}
static WeatherPlan::Range rangeOf(const std::string& text, float low, float high) { // 3, or 3 to 8.
    const auto to = text.find(" to ");
    WeatherPlan::Range out{numberOf(text.substr(0, to)), numberOf(to == text.npos ? text : text.substr(to + 4))};
    if (out.low > out.high)
        throw std::runtime_error("the first number must not be more than the second");
    if (out.low < low || out.high > high)
        throw std::runtime_error(std::format("it must be from {:g} to {:g}", low, high));
    return out;
}
WeatherPlan WeatherPlan::parse(const std::string& text) {
    WeatherPlan out;
    State normal;
    for (size_t q = 0; q < Count; q++)
        normal.values[q] = {weatherQuantities[q].normal, weatherQuantities[q].normal};
    std::vector<std::tuple<size_t, int, std::string, float>> links; // State, line, name, how likely.
    enum { Nothing, Normal, Sounds, Weather } part = Nothing;
    std::istringstream all(text);
    int line = 0;
    try {
        for (std::string raw; std::getline(all, raw);) {
            line++;
            const auto s = trimmed(raw.substr(0, raw.find('#')));
            if (s.empty())
                continue;
            if (s.front() == '[') {
                if (s.back() != ']' || trimmed(s.substr(1, s.size() - 2)).empty())
                    throw std::runtime_error("write a name between [ and ]");
                const auto name = trimmed(s.substr(1, s.size() - 2));
                part = name == "normal" ? Normal : name == "sounds" ? Sounds : Weather;
                if (part == Weather) {
                    if (std::ranges::count(out.states, name, &State::name))
                        throw std::runtime_error("there are two of " + name);
                    out.states.push_back(normal), out.states.back().name = name;
                }
                continue;
            }
            const auto sign = s.find('=');
            if (sign == s.npos || part == Nothing)
                throw std::runtime_error(part == Nothing ? "begin with a name in [ ]" : "write name = value");
            const auto key = trimmed(s.substr(0, sign)), value = trimmed(s.substr(sign + 1));
            if (part == Sounds) {
                Sound sound{.object = key};
                const auto space = value.find(' ');
                const auto what = value.substr(0, space);
                const auto it = std::ranges::find(weatherQuantities, what, [](auto& q) { return std::string(q.name); });
                if (it == weatherQuantities.end() && what != "height" && what != "hour")
                    throw std::runtime_error("there is no quantity " + what);
                sound.quantity = what == "hour" ? Hour : size_t(it - weatherQuantities.begin()); // The end is Height.
                for (auto& pair : splitNames(space == value.npos ? "" : value.substr(space))) {
                    const auto gap = pair.find(' ');
                    const float x = numberOf(pair.substr(0, gap)), y = numberOf(gap == pair.npos ? "" : pair.substr(gap));
                    if (y < 0 || y > 1 || (!sound.points.empty() && x <= sound.points.back().first))
                        throw std::runtime_error("a volume is from 0 to 1, and each amount is more than the one before");
                    sound.points.push_back({x, y});
                }
                if (sound.points.empty())
                    throw std::runtime_error("write a quantity, and then amounts with their volumes: rain 0 0, 1 1");
                out.sounds.push_back(std::move(sound));
                continue;
            }
            auto& state = part == Normal ? normal : out.states.back();
            if (key == "minutes")
                state.minutes = rangeOf(value, .02f, 1440);
            else if (key == "fade")
                state.fade = rangeOf(value, 0, 3600);
            else if (key == "next" && part == Weather)
                for (auto& one : splitNames(value)) {
                    const auto space = one.rfind(' ');
                    const float likely = space == one.npos ? 1 : numberOf(one.substr(space));
                    if (likely <= 0)
                        throw std::runtime_error("the number after a name must be more than 0");
                    links.push_back({out.states.size() - 1, line, trimmed(one.substr(0, space)), likely});
                }
            else {
                const auto it = std::ranges::find(weatherQuantities, key, [](auto& q) { return std::string(q.name); });
                if (it == weatherQuantities.end())
                    throw std::runtime_error("there is no " + key);
                state.values[size_t(it - weatherQuantities.begin())] = rangeOf(value, it->low, it->high);
            }
        }
        for (auto& [from, at, name, likely] : links)
            line = at, out.states[from].next.push_back({out.find(name), likely});
    } catch (const std::exception& e) {
        throw std::runtime_error(std::format("line {}: {}", line, e.what()));
    }
    if (out.states.empty())
        throw std::runtime_error("it has no weather: write a name in [ ]");
    for (auto& s : out.states)
        if (s.next.empty() && out.states.size() > 1)
            throw std::runtime_error(s.name + " has no next: the weather would stay there");
    return out;
}
WeatherPlan WeatherPlan::load(const std::filesystem::path& file) {
    try {
        return parse(readFile(file, true));
    } catch (const std::exception& e) {
        throw std::runtime_error(file.filename().string() + ", " + e.what());
    }
}
size_t WeatherPlan::find(const std::string& name) const {
    const auto it = std::ranges::find(states, name, &State::name);
    if (it == states.end())
        throw std::runtime_error("there is no weather " + name);
    return size_t(it - states.begin());
}
WeatherCycle::WeatherCycle(const WeatherPlan& plan, uint32_t seed) : plan(&plan), seed(seed & 0xffffff) { begin(0, 0), from = to; }
float WeatherCycle::chance(uint32_t which) const { // 0 to 1. Of the seed and the turn alone, so that a saved game needs no more.
    uint32_t h = seed * 0x9e3779b1u ^ turn * 0x85ebca77u ^ which * 0xc2b2ae3du;
    h = (h ^ h >> 16) * 0x85ebca6bu, h = (h ^ h >> 13) * 0xc2b2ae35u;
    return float((h ^ h >> 16) >> 8) / 16777216.f;
}
void WeatherCycle::begin(size_t state, float seconds) {
    from = values();
    now = state, turn = (turn + 1) & 0xffffff;
    auto& s = plan->states[state];
    auto pick = [&](uint32_t which, WeatherPlan::Range r) { return r.low + (r.high - r.low) * chance(which); };
    for (size_t q = 0; q < WeatherPlan::Count; q++)
        to[q] = pick(uint32_t(q) + 3, s.values[q]);
    gone = 0, fade = seconds < 0 ? pick(1, s.fade) : seconds;
    left = fade + pick(2, s.minutes) * 60;
}
void WeatherCycle::step(float seconds) {
    gone = std::min(gone + seconds, std::max(fade, 1.f)); // It must not grow for hours: a float would lose the small steps.
    if (stays || (left -= seconds) > 0)
        return;
    auto& next = plan->states[now].next;
    if (next.empty())
        return void(left = 60);
    float all = 0;
    for (auto& n : next)
        all += n.second;
    float dice = chance(0) * all;
    size_t to0 = next.back().first;
    for (auto& [state, likely] : next)
        if ((dice -= likely) < 0) {
            to0 = state;
            break;
        }
    begin(to0, -1);
}
void WeatherCycle::hold(size_t state, float seconds) {
    if (state >= plan->states.size())
        throw std::out_of_range("There is no weather with this number");
    if (state != now || seconds >= 0)
        begin(state, seconds);
    stays = true;
}
void WeatherCycle::release() { stays = false; }
WeatherCycle::Values WeatherCycle::values() const {
    Values out;
    auto smooth = [](float x) {
        x = std::clamp(x, 0.f, 1.f);
        return x * x * (3 - 2 * x);
    };
    const float t = arrived();
    for (size_t q = 0; q < out.size(); q++) {
        const float at = !weatherQuantities[q].late ? t : to[q] > from[q] ? (t - .4f) / .6f : t / .6f;
        out[q] = from[q] + (to[q] - from[q]) * smooth(at);
    }
    return out;
}
static float markOf(const WeatherPlan& plan) { // Another list of states has another number.
    uint32_t h = 2166136261u;
    for (auto& s : plan.states)
        for (char c : s.name + "\n")
            h = (h ^ uint8_t(c)) * 16777619u;
    return float((h ^ h >> 24) & 0xffffff);
}
std::vector<float> WeatherCycle::save() const {
    std::vector<float> out{markOf(*plan), float(seed), float(turn), float(now), float(stays), gone, fade, left};
    out.insert(out.end(), from.begin(), from.end()), out.insert(out.end(), to.begin(), to.end());
    return out;
}
bool WeatherCycle::load(const std::vector<float>& v) {
    if (v.size() != 8 + 2 * WeatherPlan::Count || v[0] != markOf(*plan) || !std::ranges::all_of(v, [](float x) { return std::isfinite(x); }) || v[3] < 0 || v[3] >= float(plan->states.size()))
        return false;
    seed = uint32_t(std::clamp(v[1], 0.f, 16777215.f)), turn = uint32_t(std::clamp(v[2], 0.f, 16777215.f)), now = size_t(v[3]), stays = v[4] > 0;
    gone = std::max(v[5], 0.f), fade = std::max(v[6], 0.f), left = v[7];
    for (size_t q = 0; q < WeatherPlan::Count; q++)
        from[q] = std::clamp(v[8 + q], weatherQuantities[q].low, weatherQuantities[q].high), to[q] = std::clamp(v[8 + WeatherPlan::Count + q], weatherQuantities[q].low, weatherQuantities[q].high);
    return true;
}
namespace {
using Plan = WeatherPlan;
struct Climate : Behaviour {
    std::string file;
    float pace, push, fade = -1, wind = 0, rain = 0, time = 0;
    uint32_t seed;
    int held = 0, asked = 0; // The number of the weather that stays, or 0. asked: of the last step.
    Plan plan;
    std::optional<WeatherCycle> sky;
    std::string names; // For the list in AQUA.
    std::vector<std::pair<size_t, float>> seas; // Water, and the height of its waves in the level.
    struct Voice {
        size_t object;
        std::vector<const Plan::Sound*> parts;
        float now = 0;
    };
    std::vector<Voice> voices;
    explicit Climate(const Component& c) : file(c.file), pace(c.values.at("pace")), push(c.values.at("push")), seed(uint32_t(c.values.at("seed"))) {}
    void start() override {
        if (world->plane() != Plane::None)
            throw std::runtime_error("It is for 3D levels");
        if (file.empty())
            throw std::runtime_error("choose a .weather file");
        plan = Plan::load(file);
        names = "By itself";
        for (auto& s : plan.states)
            (names += '\0') += s.name;
        names += '\0';
        sky.emplace(plan, seed ? seed : uint32_t(any(1, 16777215)));
        // shortcut: water that a Region brings later keeps its own waves, look for it again when a level has both.
        for (size_t i = 0; i < world->size(); i++)
            if (auto* c = findComponent(world->object(i), "Water"))
                seas.push_back({i, valueOf(*c, "height", .25f)});
        for (auto& s : plan.sounds) {
            const auto found = world->find(s.object);
            if (found.empty() || world->object(found[0]).sound.file.empty())
                warn("weather", "{}: no object {} with a sound", file, s.object);
            else if (auto it = std::ranges::find(voices, found[0], &Voice::object); it != voices.end())
                it->parts.push_back(&s);
            else
                voices.push_back({found[0], {&s}});
        }
        obey();
        if (held) // It was held when the game began: no way there.
            sky->hold(size_t(held) - 1, 0);
        show(0);
    }
    void obey() { // The kept number "weather" is what other scripts, buttons and rules set. "weather.fade": the seconds for it.
        const int kept = int(world->kept("weather"));
        if (held != asked) // Changed in AQUA.
            world->keep("weather", float(held));
        else
            held = kept;
        held = held < 0 || held > int(plan.states.size()) ? 0 : held;
        if (std::exchange(asked, held) == held)
            return;
        if (!held)
            return sky->release();
        sky->hold(size_t(held) - 1, fade >= 0 ? fade : world->kept("weather.fade", -1));
        info("weather", "{} stays", plan.states[size_t(held) - 1].name);
    }
    void update(float dt) override {
        obey();
        const auto before = sky->state();
        sky->step(dt * pace);
        if (sky->state() != before)
            info("weather", "{} comes after {}", plan.states[sky->state()].name, plan.states[before].name);
        show(dt);
    }
    void show(float dt) {
        const auto v = sky->values();
        time += dt;
        const float gust = .5f * std::sin(time * .53f) + .3f * std::sin(time * 1.37f + 1) + .2f * std::sin(time * 3.1f + 2); // -1 to 1.
        wind = v[Plan::Wind] * (1 + .6f * v[Plan::Gusts] * gust), rain = std::clamp(v[Plan::Rain] * (1 + .35f * v[Plan::Gusts] * gust), 0.f, 1.f);
        auto& air = world->air();
        air.clouds = std::max(air.clouds, v[Plan::Clouds]), air.gloom = std::max(air.gloom, v[Plan::Gloom]), air.rain = std::max(air.rain, rain), air.soak = 1.6f;
        air.breeze = std::max(air.breeze, wind), air.wind = std::max(air.wind, 3 + .9f * v[Plan::Wind]); // Clouds are high up, where there is more wind and no gusts.
        world->mood(1, v[Plan::Fog]), world->tone(v[Plan::Colors], 1, v[Plan::Warmth], 0);
        if (findComponent(world->object(self), "Storm"))
            world->set(self, "Storm", "every", v[Plan::Lightning] > .05f ? 60 / v[Plan::Lightning] : 0);
        for (auto& [i, height] : seas)
            world->set(i, "Water", "height", height * v[Plan::Sea]);
        auto* walker = world->walker();
        for (auto& voice : voices) {
            float loud = 1;
            for (auto* s : voice.parts)
                loud *= s->at(s->quantity == Plan::Hour ? air.hour < 0 ? 12 : air.hour : s->quantity == Plan::Height ? walker ? walker->feet().y : 0 : s->quantity == Plan::Wind ? wind : s->quantity == Plan::Rain ? rain : v[s->quantity]);
            loud *= world->object(voice.object).sound.volume;
            if (loud < .004f)
                loud = 0;
            if (loud > 0 && voice.now <= 0)
                world->play(voice.object, loud);
            else if (loud <= 0 && voice.now > 0)
                world->play(voice.object, 0); // Ends it.
            else if (std::abs(loud - voice.now) > .003f)
                world->loudness(voice.object, loud);
            else
                continue;
            voice.now = loud;
        }
        if (const float over = (wind - 12) * .07f * push; walker && over > 0 && !world->riding()) // A wall on the windy side gives shelter.
            if (!world->physics().raycast(world->middle(), windWay * -1, 6))
                world->carry(world->ground(windWay * std::min(over, 2.5f)));
    }
    std::vector<float> save() const override { return sky ? sky->save() : std::vector<float>{}; }
    void load(const std::vector<float>& v) override {
        if (sky && sky->load(v))
            asked = held = sky->holds() ? int(sky->state()) + 1 : 0;
    }
    void inspect(Values& v) override {
        v("hold", held, 0, int(plan.states.size()), "The weather that stays. By itself: it changes", names.empty() ? nullptr : names.c_str());
        v("fade", fade, -1, 600, "Seconds for the change to it. -1: as in the file");
        v("pace", pace, 0, 1000, "Times as fast. 0: the weather stands still");
        if (!sky)
            return;
        float part = sky->arrived(), left = sky->remaining(); // Only to look at.
        v("weather", plan.states[sky->state()].name), v("arrived", part), v("left", left), v("wind", wind), v("rain", rain);
    }
};
struct Afloat : Behaviour { // Rolls and heaves with the waves of the Water that it is in.
    float roll, rise, seconds, heel, time;
    size_t sea = SIZE_MAX;
    Vec3 home, turn;
    explicit Afloat(const Component& c) : roll(c.values.at("roll") * pi / 180), rise(c.values.at("rise")), seconds(c.values.at("seconds")), heel(c.values.at("heel") * pi / 180), time(any(0, 100)) {}
    void start() override {
        home = world->object(self).transform.position, turn = world->object(self).transform.rotation;
        const auto at = world->position(self);
        float best = 1e30f;
        for (size_t i = 0; i < world->size(); i++)
            if (findComponent(world->object(i), "Water")) {
                const auto m = world->pose(i);
                const float top = m.m[13] + .5f * std::abs(m.m[5]), away = std::abs(top - at.y);
                if (std::abs(m.m[12] - at.x) <= .5f * std::hypot(m.m[0], m.m[8]) && std::abs(m.m[14] - at.z) <= .5f * std::hypot(m.m[2], m.m[10]) && away < best)
                    best = away, sea = i;
            }
        if (sea == SIZE_MAX)
            throw std::runtime_error("there is no Water where it is");
    }
    void update(float dt) override {
        time += dt;
        const float waves = valueOf(*findComponent(world->object(sea), "Water"), "height", .25f), w = 2 * pi / seconds, high = std::sqrt(waves); // High waves are longer too: they do not turn it over.
        const float strong = std::min(world->air().breeze / 20, 1.5f);
        // Its own roll and pitch first, then how it lies, and then the wind from the east.
        const Matrix own = Transform{.rotation = {.35f * roll * high * std::sin(w * time * .91f + 1), 0, roll * high * (.8f * std::sin(w * time) + .2f * std::sin(w * time * 2.3f))}}.matrix();
        const Matrix rest = Transform{.rotation = turn}.matrix(), lean = Transform{.rotation = {0, 0, -heel * strong * strong}}.matrix();
        Matrix lies, all;
        bx::mtxMul(lies.m, own.m, rest.m), bx::mtxMul(all.m, lies.m, lean.m);
        world->move(self, home + Vec3{0, rise * waves * (.7f * std::sin(w * time * .83f) + .3f * std::sin(w * time * 1.71f)), 0},
                    decompose(all).rotation);
    }
    std::vector<float> save() const override { return {time}; }
    void load(const std::vector<float>& v) override { time = v.at(0); }
};
} // namespace
std::vector<ComponentType> climateTypes() {
    using Needs = ComponentType::Needs;
    return {{"Climate",
             "Weather that changes by itself, from a .weather file: clouds, darkness, rain, wind, fog, the height of the sea, lightning and sounds. For lightning, give the object a Storm too",
             {{"pace", 1, 0, 1000, false, "Times as fast. 0: the weather stands still"},
              {"push", 1, 0, 5, false, "How much strong wind pushes the player. 0: not at all"},
              {"seed", 0, 0, 16777215, true, "The same number gives the same weather each time. 0: by chance"}},
             Needs::Nothing,
             makeBehaviour<Climate>,
             ".weather"},
            {"Afloat",
             "A ship at anchor: it rolls and heaves with the waves of the Water where it is, and leans in strong wind. Put its parts below an object with this",
             {{"roll", 5, 0, 45, false, "Degrees to the sides, in waves of 1 m"},
              {"rise", .5f, 0, 2, false, "Part of the height of the waves that it goes up and down"},
              {"seconds", 5, .5f, 60, false, "For one roll. More for a large ship"},
              {"heel", 3, 0, 45, false, "Degrees that it leans in a wind of 20 m per second"}},
             Needs::Still,
             makeBehaviour<Afloat>}};
}
} // namespace engine
