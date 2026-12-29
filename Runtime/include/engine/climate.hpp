#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>
namespace engine {
// The kinds of weather of a place, from a .weather file. See Docs/Weather.md. The component Climate uses it.
struct WeatherPlan {
    // What a kind of weather sets. To add one: here, in weatherQuantities, and in what Climate does with it.
    enum Quantity : size_t { Clouds, Gloom, Rain, Wind, Gusts, Fog, Sea, Lightning, Colors, Warmth, Count };
    static constexpr size_t Height = Count, Hour = Count + 1; // Only for sounds: meters of the player over the sea, and the time of the Day, or 12 without one.
    struct Range {
        float low = 0, high = 0;
        bool operator==(const Range&) const = default;
    };
    struct State {
        std::string name;
        std::array<Range, Count> values;
        Range minutes{3, 8}, fade{40, 80};               // fade: seconds until it is there.
        std::vector<std::pair<size_t, float>> next; // Which can follow, and how likely next to the others.
    };
    struct Sound { // An object with a sound, as loud as a quantity makes it. More lines for one object multiply.
        std::string object;
        size_t quantity;
        std::vector<std::pair<float, float>> points; // The quantity and the volume, with lines between them.
        float at(float x) const;
    };
    std::vector<State> states; // The game begins with the first.
    std::vector<Sound> sounds;
    static WeatherPlan parse(const std::string& text); // Throws with the number of the line.
    static WeatherPlan load(const std::filesystem::path& file);
    size_t find(const std::string& name) const; // Throws when there is none.
};
struct WeatherQuantity {
    const char* name;
    float normal, low, high;
    bool late; // It comes after the others and goes before them, as rain from a cloud.
};
extern const std::array<WeatherQuantity, WeatherPlan::Count> weatherQuantities;
// Which weather it is now, and the way to the next. The same seed and steps give the same weather.
class WeatherCycle {
  public:
    using Values = std::array<float, WeatherPlan::Count>;

  private:
    const WeatherPlan* plan; // Must outlive it.
    uint32_t seed, turn = 0; // turn: how many states began.
    size_t now = 0;
    bool stays = false;
    float gone = 0, fade = 0, left = 0; // Seconds: since the state began, until it is there, and until the next one.
    Values from{}, to{};
    float chance(uint32_t which) const;
    void begin(size_t state, float seconds);

  public:
    explicit WeatherCycle(const WeatherPlan& plan, uint32_t seed);
    void step(float seconds);
    // Goes to this state and stays there. seconds: how long it takes, or below 0 for the time of the state.
    void hold(size_t state, float seconds = -1);
    void release(); // The next one comes by itself again, after the time of this one.
    Values values() const;
    size_t state() const { return now; }
    bool holds() const { return stays; }
    float arrived() const { return fade > 0 ? std::min(1.f, gone / fade) : 1; } // 1: the change is over.
    float remaining() const { return left; }
    std::vector<float> save() const;
    bool load(const std::vector<float>& saved); // False, without a change, when it is from another plan.
};
} // namespace engine
