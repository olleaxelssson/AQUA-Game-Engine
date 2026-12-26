#include <engine/tool.hpp>
#include <algorithm>
#include <filesystem>
#include <stdexcept>
namespace engine {
namespace {
std::vector<ToolType>& all() {
    static std::vector<ToolType> list;
    return list;
}
std::vector<std::string>& wrong() {
    static std::vector<std::string> list;
    return list;
}
} // namespace
const std::vector<ToolType>& toolTypes() { return all(); }
const std::vector<std::string>& toolProblems() { return wrong(); }
void forgetTools() { all().clear(), wrong().clear(); }
ToolScript::ToolScript(ToolType type, std::source_location where) noexcept {
    type.file = std::filesystem::path(where.file_name()).filename().string();
    if (type.name.empty() || type.name.find_first_of("#|\"\n") != type.name.npos || !type.make)
        wrong().push_back("The tool in " + type.file + " is left out: it needs a name without # | and \", and a way to make it");
    else if (std::ranges::count(all(), type.name, &ToolType::name))
        wrong().push_back("The tool in " + type.file + " is left out: there is already one with the name " + type.name);
    else
        all().push_back(std::move(type));
}
std::string toolTemplate(const std::string& name) {
    std::string text = R"(#include <engine/tool.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Tool {
    float up = 1;
    void draw(ToolWindow& window) override {
        window.text("Moves the selected objects up.");
        window.number("Meters", up, -100, 100);
        if (window.button("Move")) {
            Level next = window.level();
            for (int i : window.selection())
                next.objects[size_t(i)].transform.position.y += up;
            window.change(std::move(next), "Move up");
        }
    }
};
ToolScript tool({"NAME", "Moves the selected objects up", makeTool<Code>});
}
)";
    return text.replace(text.find("NAME"), 4, name);
}
} // namespace engine
