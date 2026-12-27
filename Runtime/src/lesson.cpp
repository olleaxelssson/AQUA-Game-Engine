#include <engine/component.hpp>
#include <engine/lesson.hpp>
#include <engine/math.hpp>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
namespace engine {
static LessonCheck readCheck(std::istringstream& in) {
    LessonCheck c;
    in >> c.what;
    if (c.what == "is" || c.what == "not")
        std::getline(in >> std::ws, c.field);
    else if (c.what == "has" || c.what == "changed" || c.what == "back") {
        in >> std::quoted(c.object);
        if (c.what == "has" && !(in >> std::ws).eof())
            in >> c.group;
    } else if (c.what == "value") {
        std::string sign;
        in >> std::quoted(c.object) >> c.group >> c.field >> sign >> c.number;
        c.above = sign == ">";
        if (sign != ">" && sign != "<")
            throw std::runtime_error("Use > or <");
    } else
        throw std::runtime_error("Unknown check: " + c.what);
    if (!in || !(in >> std::ws).eof() || (c.object.empty() && c.field.empty()))
        throw std::runtime_error("This check is not complete");
    return c;
}
Lesson Lesson::parse(const std::string& text, const std::string& file) {
    Lesson out;
    std::istringstream input(text);
    int number = 0;
    for (std::string row; std::getline(input, row);) {
        number++;
        if (row.ends_with('\r'))
            row.pop_back();
        std::istringstream in(row);
        std::string word, rest;
        if (!(in >> word) || word[0] == '#')
            continue;
        try {
            auto step = [&]() -> LessonStep& {
                if (out.steps.empty())
                    throw std::runtime_error("Begin a step first");
                return out.steps.back();
            };
            if (word == "needs" || word == "check")
                (word == "needs" ? out.needs : step().checks).push_back(readCheck(in));
            else if (std::getline(in >> std::ws, rest); rest.empty())
                throw std::runtime_error("Nothing after " + word);
            else if (word == "lesson")
                out.name = rest;
            else if (word == "about")
                out.about = rest;
            else if (word == "level")
                out.level = rest;
            else if (word == "step")
                out.steps.push_back({rest, {}, {}, {}});
            else if (word == "text")
                step().text += (step().text.empty() ? "" : " ") + rest;
            else if (word == "do") {
                std::istringstream acts(rest);
                for (std::string act; std::getline(acts, act, '|');)
                    step().acts.push_back(act);
            } else
                throw std::runtime_error("Unknown word: " + word);
        } catch (const std::exception& e) {
            throw std::runtime_error(file + ":" + std::to_string(number) + ": " + e.what());
        }
    }
    if (out.name.empty() || out.level.empty() || out.steps.empty())
        throw std::runtime_error(file + ": a lesson has a name, a level and steps");
    return out;
}
Lesson Lesson::load(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        throw std::runtime_error("Cannot read " + file.string());
    return parse({std::istreambuf_iterator<char>(in), {}}, file.filename().string());
}
std::map<std::string, Vec3> placesIn(const Level& level) {
    std::map<std::string, Vec3> out;
    for (auto& o : level.objects)
        out[o.name] = o.transform.position;
    return out;
}
static bool holdsFor(const LessonCheck& c, const Object& o, const LessonState& s) {
    if (c.what == "changed" || c.what == "back") {
        const auto from = s.begin.find(o.name);
        return from != s.begin.end() && (length(o.transform.position - from->second) > .01f) == (c.what == "changed");
    }
    const auto part = std::find_if(o.components.begin(), o.components.end(), [&](auto& x) { return x.type == c.group; });
    if (c.what == "has")
        return c.group.empty() || part != o.components.end();
    const auto& t = o.transform;
    const Vec3* place = c.group == "position" ? &t.position : c.group == "rotation" ? &t.rotation : c.group == "scale" ? &t.scale : nullptr;
    float now;
    if (c.group == "body")
        now = float(o.body);
    else if (place)
        now = c.field == "x" ? place->x : c.field == "y" ? place->y : place->z;
    else if (part == o.components.end())
        return false;
    else if (auto value = part->values.find(c.field); value != part->values.end())
        now = value->second;
    else { // As the component begins.
        auto* type = findComponent(c.group);
        auto field = type ? std::find_if(type->fields.begin(), type->fields.end(), [&](auto& f) { return f.name == c.field; }) : decltype(type->fields.begin()){};
        if (!type || field == type->fields.end())
            return false;
        now = field->value;
    }
    return c.above ? now > c.number : now < c.number;
}
bool holds(const LessonCheck& c, const LessonState& s) {
    if (c.what == "is" || c.what == "not")
        return s.now.contains(c.field) == (c.what == "is");
    return std::any_of(s.level->objects.begin(), s.level->objects.end(), [&](auto& o) { return o.name == c.object && holdsFor(c, o, s); });
}
}
