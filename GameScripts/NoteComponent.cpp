#include <engine/component.hpp>
#include <engine/interface.hpp>
#include <engine/math.hpp>
#include <sstream>
using namespace engine;
namespace {
struct Code : Behaviour {
    float reach;
    int channel;
    bool open = false, sent = false;
    std::string words;
    std::vector<Control> parts;
    explicit Code(const Component& c) : reach(c.values.at("reach")), channel(int(c.values.at("channel"))), words(c.text) {}
    void start() override {
        std::vector<std::string> lines;
        std::istringstream all(words);
        for (std::string one; std::getline(all, one, '|');) {
            std::istringstream parts_(one);
            std::string line;
            for (std::string word; parts_ >> word;) {
                if (line.size() + word.size() > 52)
                    lines.push_back(std::exchange(line, ""));
                line += (line.empty() ? "" : " ") + word;
            }
            lines.push_back(line);
        }
        if (lines.empty())
            throw std::runtime_error("write what stands on it");
        const float high = 34, all_ = float(lines.size()) * high + 60;
        parts.push_back(part("Canvas", "", {{"order", 20}}));
        parts.push_back(part("Image", "", {{"anchor_y", .5f}, {"width", 700}, {"height", all_}, {"red", .93f}, {"green", .88f}, {"blue", .76f}, {"opacity", .97f}, {"corner", 6}}));
        for (size_t i = 0; i < lines.size(); i++)
            parts.push_back(part("Text", lines[i], {{"anchor_y", .5f}, {"y", (float(i) + .5f - float(lines.size()) / 2) * high}, {"width", 640}, {"height", high}, {"size", i ? 21.f : 28.f}, {"align", 1}, {"red", .16f}, {"green", .13f}, {"blue", .1f}}));
    }
    void update(float) override {
        if (!world->walker() || world->hidden().contains(self)) {
            open = false;
            return;
        }
        const float far = length(world->position(self) - world->middle());
        if (far > reach)
            return void(open = false);
        if (!world->use(Act::Use, open ? "Close" : "Read", far))
            return;
        if (open = !open; open)
            world->keep("read " + world->object(self).name, 1);
        if (!sent && channel)
            world->send(channel, sent = true);
    }
    std::vector<Control*> screen() override { return open ? pointers(parts) : std::vector<Control*>{}; }
    void inspect(Values& v) override { v("sent", sent); }
    void load(const std::vector<float>& v) override {
        if (v.at(0) > 0 && channel)
            world->send(channel, sent = true);
    }
};
Script script({.name = "NoteComponent",
               .help = "A letter, a book or a sign that the player reads with E. Text: the title | the first lines | more. It sets the kept number read and its name, such as read Letter, to 1",
               .fields = {{"reach", 2.5f, .1f, 100, false, "Meters"},
                          {"channel", 0, 0, 64, true, "On from the first reading. 0: none"}},
               .make = makeBehaviour<Code>,
               .text = true});
}
