#include <engine/tool.hpp>
#include <format>
using namespace engine;
namespace {
struct Code : Tool {
    std::string find, with, name = "Crate #";
    int way = 0, first = 1;
    void draw(ToolWindow& window) override {
        window.text(std::format("Selected objects: {}", window.selection().size()));
        window.choice("How", way, {"New names", "Replace a word"});
        if (way == 0) {
            window.words("Name", name);
            window.whole("First number", first, 0, 100000);
            window.text("# becomes the number: " + made(0) + ", " + made(1) + ", ...");
        } else {
            window.words("Find", find);
            window.words("Replace with", with);
        }
        if (!window.button("Rename"))
            return;
        Level next = window.level();
        int n = 0;
        for (int i : window.selection()) {
            auto& o = next.objects[size_t(i)];
            if (way == 0)
                o.name = made(n++);
            else if (const auto at = find.empty() ? std::string::npos : o.name.find(find); at != std::string::npos)
                o.name.replace(at, find.size(), with), n++;
        }
        if (!n)
            return window.say("No selected object has that word in its name");
        window.change(std::move(next), std::format("{} names", n));
    }
    std::string made(int k) const {
        auto out = name;
        if (const auto at = out.find('#'); at != std::string::npos)
            return out.replace(at, 1, std::to_string(first + k));
        return out + " " + std::to_string(first + k);
    }
};
ToolScript tool({"Rename many", "Gives all selected objects names with a number, or replaces a word in their names", makeTool<Code>});
}
