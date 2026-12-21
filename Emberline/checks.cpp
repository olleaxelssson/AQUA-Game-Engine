#include "world.h"
#include <iostream>
using namespace ember;
#define CHECK(x)                                                                                                       \
    if (!(x)) {                                                                                                        \
        std::cerr << "Failed line " << __LINE__ << ": " #x "\n";                                                       \
        return 1;                                                                                                      \
    }
int run(const std::filesystem::path& data) {
    // The whole section, from the opening shot to the last one.
    World w(data);
    Bot bot;
    std::set<int> states;
    std::set<std::string> heard, spoken;
    float time = 0, last = 0;
    State was = w.state;
    for (; w.phase != Phase::End && time < 300; time += tick) {
        w.step(bot.next(w));
        states.insert(int(w.state));
        heard.insert(w.signals.begin(), w.signals.end());
        if (w.spoken)
            spoken.insert(w.spoken->text);
        w.signals.clear();
        if (w.state != was || time - last > 10) {
            std::cout << int(time) << " s: state " << int(w.state) << " at " << w.feet.x << " " << w.feet.y << " " << w.feet.z << "\n";
            was = w.state, last = time;
        }
        CHECK(std::isfinite(w.feet.x + w.feet.y + w.feet.z))
    }
    std::cout << "Finished in " << time << " s, deaths " << w.deaths << ", lines " << spoken.size() << "\n";
    CHECK(w.phase == Phase::End && w.deaths == 0 && w.braziers == 7 && w.stranger && w.read && w.black > .99f)
    for (auto s : {State::Ground, State::Air, State::Hang, State::Leap, State::Mantle, State::Use})
        CHECK(states.contains(int(s)))
    for (auto s : {"title", "jump", "grab", "crack", "plank", "turn", "door", "finale", "rumble", "dark"})
        CHECK(heard.contains(s))
    // Skipping a cutscene still runs its events and leaves her where the scene does.
    World s(data);
    s.step({});
    s.skip();
    CHECK(s.phase == Phase::Play && s.title && length(s.feet - Vec3{0, 0, 1.5f}) < .01f && s.black < .01f)
    // Walking off the edge costs a life and returns to the start.
    for (int i = 0; i < 120 * 8 && !(s.deaths && s.state == State::Ground); i++)
        s.step({{1, 0, 0}});
    CHECK(s.deaths == 1 && s.state == State::Ground && length(s.feet - Vec3{0, 0, 1.5f}) < .7f)
    // Standing still on the breaking bridge is a mistake. Afterwards the bridge is whole again.
    World b(data);
    b.step({});
    b.skip();
    Bot other;
    for (int i = 0; i < 120 * 120 && b.collapse < .1f; i++)
        b.step(other.next(b));
    CHECK(b.collapse > 0)
    for (int i = 0; i < 120 * 12 && !(b.deaths && b.state == State::Ground); i++)
        b.step({});
    CHECK(b.deaths == 1 && b.collapse < 0 && b.feet.z > 38 && b.feet.y > 6.9f)
    // Then she can still finish.
    for (int i = 0; i < 120 * 200 && b.phase != Phase::End; i++)
        b.step(other.next(b));
    CHECK(b.phase == Phase::End && b.deaths == 1)
    // Letting go of a ledge drops her, and she does not grab the same one at once.
    World h(data);
    h.step({});
    h.skip();
    Bot climber;
    for (int i = 0; i < 120 * 60 && !(h.state == State::Hang && h.ledge == 1); i++)
        h.step(climber.next(h));
    h.step({{}, false, false, false, true});
    CHECK(h.state == State::Air)
    for (int i = 0; i < 120; i++)
        h.step({});
    CHECK(h.state == State::Ground && h.feet.y < .1f)
    std::cout << "Emberline story, movement, climbing, bridge and puzzle checks passed\n";
    return 0;
}
int main(int argc, char** argv) {
    try {
        return run(argc > 1 ? argv[1] : "Emberline/Data");
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\n";
        return 1;
    }
}
