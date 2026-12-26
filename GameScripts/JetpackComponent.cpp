#include <engine/component.hpp>
#include <engine/math.hpp>
using namespace engine;
namespace {
struct Code : Behaviour {
    float power, seconds, back, fuel, up = 0;
    bool on = false, was = true;
    explicit Code(const Component& c) : power(c.values.at("power")), seconds(c.values.at("seconds")), back(c.values.at("back")), fuel(seconds) {}
    void update(float dt) override {
        const bool down = world->held(Act::Jump), press = !std::exchange(was, down) && down;
        auto* walker = world->walker();
        if (!walker || world->riding() || world->plane() == Plane::Above) {
            on = false;
            return;
        }
        if (press && !walker->grounded() && fuel > 0)
            on = true, up = 0;
        if (!down || fuel <= 0)
            on = false;
        if (on) {
            fuel = std::max(0.f, fuel - dt), up = std::min(power, up + 25 * dt);
            world->launch(up * up / (2 * world->stride().gravity));
            world->rumble(0, .3f);
        } else if (walker->grounded())
            fuel = back > 0 ? std::min(seconds, fuel + seconds / back * dt) : seconds;
        world->keep("jet", std::round(fuel / seconds * 100));
    }
    std::vector<float> save() const override { return {fuel}; }
    void inspect(Values& v) override { v("fuel", fuel); }
    void load(const std::vector<float>& v) override { fuel = std::min(seconds, v.at(0)); }
};
Script script({"JetpackComponent",
               "Press the jump key again in the air and hold it: the player flies up. {jet} shows what is left, 0 to 100",
               {{"power", 7, .5f, 100, false, "Meters per second up"},
                {"seconds", 2, .1f, 600, false, "Until it is empty"},
                {"back", 2, 0, 600, false, "Seconds on the ground until it is full. 0: at once"}},
               ComponentType::Needs::Nothing,
               makeBehaviour<Code>});
}
