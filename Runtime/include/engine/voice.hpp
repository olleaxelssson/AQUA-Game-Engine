#pragma once
// Menus that speak, for players who do not see them well. MenuReader finds the words, and Voice says them with the voice of Windows.
#include <functional>
#include <memory>
#include <string>
#include <vector>
namespace engine {
struct MenuWords { // What a menu shows now, in the language of the player.
    std::string page;                  // Another one: all is new. Empty: no menu.
    std::vector<std::string> texts;    // From the top down, with the title first.
    std::string name, kind, value;     // Of the chosen part. Without a name: none is chosen.
    int at = 0, of = 0;                // It is number at of the parts that can be chosen.
};
class MenuReader {
    MenuWords last;

  public:
    // What to say, because it is new. Empty: nothing. A text in which only the digits are others is not new: a clock would never stop.
    std::string next(const MenuWords& now, const std::string& between = "of"); // between: 2 of 5.
    void again() { last = {}; } // The next one says all of the page.
};
std::string withoutDigits(const std::string& text);
class Voice {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    // On a thread of its own, so that nothing waits for it. like: attributes of a voice, as "Name=Microsoft Zira Desktop". Empty: that of Windows.
    // Without one, the game goes on in silence.
    // shortcut: always one voice, choose by the language of the game when tables of words say which language a column is.
    explicit Voice(float volume = 1, const std::string& like = {});
    ~Voice();
    void say(const std::string& text, bool waits = false); // Stops what it says now. waits: after that.
    void stop() { say({}); }
    bool speaks() const;  // Also just after say, before the first sound.
    bool missing() const; // The computer has no voice.
};
bool readsScreen(); // A screen reader runs.
} // namespace engine
