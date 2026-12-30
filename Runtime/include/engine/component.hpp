#pragma once
// Gameplay on objects. A level stores each object's components: a type name and some numbers. A program registers the
// types it has, and Components runs them on a Physics scene.
#include "effect.hpp"
#include "navigation.hpp"
#include "sequence.hpp"
#include "studio.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <random>
#include <set>
#include <unordered_map>
namespace engine {
class Components;
class FlatPlayer; // flat.hpp
struct Course;    // course.hpp
enum class Act : uint8_t { Use, Attack, Jump, Dash, Reload, Aim, Crouch, Count }; // What the player does with a key, besides moving.
struct Rumble { // Of a controller, each 0 to 1. strong: the slow, heavy motor. weak: the fast, light one.
    float strong = 0, weak = 0;
};
struct Partner { // What another player does with a controller or with the keys, see SecondPlayer.
    float side = 0, ahead = 0, turn = 0, tilt = 0; // -1 to 1.
    bool run = false;
    std::array<bool, size_t(Act::Count)> acts{};
    std::optional<std::array<float, 2>> look{}; // Yaw and pitch, in place of turn and tilt: of a player at another computer.
};
using Partners = std::array<Partner, 3>; // The second player and up to the fourth.
constexpr size_t player = SIZE_MAX; // "other" in touch(), for the Character given to Components::step.
struct Pointer { // The mouse in the world: from the camera through the place in the picture.
    Vec3 from, way;
    bool held = false; // The left button.
};
Pointer pointAt(const Camera& camera, float x, float y, float aspect); // x and y: -1 to 1, to the right and up.
struct Pane { // Of the picture, in pixels.
    uint16_t x, y, w, h;
};
// Where each player is, the first one first. Of three, the first one has a half and the others a quarter each.
std::vector<Pane> divide(size_t players, bool down, uint16_t w, uint16_t h);
struct Value { // Of a script, for a person who looks at it while it plays.
    enum class Kind : uint8_t { Number, Whole, Switch, Place, Words, Color, Object } kind;
    std::string name;
    Vec3 now{};          // x of a Number, a Whole and a Switch. Of a Color, x is its red.
    std::string words{}; // Of Words and an Object. Only to read, if it is not a setting.
    bool setting = false; // A person chooses it in the level. The rest of them is for this one.
    float low = 0, high = 0;
    const char *help = "", *choices = nullptr; // As in ComponentType::Field.
    std::string text() const;                  // What it is now.
};
// The variables of a script, see Behaviour::inspect. Each call does one of these for one variable, and only this list has its name:
// shows it, changes it, gives it what the level has, or saves it.
class Values {
  public:
    std::vector<Value> all;
    const Value* change = nullptr;   // Goes into the one with this name.
    const Component* from = nullptr; // The settings take their values from here.
    // What the script works with.
    void operator()(const char* name, float& v) { one(name, Value::Kind::Number, v); }
    void operator()(const char* name, int& v) { one(name, Value::Kind::Whole, v); }
    void operator()(const char* name, size_t& v) { one(name, Value::Kind::Whole, v); }
    void operator()(const char* name, bool& v) { one(name, Value::Kind::Switch, v); }
    void operator()(const char* name, Vec3& v);
    void operator()(const char* name, const std::string& v); // Only to look at, and not saved.
    // Settings: fields of the component in the Inspector. The value that the variable has at first is the default. See scriptOf.
    void operator()(const char* name, float& v, float low, float high, const char* help) { setting(name, Value::Kind::Number, v, low, high, help); }
    void operator()(const char* name, int& v, int low, int high, const char* help, const char* choices = nullptr) { setting(name, Value::Kind::Whole, v, float(low), float(high), help, choices); }
    void operator()(const char* name, bool& v, const char* help) { setting(name, Value::Kind::Switch, v, 0, 1, help); }
    void operator()(const char* name, Color& v, const char* help);
    void operator()(const char* name, std::string& v, const char* help) { words(name, Value::Kind::Words, v, help); }
    void object(const char* name, std::string& v, const char* help) { words(name, Value::Kind::Object, v, help); } // The name of an object of the level.

  private:
    friend class Behaviour;
    std::vector<float>* write = nullptr; // Only this: the ones that are no settings.
    const float* read = nullptr;
    uint32_t sign = 2166136261; // Of their names.
    bool stored(const char* name, Value::Kind kind, float* v, size_t count);
    template <class T> void one(const char* name, Value::Kind kind, T& v) {
        const auto set = [&](float to) { v = std::is_same_v<T, bool> ? T(to != 0) : std::is_same_v<T, size_t> ? T(std::max(to, 0.f)) : T(to); };
        float now = float(v);
        if (stored(name, kind, &now, 1))
            return set(now);
        if (change && change->name == name)
            set(change->now.x);
        if (!from)
            all.push_back({kind, name, {float(v), 0, 0}});
    }
    template <class T> void setting(const char* name, Value::Kind kind, T& v, float low, float high, const char* help, const char* choices = nullptr) {
        if (write || read)
            return;
        const auto set = [&](float to) { v = T(std::is_same_v<T, float> ? std::clamp(to, low, high) : std::round(std::clamp(to, low, high))); };
        if (from)
            return set(from->values.at(name));
        if (change && change->name == name)
            set(change->now.x);
        all.push_back({kind, name, {float(v), 0, 0}, {}, true, low, high, help, choices});
    }
    void words(const char* name, Value::Kind kind, std::string& v, const char* help);
};
struct Stop { // Holds the time when a value passes a limit, see Components::watch.
    std::string value, object; // value: of one of its scripts, such as fuel or home.y. Else speed, x, y or z of the object.
    char how = '>';            // Or < or =.
    float limit = 0;
    std::string text() const;
    static Stop parse(const std::string& text); // speed of Ball > 10
};
class EffectPlayer;
// The code of one component on one object. Destroyed when play stops.
class Behaviour {
  public:
    virtual ~Behaviour() = default;
    virtual void start() {}          // Once, before the first step. Every object of the level is ready.
    virtual void update(float) {}    // Before each physics step, with its length in seconds.
    virtual void posed() {}          // After all updates of a step, when the bones of the characters have their new pose.
    virtual void touch(size_t, bool) {} // After a step: another body, or the player, came (true) or left (false).
    // Extra trigger on this object. Default to the usual touch behaviour for existing scripts.
    virtual void sensor(size_t /*slot*/, size_t other, bool begin) { touch(other, begin); }
    // Something was hurt with Components::hurt: any object, or player. Every component hears of every hit. amount below 0
    // heals. from: where the hit came from.
    virtual void hurt(size_t /*who*/, float /*amount*/, Vec3 /*from*/) {}
    virtual void blocked(float /*amount*/, Vec3 /*from*/) {} // Like hurt, but protect() kept it off the player.
    virtual void hear(Vec3 /*at*/, float /*reach*/) {}       // A noise that this object can hear, see Components::noise.
    virtual void made(size_t /*object*/) {}                  // What copy() asked for is there, and hidden. bring() shows it.
    // For a Region that goes away and comes back, and for a player who goes on later, see world.hpp. load gets the values of
    // save, after start. At first these are the variables of inspect. Override load to do more with them, such as to send a channel again.
    virtual std::vector<float> save() const;
    virtual void load(const std::vector<float>& saved);
    // The variables of the script, by name: v("fuel", fuel), v("home", home). A person can see and change them in AQUA while it plays,
    // and they stay in a saved game, a Region and Rewind, and when the scripts are built during play. It can come before start and
    // without a world. Settings too: v("height", height, 0, 100, "Meters"), with scriptOf.
    virtual void inspect(Values&) {}
    virtual const Particles* particles() { return nullptr; } // To draw now.
    virtual EffectPlayer* effect() { return nullptr; }       // The same with its lights and sounds. update() steps it.
    virtual const std::vector<LitVertex>* mesh() { return nullptr; } // To draw now in place of the model, in the world.
    virtual std::optional<float> water(Vec3) const { return {}; }    // How high its water is at a place.
    virtual std::shared_ptr<class Voxels> voxels() { return nullptr; } // Its ground, see Components::dig.
    virtual struct Control* control() { return nullptr; }    // Of a screen, see interface.hpp.
    virtual std::vector<struct Control*> screen() { return {}; } // Of its own, without objects: a Canvas and then its parts, all loose.
    // An exception from any of these is logged and stops this component only.

  protected:
    Components* world = nullptr; // Set before start().
    size_t self = 0;             // The object's index in the level.
    size_t slot = 0;             // Its place in the object's components.
    // Short words for what many scripts do.
    void sound() const;                        // Plays the sound of this object, if it has one.
    float away() const;                        // Meters to the player. Very far without one.
    static float any(float low, float high);   // By chance, from low to high.
    friend class Components;
};
// The particles of one Particles component, which has a value for every field. AQUA also uses it to show them while nothing plays.
class Emitter {
    struct One {
        Vec3 position, velocity;
        float age, life, size, angle, turn;
        Vec3 wall{}, normal{}; // What is in its way. A normal of zero: nothing.
        float look = 0;        // Seconds until it looks again.
        std::vector<Vec3> been{}; // For the trail: where it was, the newest first.
        float since = 0;          // Seconds since the first of them.
        float cell = 0;           // By chance, 0 to 1.
    };
    std::vector<One> all;
    std::minstd_rand random;
    float rate, life, speed, cone, radius, gravity, drag, size, grow, vary, turn, opacity, endOpacity, seconds, bounce, trail, swirl, curl, curlSize, pull, pullReach, pullFade, pullLine, owed = 0, clock = 0;
    Vec3 wind;
    Color from{1, 1, 1}, to{1, 1, 1};
    int burst;
    size_t most;
    bool loop, was = false;
    Particles shown;
    std::optional<Effect::Part> part; // Of an effect: its curves, and where they begin.
    std::shared_ptr<const std::vector<Vec3>> surface; // Three corners for each triangle, for Start::Model.
    std::vector<float> areas; // Rising sums.
    Vec3 grown{1, 1, 1};      // The scale of the object, for its own surface.
    using Axes = std::array<Vec3, 3>;
    void bear(Vec3 at, const Axes& axes, Vec3 along);

  public:
    struct Event { // Of one particle.
        Effect::Born what; // Birth, Hit or End.
        Vec3 at, velocity, normal;
    };
    std::vector<Event> events; // Of the last step, for a part of an effect.
    float time = 0; // Since it went on.
    explicit Emitter(const Component& c, unsigned seed = 0);
    Emitter(const Effect::Part& part, unsigned seed, float size, std::shared_ptr<const std::vector<Vec3>> surface);
    // The point and the direction of the surface that a ray hits.
    using Wall = std::function<std::optional<std::pair<Vec3, Vec3>>(Vec3 from, Vec3 way, float far)>;
    void step(float seconds, const Matrix& pose, bool on = true, const Wall& wall = nullptr); // Off: no new ones. The others live on.
    const Particles& particles();
    void resume(float at) { was = true, time = at; } // Without the burst of the start.
    void follow(const Emitter& parent, float seconds, const Matrix& pose); // After the steps of both: what the particles of the other one make.
    void again() { time = 0; } // The next round of an effect.
    friend class EffectPlayer;
};
// An effect that plays. Step it with the same lengths and it does the same.
class EffectPlayer {
    std::shared_ptr<const Effect> effect;
    std::vector<Emitter> emitters; // Of each part.
    float time = 0, size;
    unsigned rounds = 0;
    bool was = false;

  public:
    // own: the model of the object that has it. size: times all lengths.
    explicit EffectPlayer(std::shared_ptr<const Effect> effect, unsigned seed = 0, float size = 1, const std::string& own = {});
    void step(float seconds, const Matrix& pose, bool on = true, const Emitter::Wall& wall = nullptr); // Off: it makes no more. On again: it starts anew.
    void particles(std::vector<Particles>& out); // Adds those to draw.
    void lights(std::vector<Light>& out) const;
    struct Noise {
        std::string file; // Or "@Explosion", see loadSound.
        Vec3 at;
        float volume, pitch, reach;
    };
    std::vector<Noise> noises; // That begin in the last step.
    size_t count(size_t part) const { return emitters.at(part).all.size(); }
    float seconds() const { return time; } // In this round.
    void resume(float at); // As if it plays since then, but without what flies.
    bool done() const;     // Nothing flies, and nothing more comes.
};
struct ComponentType {
    struct Field {
        std::string name;
        float value, low, high; // The default and the limits.
        bool whole = false;     // Whole numbers only. A whole field from 0 to 1 is a switch.
        std::string help;
        const char* choices = nullptr; // Names for 0, 1 and so on, each with a \0 behind it.
        // Color: read it with colorOf. Object: the name of one in the level, or empty, in Component::words. Words: any text, also there.
        enum class Kind : uint8_t { Number, Color, Object, Words };
        Kind kind = Kind::Number;
        std::string words{}; // The default of the last two.
        static Field color(std::string name, uint32_t rgb, std::string help) { return {std::move(name), float(rgb), 0, 0xffffff, true, std::move(help), nullptr, Kind::Color}; }
        static Field object(std::string name, std::string help) { return {std::move(name), 0, 0, 0, false, std::move(help), nullptr, Kind::Object}; }
        static Field text(std::string name, std::string words, std::string help) { return {std::move(name), 0, 0, 0, false, std::move(help), nullptr, Kind::Words, std::move(words)}; }
    };
    // Still: the object is not Dynamic. Solid: it has a body or is a trigger. Joined: it has a joint.
    enum class Needs : uint8_t { Nothing, Still, Solid, Joined };
    std::string name, help; // The name has letters, digits and underscores.
    std::vector<Field> fields;
    Needs needs = Needs::Nothing;
    std::function<std::unique_ptr<Behaviour>(const Component&)> make; // Gets a value or words for every field.
    std::string file; // The type of Component::file, such as ".level". Empty: it uses no file.
    bool text = false; // It uses Component::text.
    bool player = false; // Its object is the player of a 3D level: it has no body and no parent, and the game begins where it is.
    bool walks = false;  // Its object walks away, so a Navigation has floor where it stands at the start.
    bool names = false;  // Component::text has names of objects: one, or more with commas, lines or = between them. See followName.
};
// Spin, Move, Switch, Press, Rumble, Push, Vanish, Animate, Walk, Clip, StateGraph, Shape, Avatar, Cutscene, Exit, Remember, Region, Day, Weather, Lamp, Motor, Spring, Break, Animator, Particles, Ragdoll and those of interface.hpp and navigation.hpp, then the program's own. Call registerComponent before play, on the main thread.
const std::vector<ComponentType>& componentTypes();
inline Color colorOf(const Component& c, const std::string& field) { return Color(unsigned(c.values.at(field))); }
inline float rgbOf(Vec3 color) { // Of a Field with a color. Each 0 to 1.
    return float(uint32_t(std::lround(color.x * 255)) << 16 | uint32_t(std::lround(color.y * 255)) << 8 | uint32_t(std::lround(color.z * 255)));
}
// All sounds of an object: 0 is Object::sound, and 1 more than its place in the components for a ExtraSound. Only those with a file.
std::vector<std::pair<size_t, SoundSource>> soundsOf(const Object& object);
// Its own choice. Else Voices for an object with Speech, Music for what repeats and is as loud everywhere, Surroundings for the rest that repeats, and Effects.
SoundBus busOf(const Object& object, const SoundSource& sound);
void registerComponent(ComponentType type);
void keepComponents(size_t count); // Forgets the types after the first ones, and scriptProblems. For a program that loads its scripts again.
const ComponentType* findComponent(const std::string& name); // Null when this program does not have it.
template <class T> std::unique_ptr<Behaviour> makeBehaviour(const Component& c) { return std::make_unique<T>(c); }
std::vector<ComponentType::Field> settingsOf(Behaviour& code); // From its inspect.
// A type whose fields are the settings that T::inspect names. T needs no constructor.
template <class T> ComponentType scriptOf(std::string name, std::string help, ComponentType::Needs needs = ComponentType::Needs::Nothing) {
    T first;
    return {.name = std::move(name), .help = std::move(help), .fields = settingsOf(first), .needs = needs, .make = [](const Component& c) -> std::unique_ptr<Behaviour> {
        auto code = std::make_unique<T>();
        Values v;
        v.from = &c;
        static_cast<Behaviour&>(*code).inspect(v);
        return code;
    }};
}
// Registers a type when the program starts: one global in each file of GameScripts. A fault does not stop the program;
// scriptProblems has the reason.
struct Script {
    explicit Script(ComponentType type) noexcept;
};
// What a Cord draws between two places. length: more than the distance makes it hang down.
Particles cord(const Component& c, Vec3 from, Vec3 to, float length);
const std::vector<std::string>& scriptProblems();
// The text of a new script file with a type of this name.
std::string scriptTemplate(const std::string& name);
// Why the component cannot run on the object. Empty when it can.
std::string componentProblem(const Object& object, const Component& component);
bool isPlayer(const Object& object); // It has a component with ComponentType::player.
// The lights of the Lamp components, where their objects are. For Lighting::lamps, while nothing plays. hidden: from Components.
std::vector<Light> lamps(const Level& level, std::span<const Matrix> poses, const std::set<size_t>& hidden = {});
// Places the things of the Scatter component of this object, as its children. Those that it placed before go. Returns how many. Throws, with the level as
// it was, when something is wrong.
// Its number changes when some of those are before it.
size_t scatter(Level& level, int& object);
// The time and the weather when play begins, from the Day and Weather components. For setAir, while nothing plays.
Air startAir(const Level& level);

// "coins 5, wood 2 = sword 1": what something costs, and what it gives. The numbers are those of Components::keep.
struct Deal {
    using List = std::vector<std::pair<std::string, float>>;
    List costs, gives;
    static Deal read(const std::string& text); // Throws without a =.
    static List list(const std::string& text); // Of one side. Without a number: 1.
    static std::string say(const List& list);
    List missing(const Components& world) const;
    void make(Components& world) const;
};
// Words between commas, or another sign, without the spaces around them.
std::vector<std::string> splitNames(const std::string& text, char by = ',');
void addLine(Particles& to, Vec3 from, Vec3 end, Color color, float size, float opacity = .6f); // Of dots.
// Lets an object without a dynamic body walk: on the floor, and around walls when the level has Navigation.
class Legs {
    Route route;
    Vec3 goal;
    size_t next = 1;
    float lift = 0, plan = 0; // lift: from the floor to its place.

  public:
    void start(const Components& world, size_t self);
    bool go(Components& world, size_t self, Vec3 to, float speed, float dt); // False when it is there, or cannot go on.
    void rest(Components& world, size_t self);                              // Stays there.
    float above() const { return lift; } // From the floor to its place.
    Leap can;                            // Of the component Leaps.
};

// The clips that an object plays. A later layer covers the ones before it as its weight goes to 1.
struct Motion {
    struct Also {
        std::string clip;
        float part; // 1: it covers the clip and those before it.
    };
    struct Layer {
        std::string clip;
        float speed = 1, fade = 0; // fade: seconds until the layer covers the others.
        bool loop = true;
        float time = 0, weight = 1;
        std::vector<Also> also; // Always at the same part of their round as the clip. time and speed are for the clip.
    };
    std::vector<Layer> layers;
    struct Part { // Over the layers, for this bone and those below it.
        std::string bone;
        Layer layer;
        bool wanted = true; // Else it goes away.
    };
    std::vector<Part> parts;
    std::vector<Matrix> nodes; // Not empty: a ragdoll holds the bones here, see Rig::solve.
    float held = 1;            // How much of that shows: at 0 the clips move the bones.
    struct Shape {
        float value, weight; // weight 1: this value. 0: that of the clips.
    };
    std::map<std::string, Shape> shapes; // By name, over the clips.
    // Over the clips, seen from the mesh. FootPlant and HeadLook make them new in each step.
    struct Plant { // A leg reaches for the ground.
        size_t foot;
        float rise;  // Of the ground below it, over that of the character.
        Vec3 normal; // Of the ground.
    };
    std::vector<Plant> plants;
    struct Reach { // An arm goes there.
        size_t hand;
        Vec3 to;
        float part; // 0: as the clip has it.
    };
    std::vector<Reach> reaches;
    struct Turn {
        size_t node;
        Quat by;
    };
    std::vector<Turn> turns;
    std::optional<size_t> pinned; // This bone does not go along the ground, because RootMotion moves the object in its place.
    bool moves() const { return !layers.empty() || !parts.empty() || !nodes.empty() || !plants.empty() || !turns.empty() || !reaches.empty(); } // Else a motion above it can move the bones.
    void step(float seconds);
};

// How the view of a 2D level lies, from a Camera2D.
struct FlatView {
    Vec3 at;
    float size = 12, left = 0, right = 0, bottom = 0, top = 0;
    Color back{.42f, .68f, .92f};
    float light = 1; // Of the pictures and of what is behind them.
    void paint(Camera& camera) const; // Gives it both.
    Vec3 centre(float aspect) const; // Inside the edges.
};

// Something that a step did, for Recorder.
struct Happening {
    enum Kind : uint8_t { Channel, Kept, Shown, Clip, Touch, Sound };
    Kind kind;
    size_t object, other; // As Recorder::Event, and value and text too.
    float value = 0;
    std::string text{};
};
class Components {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    // Physics owns the live level and must outlive Components. Invalid components are logged and skipped.
    // kept: from the level before, see keep(). memory: goes on where memory() was; first give the bodies their poses.
    struct Memory;
    explicit Components(Physics& physics, std::map<std::string, float> kept = {}, const Memory* memory = nullptr);
    // Compatibility for callers that also pass the authored level.
    Components(const Level& level, Physics& physics, std::map<std::string, float> kept = {}, const Memory* memory = nullptr);
    ~Components();
    void step(float seconds, const Character* walker = nullptr); // update, Physics::step, touch.
    // Sets the sun, sky, fog and lights of the level to this moment, for Lighting::sky and render. Lights with a channel that
    // is off get no intensity. Give the result to Lighting::air. No value, and no change, when the scene has none of this.
    std::optional<Air> light(Level& level) const;
    // Parts of a level that come and go, see Regions and Physics::add.
    struct Memory {
        std::map<size_t, Transform> moved; // By the place in the list of objects.
        std::set<size_t> hidden;
        std::vector<std::vector<float>> saved; // Of each component.
        std::map<int, int> sent;               // Channels that it left on.
        std::map<size_t, Motion::Layer> clips; // That animate() plays.
        std::set<size_t> fresh;                // Objects that were not there then: they begin as the level has them.
    };
    void add(const std::vector<size_t>& objects, const Level& level, const Memory* memory = nullptr);
    // Detach bodies, deliver contact ends, save scripts, then empty the slots. Channels stay on until reload.
    Memory remove(const std::vector<size_t>& objects);
    Memory memory(const std::vector<size_t>& objects);  // The same, but the objects stay.
    void hold(const Memory& memory);                    // Turns its channels on until add gets it.
    // How all was before the step that differs, for Rewind. What a component gives to save(), the objects that they move, what is
    // hidden and the kept numbers. remember() gives what changed since the last call, and undo() goes back over that.
    // What discard() takes stays, hidden and still, so that undo() can bring it back. forget() lets it go: give it each change
    // that is too old for undo(). A copy that was made since is hidden again, and stays for the one that made it.
    struct Change {
        size_t born = 0; // Objects and components that came after this are of a later time.
        std::vector<size_t> gone;
        std::vector<std::pair<size_t, std::vector<float>>> parts; // By Data::Part::born.
        std::vector<std::pair<size_t, Transform>> moved;
        std::vector<std::pair<size_t, bool>> hidden;
        std::vector<std::pair<std::string, std::optional<float>>> kept;
    };
    Change remember();
    void undo(const Change& change, int channel = 0); // Not for objects that keep this channel on.
    void forget(const Change& change);
    bool lived(size_t object, const Change& change) const; // It is still the same object as then.
    bool leaving(size_t object) const;                     // Only undo() can bring it back.
    bool sends(size_t object, int channel) const;
    std::vector<Physics::Contact> contacts(); // Instead of Physics::contacts(), which step() empties.
    size_t running() const;
    std::vector<Value> values(size_t object, size_t slot); // What the script in this place of the object's list shows.
    void change(size_t object, size_t slot, const Value& value);
    // For scripts that are built again during play: what each one has now, by name, and back into those that still have the name. Of
    // the settings only those that are not as in the level.
    struct Live {
        std::string object, type;
        std::vector<Value> values;
    };
    std::map<std::pair<size_t, size_t>, Live> live(); // By object and slot.
    void recall(const std::map<std::pair<size_t, size_t>, Live>& live);
    // What the components cost. on: from the next step. costs(): of the steps since the last call, the most first.
    struct Cost {
        std::string type;
        size_t count = 0;         // Components.
        float mean = 0, worst = 0; // Milliseconds of all of them in one step.
    };
    void measure(bool on);
    std::vector<Cost> costs();
    // stopped() tells why, once, after the step in which a limit is passed. faults: also when a script throws. It throws when
    // no object has the name.
    void watch(std::vector<Stop> stops, bool faults);
    std::string stopped();
    // Objects that show(false) hid, with their descendants. Give the renderer a level with these invisible.
    const std::set<size_t>& hidden() const;

    // Sounds that began since the last call, for Sounds::update. Volume 0 ends a loop.
    struct Heard {
        size_t object;
        float volume;
        bool keep = false; // Only the volume changes. The sound does not begin again.
        float from = 0;    // Seconds of its beginning that are left out.
        float pitch = 1;   // 0, with keep: as it was.
        size_t slot = 0;   // See soundsOf.
        std::string file{}; // Of an effect, without an object: it sounds once, at this place.
        Vec3 at{};
        float reach = 0;
    };
    std::vector<Heard> sounds();
    std::vector<Particles> particles() const; // Of the objects that show, for Lighting::particles.
    std::map<size_t, std::shared_ptr<const class Voxels>> voxels() const; // For Lighting::voxels.
    std::map<size_t, std::vector<LitVertex>> meshes() const; // Of the objects that show, for Lighting::meshes.
    std::vector<Sprites> pictures(std::span<const Matrix> poses, const Camera& camera, float aspect) const; // For Lighting::sprites.
    std::vector<std::array<float, 4>> pushing(Vec3 eye) const; // The player and what moves near the eye, for Lighting::push.
    std::vector<Light> lamps(std::span<const Matrix> poses) const; // Those that are on, for Lighting::lamps.
    std::vector<std::pair<size_t, Control*>> controls() const; // Of the objects that show, for Interface. Loose ones have numbers after the last object.
    // Colors over those of the level, for Animations::shown. They also count for the objects below.
    struct Tint {
        Color color{0, 0, 0};
        float part = 0; // 1: only this color. 0: that of the object.
        float glow = 0; // How much it shines in this color.
        std::array<std::optional<float>, 4> dials{}; // Set by dial().
        bool paints = true; // Else only the others.
        float open = 0;      // Set by open().
        Level::Hole hole{};  // Set by hole().
    };
    const std::map<size_t, Tint>& tints() const;
    const std::map<size_t, Motion>& motions() const; // By object, for Animations::shown.
    // Where to look from: the cutscene that plays, an object with a Camera, behind the object with an Avatar, or the eyes of the walker. fov is not for
    // cutscenes and Cameras. Nothing without any of them.
    // A 2D level always has one. aspect is for that: the width of the picture through its height.
    std::optional<Camera> eye() const; // The Camera component that has the view.
    std::optional<size_t> lens() const; // Its object.
    std::optional<Camera> view(const Character* walker, float yaw, float pitch, float fov, float aspect = 16 / 9.f) const;
    // The cutscene that plays, until the next step or remove(). Draw its line and black, see host/film.hpp, and let the player stand still.
    const std::optional<Sequence::Frame>& film() const;
    // The players besides the first: objects with the component SecondPlayer, which gives this in each step.
    struct Second {
        size_t number; // 0: the second player, and up to 2.
        size_t object;
        const Character* body; // Only during a step.
        Vec3 middle;
        Camera eye;
        float yaw, distance; // Where it looks, and how far behind it the eye is at most.
        int split; // The picture is divided: 0 side by side, 1 one above the other, 2 not at all.
        Vec3 neck{}; // What the eye turns around.
    };
    const std::vector<Second>& others() const; // By number.
    void other(const Second& who);
    std::vector<Vec3> players() const; // The middles of all of them, the first player too, after the last step.
    void apart(bool on);                // The players are at different computers: no divided picture.
    Camera eyeOf(const Second& who, float yaw, float pitch) const; // The same eye when it looks another way.
    bool splits() const;                // Each player has a picture now: not in a cutscene, in a 2D level or for a Camera.
    void partners(const Partners& input); // For the program that reads the keys, before each step.
    const Partner& partner(size_t number) const;
    struct Moved { // What sendBack, place and launch asked for one of the others, because that one touched something.
        bool back = false;
        std::optional<Vec3> place;
        std::optional<float> launch;
    };
    Moved moved(size_t number); // Since the last call.
    // The pictures that objects with a Monitor show now, for Lighting::monitor. from: where the player looks.
    struct Screen {
        std::string image;
        Camera camera;
        uint16_t width, height;
    };
    std::vector<Screen> screens(const Camera& from, float aspect) const;
    void skip(); // The cutscene goes to its end in the next step.
    // The level to go to, after a step. Load it, make its Physics, and give kept() to its Components.
    struct Exit {
        std::string level; // A file.
        int start;         // For playerStart.
        bool stay;         // This level is the same when the player comes back.
        int game = 0;      // Not 0: play this saved game, or begin it in the level when it is empty. For the title screen.
    };
    const std::optional<Exit>& leaving() const;
    // What a Button or a rule asks of the game: this level anew, all anew, or the end. Player and AQUA do it after the step.
    enum class Ask : uint8_t { None, Again, New, Quit };
    void ask(Ask what);
    Ask asked() const;
    const std::map<std::string, float>& kept() const;
    std::set<int> channels() const; // Those that are on.
    void tell(std::vector<Happening>* to); // It adds to this from now on, and must not outlive it. Null: no more.

    // For behaviours.
    const Level& level() const;
    const Object& object(size_t index) const; // The transform is local, and is the start pose for a Dynamic object.
    Vec3 position(size_t object) const; // In the world, also for an object with a parent and for a Dynamic one.
    Matrix pose(size_t object) const;   // The same, with its turn and scale.
    bool inside(size_t object, Vec3 at) const; // In its box, which is 1 m wide before its size, as @box.
    std::optional<float> water(Vec3 at) const; // How high the surface of a Water is there, with its waves. No value: there is none.
    // The ground of all Voxels in a ball: it goes, or comes as one of the materials 0 to 3. radius 0: one cell. What comes leaves the
    // players and the things that fall free. Returns the cubic meters of each material.
    std::array<float, 4> dig(Vec3 at, float radius);
    std::array<float, 4> fill(Vec3 at, float radius, int material = 0);
    struct Cell {
        size_t object;
        Vec3 middle, beside; // Of the cell that the ray hits, and of the free one before it.
        Vec3 point, normal;
        float size;
        int material;
    };
    std::optional<Cell> cell(Vec3 from, Vec3 direction, float length) const; // Nothing when something else is in the way.
    size_t size() const; // Objects in the scene.
    std::vector<size_t> find(const std::string& name) const; // Every object with this name.
    std::optional<Matrix> placeOf(const std::string& name) const; // Of the first one with it. "Player": the feet, turned to where it looks.
    Physics& physics();
    const std::shared_ptr<class Navigation>& navigation() const; // See navigation.hpp.
    const std::shared_ptr<struct Minds>& minds() const; // What the characters know, see brain.hpp.
    void move(size_t object, Vec3 position, Vec3 rotation); // Not for Dynamic. Carries bodies that stand on it.
    void resize(size_t object, Vec3 scale); // Not for Dynamic. Its body grows with it, but not its extra triggers.
    void show(size_t object, bool on); // Also takes its body out of the world.
    float voice(size_t object) const; // How loud its sounds are at this moment, 0 to 1. From Sounds::update.
    void voice(size_t object, float loud);
    void loudness(size_t object, float volume, float pitch = 0); // Of a sound that plays. pitch: see play. 0 leaves it.
    void playMore(size_t object, size_t slot, float volume); // One of soundsOf(). Volume 0 ends it.
    void play(size_t object, float volume = 1, float from = 0, float pitch = 1); // Starts the object's SoundSource, whatever its Start is. from: seconds, see Heard. pitch: .1 to 4, 2 is an octave higher.
    // Clips of an imported character: the object, or one below it, has the mesh. Blends from what plays now. Calling it
    // again with the clip that plays only sets the speed.
    // also: clips to mix with it, for example a run over a walk.
    void animate(size_t object, const std::string& clip, float fade = .25f, float speed = 1, bool loop = true, const std::vector<Motion::Also>& also = {});
    // In this step only, over what animate() wants. The last call wins. When the calls stop, the clip of animate() comes back.
    // bone: only this one and those below it, and only where the clip has keys. It also goes over a clip for the whole body.
    void cover(size_t object, const std::string& clip, float fade = .25f, float speed = 1, bool loop = true, const std::string& bone = {});
    std::vector<std::string> clips(size_t object) const;
    std::vector<std::string> bones(size_t object) const;
    // In this step only: a shape of the face or body, such as smile, over the clips. weight: 0 is what the clips want, 1 is value.
    void shape(size_t object, const std::string& name, float value, float weight = 1);
    float clipLength(size_t object, const std::string& clip) const; // In seconds.
    Motion& limbs(size_t object); // To set plants, turns and pinned.
    float impact() const;         // During touch(): how fast the two came together, in meters per second. 0 for the player.
    // Bones in the rig's scene, in place of its clips. Empty: the clips again. part: 1 only these, and less goes over to the clips.
    void hold(size_t object, std::vector<Matrix> nodes, float part = 1);
    void film(std::optional<Sequence::Frame> frame, std::set<size_t> actors = {});
    bool acts(size_t object) const; // In the cutscene that plays: nothing else should move or animate it.
    bool skipped() const;
    void set(size_t object, const std::string& type, const std::string& field, float value, size_t slot = SIZE_MAX); // Of its first component of this type, or of the one at `slot`. For the pictures.
    Plane plane() const;
    // For an object that walks: `want`, in meters per second along the ground, changed so that it goes around others that call this.
    // open: if it can go that way. Nothing: it has to wait, because others with the same goal stand in front of it.
    std::optional<Vec3> steer(size_t object, Vec3 want, Vec3 goal, const std::function<bool(Vec3 way)>& open);
    Vec3 ground(Vec3 way) const; // The part of a way that a walker can go: level in 3D, to the sides in 2D from the side, and all of x and y from above.
    void look(const FlatView& view);
    const FlatView& look() const;
    void follow(size_t object, float distance, float height, bool looks = false); // The player is this object, seen from behind. looks: it turns only to where the player looks.
    bool looks(size_t object) const;
    float nearest(Vec3 at) const;                             // Meters to the nearest player. Very far without one.
    const Character* walker() const;                          // During update, the player. Null when nobody walks.
    const Character* walkerOf(size_t object) const;           // During update, when the player is this object. Else null.
    // Ends this level. When the player comes back, it starts anew, or with stay it is as the player left it.
    void leave(const std::string& level, int start = 0, bool stay = false, int game = 0);
    void sendBack();             // The player goes to the start, or to the last checkpoint.
    void checkpoint(Vec3 feet);
    void place(Vec3 feet);     // The player goes there.
    void launch(float height); // Throws the player up to that height, in meters.
    void stride(const Stride& how); // How the player of a 3D level moves, until this level ends.
    Stride stride() const;          // For the program that has the Character, for walk(). With what boost() did.
    void boost(const Stride& times); // In this step only: the player of a 3D level moves this many times faster, higher and so on.
    void carry(Vec3 velocity);      // In this step only: moves the player along, like a conveyor.
    // Hits an object, or player. The components hear it in this step: hurt(). A Health takes it off.
    void hurt(size_t object, float amount, Vec3 from);
    void protect(); // In this step only: nothing hurts the player.
    // In this step only: the player sits in this object, seat meters from its middle in its own directions, and passes through
    // it. The camera is `distance` behind the seat, or as always with 0. riding: the object of the last step, or none.
    void ride(size_t object, Vec3 seat, float distance);
    std::optional<size_t> riding() const;
    Course* course();             // The rules of the time trial, when this level is one. The player rides its ball.
    const Course* course() const;
    Vec3 stick() const; // The keys to walk, seen from the player: x to the right and z ahead, each -1 to 1.
    void crouch(float height); // In this step only: the player of a 3D level is this high, in meters. Under a roof it stays low.
    // Enemies see the player only at this part of their distance, 0 to 1. concealed: of the last step.
    void conceal(float part);
    float concealed() const;
    // Plays an effect once, or a round of one that goes on and on. name: a file without its .effect, that some Effect component of the
    // level has, or one that comes with the engine: Boom, Fire, Smoke, Sparks, Magic, Splash.
    // A script gets it from the next step on.
    void effect(const std::string& name, Vec3 at, Vec3 up = {0, 1, 0}, float size = 1);
    void blast(const EffectPlayer::Noise& noise); // A sound at a place, without an object.
    void noise(Vec3 at, float reach); // The components of the objects within reach hear it in this step.
    // In the next step, the components of an object live this many times faster. 0: they stop. Not the one that calls.
    void pace(size_t object, float times);
    void slow(float times); // In this step only: the whole game runs this many times slower or faster.
    float slowed() const;   // Of the last step, by all together. For the program that has the clock, and to count real seconds.
    void mood(float exposure, float fog); // In this step only: times the brightness of the picture, and more fog per meter.
    void tone(float color, float contrast, float warmth, float corners); // The same: times how strong the colors and the contrast are, more warmth and darker corners.
    PostSettings mood(PostSettings look) const; // For the program that draws.
    // What shows and is within reach of a place, the nearest first, with the distance to its box. Without triggers.
    std::vector<std::pair<size_t, float>> around(Vec3 at, float reach) const;
    // Shows a hidden object at a place. Not for one with a parent. speed: for a dynamic one.
    void bring(size_t object, Vec3 at, Vec3 speed = {});
    // Asks for one more of an object without a parent, with all below it, as the level has it. Regions makes it between two
    // steps, and made() gets its number. It stays until the level ends, so hide it and bring it again. Only for behaviours.
    void copy(size_t object);
    struct Wish {
        size_t object, part; // part: the component that asked.
    };
    std::vector<Wish> wishes(); // For Regions: since the last call.
    bool wishing() const;
    // Hides the object. A copy also goes for good between two steps, with all below it. Do not use its number after that:
    // another object can get it.
    void discard(size_t object);
    std::set<size_t> discarded(); // For Regions: since the last call.
    void made(const Wish& wish, size_t object);
    // In this step only, in the picture: a color, words, and a bar with a part of 0 to 1 filled.
    void tint(size_t object, const Tint& how);
    // In this step only, for the view of the player: leaves out a part of the pixels of the object and of all in it, 1: all. Or cuts
    // a hole into what is between the camera and the player, and higher than the feet. radius: meters. The shadow and the body
    // stay, and seen() goes through.
    void open(size_t object, float part);
    void hole(size_t object, float radius);
    void dial(size_t object, int number, float value); // The same for a number of its own surface (Material::graph), 1 to 4.
    void label(Vec3 at, const std::string& words, Color color = {1, 1, 1}, float size = 22);
    void bar(Vec3 at, float part, Color color);
    // Turns where the player looks, in radians: the kick of a weapon, or help to aim. zoom: in this step only, 2 is twice as near.
    void turn(float yaw, float pitch);
    void zoom(float times);
    std::array<float, 2> turned(); // For the program that has the camera, after each step.
    void shaking(float part);       // For the player: 0 stops all shaking of the camera, 1 leaves it.
    void shake(float meters);       // In this step only: the camera shakes. The strongest call wins.
    // Where the player wants to go and looks. For the program that reads the keys, before each step, with press().
    void steer(Vec3 way, Vec3 look);
    // For a game where you click on things. cursor(): in this step only, the mouse pointer shows and does not turn the view.
    void cursor();
    bool cursorShows() const;                              // Of the last step, for the program that has the mouse.
    void point(const std::optional<Pointer>& pointer);     // For that program, before each step.
    const std::optional<Pointer>& pointer() const;         // Nothing while the pointer does not show or is for a menu.
    void go(Vec3 way);  // The player walks this way in the next step, unless a key says another one. Length 1: at full speed.
    Vec3 going() const; // What go() asked in the last step. See led().
    void tap(Act act);         // The player presses this key in the next step.
    uint16_t tapping() const;  // The same for tap(), a bit for each Act.
    // The first thing that the player sees along a ray: walls that nobody sees do not count, but such floors do.
    std::optional<Physics::Hit> seen(Vec3 from, Vec3 way) const;
    void pick(size_t object, float distance); // In this step only: the pointer is on this object, so far from the eye. The nearest one counts.
    std::optional<size_t> picked() const;     // Of the last step.
    Vec3 way() const; // In meters per second. Zero when no key is down.
    Vec3 aim() const; // Length 1. In 2D, where the player went last.
    Vec3 middle() const;            // Of the player. Only when there is a walker().
    // For the program that has the Character, after each step: does what sendBack, checkpoint, place and launch asked.
    // home: the start, which a checkpoint changes. flat: in a 2D level.
    void settle(Character& body, Vec3& velocity, Vec3& home, FlatPlayer* flat = nullptr);
    // What settle() uses.
    const std::optional<Vec3>& checkpoint() const;
    bool sentBack();
    void press(Act act, bool held, std::string key = {}); // Before each step, for the program that reads the keys. key: its name, for hints.
    bool held(Act act) const;                              // For behaviours.
    // In this step only: words for the player at the bottom of the picture, after the name of the key. Those of the nearest object show.
    void hint(Act act, const std::string& words, float distance);
    void hint(const std::string& words, float distance); // The same without a key.
    // For a key that many objects want, such as Use. Shows the words like hint, and is true in the step in which the key goes down,
    // but only for the nearest object. Without words it only takes the key. Below 0: before all others, for what the player holds.
    bool use(Act act, const std::string& words, float distance);
    std::optional<size_t> offered(Act act) const; // The object that would get the key now.
    std::optional<size_t> used(Act act) const; // The object that got the key in this step, of the first player.
    void rumble(float strong, float weak); // In this step only: the controller vibrates. The strongest call wins.
    const Rumble& rumble() const;          // Of the last step, for the program that has the controller. See host/rumble.hpp.
    void letters(float larger); // From the program: what the player chose as Size of texts, 1 to 1.75. The screen draws them so, where their box has room.
    float letters() const;      // For a screen that a script makes: how much room its texts need.
    // Numbers that go along to the next level: health, coins, a key.
    void keep(const std::string& name, float value);
    float kept(const std::string& name, float otherwise = 0) const;
    // Words in the language of the player, see words.hpp. Those without a translation stay as they are.
    using Words = std::unordered_map<std::string, std::string>;
    void speak(std::shared_ptr<const Words> words); // Null: the words of the level.
    std::string say(const std::string& words) const;
    // The time of day and the weather. rain, snow and clouds are 0 again before each step; set them in update.
    Air& air();
    // A mark in lying snow and in soft ground, on the ground from one place to another. Feet, dynamic bodies and bodies that components move make their own.
    void track(Vec3 from, Vec3 to, float radius);
    // Channels connect components. A channel is on while at least one sender has it on. 0 is not a channel.
    void send(int channel, bool on); // Each true needs one false later.
    bool on(int channel) const;
};
} // namespace engine
