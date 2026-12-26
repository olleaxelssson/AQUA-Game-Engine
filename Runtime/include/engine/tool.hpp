#pragma once
// Tools of your own for AQUA: each file in GameScripts/Tools adds a window. It is in the menu Tools > Own tools, in Find anything
// (Ctrl+K) and in the command `tool`. AQUA loads them again after each build, as scripts. Exported games do not have them.
#include "studio.hpp"
#include <functional>
#include <memory>
#include <set>
#include <source_location>
#include <string>
#include <vector>
namespace engine {
// What a tool draws its window with, and how it reaches the scene. Each part gives true when the user changed or pressed it.
class ToolWindow {
  public:
    virtual ~ToolWindow() = default;
    virtual void text(const std::string& words) = 0;
    virtual bool button(const std::string& label) = 0;
    virtual bool number(const std::string& label, float& value, float low, float high) = 0;
    virtual bool whole(const std::string& label, int& value, int low, int high) = 0;
    virtual bool toggle(const std::string& label, bool& on) = 0;
    virtual bool choice(const std::string& label, int& value, const std::vector<std::string>& names) = 0;
    virtual bool color(const std::string& label, Color& value) = 0;
    virtual bool words(const std::string& label, std::string& value) = 0;
    virtual bool object(const std::string& label, std::string& name) = 0; // The name of an object of the scene, or empty.

    virtual const Level& level() const = 0;
    virtual const std::set<int>& selection() const = 0; // Of level().objects.
    virtual void select(const std::set<int>& objects) = 0;
    virtual Camera& camera() = 0; // Of the editor.
    // The scene becomes this one, as one step of undo with the name of the tool. While the user holds one part, such as a number
    // that moves, all changes are one step. Throws when the scene is not valid, or while the game plays.
    virtual void change(Level next, const std::string& what) = 0;
    virtual void say(const std::string& message) = 0;
};
class Tool {
  public:
    virtual ~Tool() = default;
    virtual void draw(ToolWindow& window) = 0; // In each picture while its window is open. An exception stops this tool, not AQUA.
};
struct ToolType {
    std::string name, help;
    std::function<std::unique_ptr<Tool>()> make; // When its window opens.
    std::string file{};
};
const std::vector<ToolType>& toolTypes();
void forgetTools(); // Before their code goes.
const std::vector<std::string>& toolProblems();
template <class T> std::unique_ptr<Tool> makeTool() { return std::make_unique<T>(); }
struct ToolScript { // Registers a tool when AQUA loads the file: one global in each.
    explicit ToolScript(ToolType type, std::source_location where = std::source_location::current()) noexcept;
};
std::string toolTemplate(const std::string& name); // The text of a new file.
} // namespace engine
