#include <engine/brain.hpp>
#include <engine/math.hpp>
#include <engine/navigation.hpp>
#include <algorithm>
#include <cmath>
#include <format>
#include <iomanip>
#include <sstream>
namespace engine {
namespace {
constexpr size_t many = SIZE_MAX;
enum What { SeesFoe, KnowsFoe, Odd, Near, Weak, Hurt, Channel, NoteLeast, KeptLeast, FarHome, Chance, Friends, Attacked, Touched, PlayerNear, Key, Gone, Clock };
enum By { Same, FoeNear, Health, Note, Rested, Luck, Company };
enum To { ToFoe, ToOdd, ToHome, ToObject };
constexpr const char* truths = "Sees its foe\0Knows of a foe\0Something is odd\0Foe is nearer than\0Health is below\0Was hurt in the last\0Channel is on\0Note is at least\0Kept number is at least\0Is farther from home than\0By chance\0Friends near, at least\0Friends that attack its foe, at least\0"
                               "The player touches it\0The player is nearer than\0Key is down\0An object is gone\0Seconds of play are at least\0";
const ComponentType::Field truthField{"what", 0, 0, 17, true, "What must be true", truths}, notField{"not", 0, 0, 1, true, "True when it is not so"},
    truthValue{"value", 1, -1e6f, 1e6f, false, "Meters, seconds, percent, a number or a channel. Key: 1 Use, 2 Attack, 3 Jump, 4 Dash, 5 Reload, 6 Aim, 7 Crouch"};
constexpr const char* truthText = "Name of the note, of the kept number or of the object. For The player is nearer than: empty means this one";
const ComponentType::Field speedField{"speed", 1.5f, 0, 50, false, "Meters per second"};
} // namespace
const std::vector<Brain::Kind>& Brain::kinds() {
    static const std::vector<Kind> all{
        {"first", "First that works", "Tries its children from the top, in each step. One that comes earlier interrupts one that comes later", nullptr, many, {}},
        {"steps", "One after the other", "Does its children in order. It fails when one fails", nullptr, many, {}},
        {"best", "Best score", "Does the child with the highest score. Put each child in a Score", nullptr, many, {}},
        {"random", "One by chance", "Chooses one child, and stays with it until that ends", nullptr, many, {}},
        {"together", "All at once", "Does all its children in the same step. It ends with the first one", nullptr, many, {}},
        {"rules", "Rules", "Does all its children, each for itself, and never ends. Put each one in a When. A file that begins with this is for the component Rules", nullptr, many, {}},
        {"when", "When", "Waits until this becomes true. Then it does its children in order, also when one of them fails, and waits for the next time", truthText, many,
         {truthField, truthValue, notField, {"times", 0, 0, 1000, true, "How often. 0: always"}}},
        {"if", "If", "Does its child while this is true. Without a child, it works or fails at once", truthText, 1, {truthField, truthValue, notField}},
        {"score", "Score", "How good its child is now, for Best score. One Score in another: both count", "Name of the note", 1,
         {{"by", 0, 0, 6, true, "What changes the score", "Always the same\0Meters to its foe\0Health in percent\0A note\0Seconds since it did this\0Chance\0Friends near\0"},
          {"low", 0, -1e6f, 1e6f, false, "At this value the score is 0"},
          {"high", 1, -1e6f, 1e6f, false, "At this value the score is its weight. It can be less than low"},
          {"weight", 1, 0, 100, false, "The highest score"}}},
        {"repeat", "Again and again", "Starts its child again when it ends", nullptr, 1, {{"times", 0, 0, 1000, true, "0: always"}}},
        {"pause", "Not again before", "Fails until some seconds after its child ended", nullptr, 1, {{"seconds", 5, 0, 3600, false, "Seconds between"}}},
        {"limit", "For some seconds", "Ends its child after this time, and works", nullptr, 1, {{"seconds", 5, 0, 3600, false, "Seconds"}}},
        {"try", "Always works", "Works also when its child fails", nullptr, 1, {}},
        {"go", "Go to", "Walks to a place. For its foe: where it saw it last", "Name of the object", 0,
         {{"to", 0, 0, 3, true, "Where", "Its foe\0What is odd\0Home, where it started\0An object\0"}, speedField, {"near", 1, .1f, 1000, false, "It is there at this distance, in meters"}}},
        {"patrol", "Patrol", "Walks from point to point, always", "Names of the points, with commas. Or one object that has them below it", 0,
         {speedField, {"wait", 1, 0, 600, false, "Seconds at each point"}, {"chance", 0, 0, 1, true, "The next point is any of them"}}},
        {"wander", "Wander", "Walks around near its home, always", nullptr, 0, {speedField, {"radius", 6, .5f, 1000, false, "Meters from its home"}, {"wait", 2, 0, 600, false, "Seconds at each place"}}},
        {"attack", "Attack", "Hurts its foe. It fails when the foe is too far away, behind something, or when enough others attack it", "Clip of the attack", 0,
         {{"reach", 1.8f, .1f, 1000, false, "Meters"},
          {"damage", 10, 0, 100000, false, "Health that each one takes"},
          {"every", 1, .05f, 60, false, "Seconds between two"},
          {"times", 0, 0, 1000, true, "It works after this many. 0: it goes on"},
          {"shoots", 0, 0, 1, true, "It shoots: with a line that shows, and never through a friend"},
          {"spread", 3, 0, 45, false, "Degrees that a shot can go wrong"},
          {"noise", 0, 0, 1000, false, "Meters that others hear it"},
          {"most", 0, 0, 100, true, "At most this many of its team attack this foe at once. 0: all"}}},
        {"circle", "Go around the foe", "Keeps its distance. Those that do this spread out on all sides of the foe", nullptr, 0,
         {speedField, {"distance", 5, .5f, 1000, false, "Meters"}, {"seconds", 0, 0, 600, false, "0: always"}}},
        {"cover", "Take cover", "Goes behind something near that hides it from its foe, and waits there. Two never take the same place", nullptr, 0,
         {{"speed", 4, 0, 50, false, "Meters per second"}, {"within", 12, 1, 100, false, "Meters to look for a place"}, {"seconds", 2, 0, 600, false, "Seconds that it stays"}}},
        {"flee", "Flee", "Runs away from its foe, or from what is odd", nullptr, 0,
         {{"speed", 4, 0, 50, false, "Meters per second"}, {"distance", 15, 1, 1000, false, "It works at this distance, in meters"}}},
        {"search", "Search", "Looks around where its foe was last, or what is odd. Then it forgets it", nullptr, 0,
         {{"speed", 2.5f, 0, 50, false, "Meters per second"}, {"radius", 5, .5f, 100, false, "Meters around that place"}, {"seconds", 8, .1f, 600, false, "Seconds"}}},
        {"look", "Look at", "Turns to its foe, or to what is odd", nullptr, 0, {{"seconds", 1, 0, 600, false, "Seconds"}}},
        {"wait", "Wait", "Stands still", nullptr, 0, {{"low", 1, 0, 3600, false, "Seconds at least"}, {"high", 2, 0, 3600, false, "Seconds at most"}}},
        {"clip", "Play a clip", "Plays a clip of the character once. Without this clip it works at once", "Clip", 0, {}},
        {"say", "Say", "Shows words over it", "Words", 0, {{"seconds", 2, .1f, 60, false, "Seconds"}}},
        {"channel", "Channel", "Turns a channel on or off", nullptr, 0, {{"channel", 1, 1, 64, true, "The same number as in a Press or Switch"}, {"on", 1, 0, 1, true, "On"}}},
        {"note", "Note", "Remembers a number. If and Score use it", "Name", 0, {{"value", 1, -1e6f, 1e6f, false, "The number"}, {"add", 0, 0, 1, true, "Adds it to what the note has"}}},
        {"brain", "Another brain", "What another .brain file does, in this place. Many brains can share it", "Name of a file in the same folder, without .brain", 0, {}},
        {"number", "Kept number", "Changes a number that texts show and that goes along to the next level: coins, keys, points", "Name of the number", 0,
         {{"value", 1, -1e6f, 1e6f, false, "The number"}, {"add", 1, 0, 1, true, "Adds it to what is there"}}},
        {"show", "Show or hide", "Shows or hides objects, with their bodies", "Name of the objects. Empty: this one", 0, {{"on", 1, 0, 1, true, "They show"}}},
        {"move", "Move an object", "Moves objects by this much, and works when they are there", "Name of the objects. Empty: this one", 0,
         {{"x", 0, -1e5f, 1e5f, false, "Meters"}, {"y", 0, -1e5f, 1e5f, false, "Meters"}, {"z", 0, -1e5f, 1e5f, false, "Meters"}, {"seconds", 1, 0, 3600, false, "How long it takes"}}},
        {"copy", "Make a copy", "Puts one more of an object at this one, or at its own place", "Name of the object", 0, {{"here", 1, 0, 1, true, "At this object"}}},
        {"sound", "Play a sound", "Plays the sound of an object", "Name of the objects. Empty: this one", 0, {{"volume", 1, 0, 1, false, "0 ends it"}}},
        {"harm", "Hurt or heal", "Takes health off objects or the player", "Name of the objects, or player", 0, {{"amount", 10, -1e5f, 1e5f, false, "Below 0 it heals"}}},
        {"game", "Begin again or quit", "This level anew, a new game, or the end of the game", nullptr, 0, {{"does", 0, 0, 2, true, "What it does", "This level anew\0A new game\0Quit the game\0"}}},
        {"bring", "Bring the player", "The player goes to an object", "Name of the object. Empty: the last checkpoint", 0, {}},
        {"use", "Use a place", "Goes to a free object with a Spot, and does there what the Spot says", "Name of the objects. Empty: any", 0,
         {speedField, {"within", 30, 1, 10000, false, "Meters to look for one"}}},
    };
    return all;
}
const Brain::Kind& Brain::kind(const std::string& name) {
    for (auto& k : kinds())
        if (name == k.name)
            return k;
    throw std::runtime_error("unknown part " + name);
}
float Brain::Node::get(const char* field) const {
    auto& fields = Brain::kind(kind).fields;
    for (size_t k = 0; k < fields.size(); k++)
        if (fields[k].name == field)
            return values.at(k);
    throw std::logic_error(kind + " has no " + field);
}
size_t Brain::end(size_t i) const {
    size_t k = i + 1;
    while (k < nodes.size() && nodes[k].depth > nodes[i].depth)
        k++;
    return k;
}
int Brain::parent(size_t i) const {
    for (int k = int(i) - 1; k >= 0; k--)
        if (nodes[size_t(k)].depth < nodes[i].depth)
            return k;
    return -1;
}
std::vector<size_t> Brain::children(size_t i) const {
    std::vector<size_t> out;
    for (size_t k = i + 1, last = end(i); k < last; k = end(k))
        out.push_back(k);
    return out;
}
bool Brain::takes(size_t i) const { return children(i).size() < kind(nodes[i].kind).most; }
size_t Brain::add(size_t to, const std::string& name) {
    Node n{name, "", {}, nodes.empty() ? 0 : nodes.at(to).depth + 1};
    for (auto& f : kind(name).fields)
        n.values.push_back(f.value);
    const size_t at = nodes.empty() ? 0 : end(to);
    nodes.insert(nodes.begin() + std::ptrdiff_t(at), std::move(n));
    return at;
}
void Brain::remove(size_t i) {
    if (i)
        nodes.erase(nodes.begin() + std::ptrdiff_t(i), nodes.begin() + std::ptrdiff_t(end(i)));
}
size_t Brain::shift(size_t i, int by) {
    if (const int above = parent(i); above >= 0) {
        const auto all = children(size_t(above));
        const auto k = size_t(std::find(all.begin(), all.end(), i) - all.begin());
        const auto begin = nodes.begin();
        if (by < 0 && k > 0) {
            std::rotate(begin + std::ptrdiff_t(all[k - 1]), begin + std::ptrdiff_t(i), begin + std::ptrdiff_t(end(i)));
            return all[k - 1];
        }
        if (by > 0 && k + 1 < all.size()) {
            const size_t next = all[k + 1], last = end(next);
            std::rotate(begin + std::ptrdiff_t(i), begin + std::ptrdiff_t(next), begin + std::ptrdiff_t(last));
            return i + last - next;
        }
    }
    return i;
}
size_t Brain::move(size_t i, size_t to) {
    if (!i || (to >= i && to < end(i)) || !takes(to) || nodes[to].depth > 50)
        return i;
    std::vector<Node> part(nodes.begin() + std::ptrdiff_t(i), nodes.begin() + std::ptrdiff_t(end(i)));
    const int deeper = nodes[to].depth + 1 - nodes[i].depth;
    for (auto& n : part)
        n.depth += deeper;
    if (to > i)
        to -= part.size();
    remove(i);
    const size_t at = end(to);
    nodes.insert(nodes.begin() + std::ptrdiff_t(at), part.begin(), part.end());
    return at;
}
std::string Brain::text() const {
    std::ostringstream out;
    out << "brain 1\n";
    for (auto& n : nodes) {
        out << std::string(size_t(n.depth) * 2, ' ') << n.kind << " " << std::quoted(n.text);
        auto& fields = kind(n.kind).fields;
        for (size_t k = 0; k < fields.size(); k++)
            if (n.values[k] != fields[k].value)
                out << std::format(" {} {:.6g}", fields[k].name, n.values[k]);
        out << "\n";
    }
    return out.str();
}
Brain Brain::parse(const std::string& text, const std::string& file) {
    Brain out;
    std::istringstream in(text);
    std::string line, word;
    int version = 0, number = 1;
    auto fail = [&](const std::string& why) { throw std::runtime_error(std::format("{}, line {}: {}", file, number, why)); };
    if (!std::getline(in, line) || !(std::istringstream(line) >> word >> version) || word != "brain" || version != 1)
        fail("this is not a brain, or it needs a later AQUA");
    while (std::getline(in, line)) {
        number++;
        const auto from = line.find_first_not_of(' ');
        if (from == std::string::npos || line[from] == '\r')
            continue;
        Node n;
        n.depth = int(from / 2);
        std::istringstream part(line);
        part >> n.kind >> std::quoted(n.text);
        auto& all = kinds();
        auto k = std::find_if(all.begin(), all.end(), [&](auto& one) { return n.kind == one.name; });
        if (k == all.end())
            fail("unknown part " + n.kind);
        for (auto& f : k->fields)
            n.values.push_back(f.value);
        float value;
        while (part >> word) {
            auto f = std::find_if(k->fields.begin(), k->fields.end(), [&](auto& one) { return one.name == word; });
            if (f == k->fields.end() || !(part >> value) || !(value >= f->low && value <= f->high) || (f->whole && value != std::floor(value)))
                fail("a wrong value of " + word);
            n.values[size_t(f - k->fields.begin())] = value;
        }
        if (from % 2 || (out.nodes.empty() ? n.depth != 0 : n.depth < 1 || n.depth > out.nodes.back().depth + 1) || n.depth > 60)
            fail("it is not below another part");
        out.nodes.push_back(std::move(n));
        if (const int above = out.parent(out.nodes.size() - 1); above >= 0 && out.children(size_t(above)).size() > kind(out.nodes[size_t(above)].kind).most)
            fail(out.nodes[size_t(above)].kind + " cannot have this child");
    }
    if (out.nodes.empty())
        fail("it is empty");
    return out;
}
Brain Brain::load(const std::filesystem::path& file) { return parse(readFile(file), file.filename().string()); }
void Brain::save(const std::filesystem::path& file) const {
    const auto out = text();
    parse(out, file.filename().string());
    writeFile(file, out);
}
Brain Brain::flat(const std::filesystem::path& file, std::vector<size_t>* places, int deep) const {
    if (deep > 8)
        throw std::runtime_error(file.filename().string() + ": this brain is inside itself");
    Brain out;
    for (auto& n : nodes) {
        if (places)
            places->push_back(out.nodes.size());
        if (n.kind != "brain") {
            out.nodes.push_back(n);
            continue;
        }
        if (n.text.empty() || n.text.find_first_of("/\\:") != std::string::npos)
            throw std::runtime_error(file.filename().string() + ": write the name of a brain in the same folder");
        const auto path = file.parent_path() / (n.text + ".brain");
        auto inner = load(path).flat(path, nullptr, deep + 1);
        for (auto& one : inner.nodes)
            one.depth += n.depth, out.nodes.push_back(std::move(one));
        if (out.nodes.size() > 10000)
            throw std::runtime_error(file.filename().string() + ": too many parts");
    }
    return out;
}
const std::vector<Brain::Ready>& Brain::ready() {
    static const std::vector<Ready> all{
        {"Guard", "Walks around, looks at noises, hunts and hits foes, and searches when it lost them",
         R"(brain 1
first "Guard"
  attack "" reach 1.8 most 2
  if "Too many at the foe" what 12 value 2
    circle "" speed 3 distance 3
  if "" what 0
    go "" speed 4 near 1.5
  if "Lost it" what 1
    search ""
  if "What was that?" what 2
    steps ""
      look ""
      search "" seconds 5
  wander ""
)"},
        {"Soldier", "Shoots from a distance, takes cover between, and falls back when it is weak",
         R"(brain 1
first "Soldier"
  if "Weak" what 4 value 30
    pause "" seconds 8
      cover "" within 20 seconds 4
  if "Fight" what 0
    best ""
      score "Shoot" by 1 low 40 high 0
        attack "" reach 25 damage 8 every 0.4 times 5 shoots 1 noise 30
      score "Hide" by 4 low 0 high 8 weight 0.9
        cover "" seconds 1.5
      score "Closer" weight 0.2
        limit "" seconds 2
          go "" speed 3.5 near 10
  if "Lost it" what 1
    search "" speed 3
  if "What was that?" what 2
    search ""
  wander ""
)"},
        {"Villager", "Goes from one Spot to the next, talks, and runs away from foes",
         R"(brain 1
first "Villager"
  if "Afraid" what 1
    flee ""
  if "What was that?" what 2
    look ""
  use ""
  wander ""
)"},
        {"Animal", "Wanders and rests. It runs from what it sees or hears",
         R"(brain 1
first "Animal"
  if "" what 1
    flee "" speed 7 distance 20
  if "" what 2
    flee "" speed 7 distance 12
  random ""
    limit "" seconds 12
      wander "" speed 1 radius 12
    wait "" low 3 high 8
)"},
        {"Pack hunter", "Comes from all sides. Two bite at a time, and the others wait around the foe",
         R"(brain 1
first "Pack hunter"
  attack "" reach 1.6 damage 6 every 0.8 most 2
  if "No room" what 12 value 2
    limit "" seconds 1.5
      circle "" speed 4 distance 4
  if "Around it" what 3 value 9
    steps ""
      limit "" seconds 2
        circle "" speed 4 distance 4
      go "" speed 6 near 1.2
  if "" what 1
    go "" speed 6 near 1.2
  if "" what 2
    search "" speed 4
  wander "" radius 10
)"},
        {"Rules", "What happens in a level, without a character: a door for three coins, and words at the start",
         R"(brain 1
rules "Rules"
  when "Three coins" what 8 value 3 times 1
    channel "" channel 1
    say "The door is open" seconds 3
  when "It begins" what 17 value 0 times 1
    say "Find three coins" seconds 4
)"},
        {"Companion", "Stays with the object named Leader, or the player, and helps in a fight",
         R"(brain 1
first "Companion"
  attack "" reach 1.8 damage 5
  if "" what 3 value 8
    go "" speed 5 near 1.5
  go "player" to 3 speed 4 near 2.5
  wait "" low 0.2 high 0.4
)"},
    };
    return all;
}
std::set<std::string> movedNames(const Level& level) {
    std::set<std::string> out, files;
    for (auto& o : level.objects)
        for (auto& c : o.components)
            if ((c.type == "Brain" || c.type == "Rules") && !c.file.empty() && files.insert(c.file).second)
                try {
                    for (auto& n : Brain::load(c.file).flat(c.file).nodes)
                        if (n.kind == "move")
                            out.insert(n.text);
                } catch (const std::exception&) { // The component tells it.
                }
    return out;
}
int Minds::team(size_t who) const {
    auto it = teams.find(who);
    return it != teams.end() ? it->second : who == player ? 1 : 0;
}
namespace {
bool there(const Components& world, size_t who) { return who == player ? world.walker() != nullptr : who < world.size() && !world.hidden().contains(who); }
Vec3 placeOf(const Components& world, size_t who) { return who == player ? world.middle() : world.position(who); }
bool below(const Components& world, size_t object, size_t top) {
    for (int i = int(object); i >= 0; i = world.object(size_t(i)).parent)
        if (size_t(i) == top)
            return true;
    return false;
}
// Nothing between two places but those two, other characters and what can fall over.
bool open(Components& world, Vec3 from, size_t self, Vec3 to, size_t who) {
    const auto way = to - from;
    if (length(way) < .1f)
        return true;
    auto wall = world.physics().raycast(from, way, length(way), 0xffff, self);
    return !wall || (who != player && below(world, wall->object, who)) || world.minds()->teams.contains(wall->object) || world.object(wall->object).body == Body::Dynamic;
}
float healthOf(const Components& world, size_t who) { // In percent. Of any component that keeps now and most, such as HealthComponent.
    for (auto& c : world.object(who).components)
        if (auto now = c.values.find("now"); now != c.values.end()) {
            float most = 0;
            if (auto it = c.values.find("most"); it != c.values.end())
                most = it->second;
            else if (auto* type = findComponent(c.type))
                for (auto& f : type->fields)
                    if (f.name == "most")
                        most = f.value;
            if (most > 0)
                return now->second / most * 100;
        }
    return 100;
}
int friendsNear(const Components& world, size_t self, float reach) {
    int out = 0;
    auto& all = *world.minds();
    for (auto& [who, team] : all.teams)
        out += who != self && team && team == all.team(self) && there(world, who) && length(placeOf(world, who) - world.position(self)) < reach;
    return out;
}
struct Team : Behaviour {
    int team;
    bool mine;
    std::shared_ptr<Minds> all;
    explicit Team(const Component& c) : team(int(c.values.at("team"))), mine(c.values.at("who") < 1) {}
    void start() override { all = world->minds(), all->teams[mine ? self : player] = team; }
    ~Team() override {
        if (all)
            all->teams.erase(mine ? self : player);
    }
};
struct Senses : Behaviour {
    float sees, angle, near, notice, forget, tells, wait = 0;
    bool hears, marks, sent = false;
    int channel;
    std::shared_ptr<Minds> all;
    explicit Senses(const Component& c)
        : sees(c.values.at("sees")), angle(c.values.at("angle") * pi / 360), near(c.values.at("near")), notice(std::max(c.values.at("notice"), .01f)), forget(c.values.at("forget")),
          tells(c.values.at("tells")), hears(c.values.at("hears") > 0), marks(c.values.at("marks") > 0), channel(int(c.values.at("channel"))) {}
    ~Senses() override {
        if (all)
            all->minds.erase(self), all->teams.erase(self);
    }
    Minds::Mind& mind() { return all->minds[self]; }
    void start() override {
        all = world->minds();
        all->teams.try_emplace(self, 2); // Without a Team: a foe of the player. The Team can come later, and wins.
        mind().sees = sees, mind().angle = angle;
        wait = float(self % 6) / 60; // Not all in the same step.
    }
    bool visible(size_t who, float reach) const {
        const auto from = world->position(self), way = placeOf(*world, who) - from;
        const float far = length(way);
        if (far > reach)
            return false;
        if (far > near && world->plane() == Plane::None) {
            const float turn = world->object(self).transform.rotation.y;
            if (dot(Vec3{-std::sin(turn), 0, std::cos(turn)}, unit(flat(way))) < std::cos(angle))
                return false;
        }
        return open(*world, from, self, placeOf(*world, who), who);
    }
    void look(float span) {
        auto& m = mind();
        auto one = [&](size_t who) {
            if (!all->foes(self, who) || !there(*world, who))
                return void(m.known.erase(who));
            auto it = m.known.find(who);
            const bool sure = it != m.known.end() && it->second.sure >= 1;
            if (!visible(who, sees * (who == player && !sure ? world->concealed() : 1))) {
                if (it == m.known.end())
                    return;
                it->second.sight = false;
                if (!sure && (it->second.sure -= span / 2) <= 0)
                    m.known.erase(it);
                return;
            }
            auto& k = m.known[who];
            const auto at = placeOf(*world, who);
            k.way = k.sight ? (at - k.at) * (1 / span) : Vec3{};
            const float far = length(at - world->position(self));
            k.at = at, k.ago = 0, k.sight = true, k.sure = std::min(1.f, k.sure + span / notice * (far < near ? 4 : 1.5f - far / sees));
            if (k.sure < 1 && k.sure > .3f && !m.foe)
                m.odd = at, m.oddAgo = 0;
        };
        one(player);
        for (auto& [who, team] : all->teams)
            if (who != player)
                one(who);
        for (auto& [who, k] : m.known)
            if (tells > 0 && k.sight && k.sure >= 1) // The friends near know it too, as something that they heard.
                for (auto& [other, theirs] : all->minds)
                    if (other != self && all->team(other) == all->team(self) && there(*world, other) && length(world->position(other) - world->position(self)) < tells)
                        if (auto& t = theirs.known[who]; !t.sight)
                            t.at = k.at, t.way = k.way, t.ago = 0, t.sure = 1;
    }
    void choose() {
        auto& m = mind();
        std::optional<size_t> best;
        float least = 1e9f;
        for (auto& [who, k] : m.known)
            if (k.sure >= 1)
                if (const float cost = length(k.at - world->position(self)) + k.ago * 2 - (m.foe == who ? 3.f : 0.f); cost < least)
                    least = cost, best = who;
        m.foe = best;
    }
    void hear(Vec3 at, float) override {
        if (hears && length(at - world->position(self)) > .5f)
            mind().odd = at, mind().oddAgo = 0;
    }
    void hurt(size_t who, float amount, Vec3 from) override {
        if (who != self || amount <= 0)
            return;
        auto& m = mind();
        m.hurtAgo = 0, m.odd = from, m.oddAgo = 0;
        auto one = [&](size_t other) { // The one who did it.
            if (all->foes(self, other) && there(*world, other) && length(placeOf(*world, other) - from) < 2)
                m.known[other].at = placeOf(*world, other), m.known[other].ago = 0, m.known[other].sure = 1;
        };
        if (world->walker())
            one(player);
        for (auto& [other, team] : all->teams)
            one(other);
    }
    void update(float dt) override {
        auto& m = mind();
        if (world->hidden().contains(self))
            m.known.clear(), m.foe.reset(), m.odd.reset();
        else {
            for (auto& [who, k] : m.known)
                if (!k.sight)
                    k.ago += dt;
            std::erase_if(m.known, [&](auto& p) { return p.second.ago > forget; });
            m.hurtAgo += dt;
            if (m.odd && (m.oddAgo += dt) > forget)
                m.odd.reset();
            if ((wait -= dt) <= 0)
                wait = .1f, look(.1f);
            choose();
            if (marks && (m.foe || m.odd))
                world->label(world->position(self) + Vec3{0, world->object(self).transform.scale.y / 2 + .5f, 0}, m.foe ? "!" : "?", m.foe ? Color{1, .3f, .25f} : Color{1, .85f, .3f});
        }
        if (channel && m.foe.has_value() != sent)
            world->send(channel, sent = m.foe.has_value());
    }
};
struct Spot : Behaviour {
    Minds::Spot mine;
    std::shared_ptr<Minds> all;
    explicit Spot(const Component& c) : mine{c.values.at("low"), std::max(c.values.at("low"), c.values.at("high")), int(c.values.at("channel")), c.text} {}
    void start() override { all = world->minds(), all->spots[self] = mine; }
    ~Spot() override {
        if (all)
            all->spots.erase(self);
    }
};
struct Thinker : Behaviour {
    using Result = Minds::Mind::Result;
    using Mind = Minds::Mind;
    Brain brain;
    std::vector<std::vector<size_t>> below; // The children of each part.
    std::vector<size_t> places;             // Of the parts of its own file, without those of other brains.
    std::vector<std::string> notes;         // That it uses.
    bool rules;                             // It does not walk: the component Rules.
    std::map<size_t, int> touching;
    struct Run {
        size_t count = 0; // Of the last step that it was in.
        Result was = Mind::No;
        float time = 0, left = 0; // time: since it began.
        size_t at = 0;            // Of its child, a point, or how often.
        Vec3 to{};
        bool has = false;
        double ended = -1e9; // This, and point, stay when it begins again.
        size_t point = 0;
    };
    std::vector<Run> runs;
    size_t count = 1, steps = 0;
    float far, owed = 0;
    bool shows, moved = false;
    Vec3 home{};
    Legs legs;
    std::map<int, bool> sent;
    std::minstd_rand random;
    std::shared_ptr<Minds> all;
    Particles shots;
    float shine = 0;
    std::string doing;
    explicit Thinker(const Component& c) : rules(c.type == "Rules"), far(rules ? 0 : c.values.at("far")), shows(!rules && c.values.at("shows") > 0) {
        if (c.file.empty())
            throw std::runtime_error("Choose the .brain file, or make one in Tools > Brain.");
        const auto own = Brain::load(c.file);
        if (own.rules() != rules)
            throw std::runtime_error(rules ? "This brain is for a character. One for Rules begins with the part Rules." : "This file has rules. Use it with the component Rules.");
        brain = own.flat(c.file, &places);
        for (auto& n : brain.nodes)
            if (const bool asks = (n.kind == "if" || n.kind == "when") && What(int(n.values[0])) == NoteLeast; asks || n.kind == "note" || (n.kind == "score" && By(int(n.values[0])) == Note))
                if (std::ranges::find(notes, n.text) == notes.end())
                    notes.push_back(n.text);
        for (size_t i = 0; i < brain.nodes.size(); i++)
            below.push_back(brain.children(i));
        runs.resize(brain.nodes.size());
        shots.glow = 3;
    }
    void start() override {
        if (!rules)
            legs.start(*world, self);
        home = world->position(self), random.seed(unsigned(self + 1));
        all = world->minds();
        if (std::none_of(world->object(self).components.begin(), world->object(self).components.end(), [](auto& c) { return c.type == "Senses"; }))
            all->minds[self]; // Blind and deaf, but it can walk and have notes.
    }
    ~Thinker() override {
        if (all)
            all->covers.erase(self);
    }
    void touch(size_t other, bool begin) override { touching[other] += begin ? 1 : -1; }
    std::vector<float> save() const override { // Its home, its notes, and what each When waits for.
        std::vector<float> out{home.x, home.y, home.z};
        const auto& mine = all->minds[self].notes;
        for (auto& n : notes)
            out.push_back(mine.contains(n) ? mine.at(n) : 0);
        for (size_t i = 0; i < runs.size(); i++)
            if (brain.nodes[i].kind == "when")
                out.push_back(float(runs[i].point)), out.push_back(float(runs[i].has) + (runs[i].left > 0 ? 2.f : 0.f)), out.push_back(float(runs[i].at));
            else if (brain.nodes[i].kind == "move") // How far it is on its way.
                out.push_back(runs[i].time), out.push_back(runs[i].to.x), out.push_back(runs[i].was == Mind::Goes && runs[i].count == count);
        return out;
    }
    void load(const std::vector<float>& v) override {
        home = {v.at(0), v.at(1), v.at(2)};
        size_t k = 3;
        for (auto& n : notes)
            if (k < v.size())
                mind().notes[n] = v[k++];
        for (size_t i = 0; i < runs.size(); i++)
            if (brain.nodes[i].kind == "when" && k + 2 < v.size())
                runs[i].was = Mind::Goes, runs[i].count = count, runs[i].point = size_t(v[k]), runs[i].has = int(v[k + 1]) & 1, runs[i].left = float(int(v[k + 1]) / 2), runs[i].at = size_t(v[k + 2]), k += 3;
            else if (brain.nodes[i].kind == "move" && k + 2 < v.size())
                runs[i].time = v[k], runs[i].to.x = v[k + 1], runs[i].was = v[k + 2] > 0 ? Mind::Goes : Mind::No, runs[i].count = count, k += 3;
    }
    const Particles* particles() override { return shine > 0 ? &shots : nullptr; }
    Mind& mind() { return all->minds[self]; }
    Vec3 at() const { return world->position(self); }
    float chance() { return float(random() % 10001) / 10000; }
    float between(float low, float high) { return low + (high - low) * chance(); }
    float away(Vec3 to) const { return length(world->plane() == Plane::None ? flat(to - at()) : world->ground(to - at())); }
    bool walk(Vec3 to, float speed, float dt) { // False when it is there, or cannot go on.
        moved = true;
        if (world->plane() == Plane::None && !(world->navigation() && !world->navigation()->maps().empty()))
            to.y = at().y;
        return legs.go(*world, self, to, speed, dt);
    }
    // Works when it is near, Fails when it is stuck.
    Result reach(Run& r, Vec3 to, float speed, float near, float dt) {
        if (away(to) <= near)
            return Mind::Works;
        r.left = walk(to, speed, dt) ? 0 : r.left + dt;
        if (r.left > .3f && away(to) <= near + 1) // As near as it can come: the place can be in a wall or a crate.
            return Mind::Works;
        return r.left > 1.5f ? Mind::Fails : Mind::Goes;
    }
    void face(Vec3 way, float dt) {
        moved = true;
        auto t = world->object(self).transform;
        if (world->plane() == Plane::None && length(flat(way)) > .01f)
            t.rotation.y += wrap(-std::atan2(way.x, way.z) - t.rotation.y) * std::min(1.f, dt * 10);
        world->move(self, t.position, t.rotation);
    }
    Vec3 around(float angle, float far) const {
        return world->plane() == Plane::Above ? Vec3{std::cos(angle), std::sin(angle), 0} * far : Vec3{std::cos(angle), 0, world->plane() == Plane::None ? std::sin(angle) : 0.f} * far;
    }
    std::optional<Vec3> stand(Vec3 to) { // Where it can stand near this place, as high as its middle. Nothing in a wall.
        auto& nav = world->navigation();
        if (world->plane() == Plane::None) {
            if (nav && !nav->maps().empty()) {
                auto floor = nav->floor(to - Vec3{0, legs.above(), 0});
                if (!floor)
                    return {};
                to.y = *floor + legs.above();
            } else if (auto floor = world->physics().raycast(to + Vec3{0, .5f, 0}, {0, -1, 0}, legs.above() + 2, 0xffff, self))
                to.y = floor->point.y + legs.above();
            else
                return {};
        }
        return world->physics().filled(to, Vec3{.5f, .5f, .5f}, self) ? std::nullopt : std::optional(to);
    }
    std::optional<Vec3> danger() {
        auto& m = mind();
        return m.about() ? std::optional(m.about()->at) : m.odd;
    }
    bool holds(const Brain::Node& n, Run& r, bool fresh) {
        auto& m = mind();
        const float value = n.values[1];
        const auto* foe = m.about();
        switch (What(int(n.values[0]))) {
        case SeesFoe: return foe && foe->sight;
        case KnowsFoe: return foe != nullptr;
        case Odd: return m.odd.has_value();
        case Near: return foe && length(foe->at - at()) < value;
        case Weak: return healthOf(*world, self) < value;
        case Hurt: return m.hurtAgo < value;
        case Channel: return world->on(int(value));
        case NoteLeast: return (m.notes.contains(n.text) ? m.notes.at(n.text) : 0) >= value;
        case KeptLeast: return world->kept(n.text) >= value;
        case FarHome: return length(world->ground(home - at())) > value;
        case Chance: // Asked once.
            if (fresh)
                r.has = chance() * 100 < value;
            return r.has;
        case Friends: return friendsNear(*world, self, 15) >= int(value);
        case Attacked: return m.foe && others(all->attackers[*m.foe]) >= int(value);
        case Touched: return touching.contains(player) && touching.at(player) > 0;
        case PlayerNear: // To the named one, or to itself.
            return n.text.empty() ? Behaviour::away() < value : std::ranges::any_of(world->find(n.text), [&](size_t i) { return there(*world, i) && world->nearest(world->position(i)) < value; });
        case Key: return value >= 1 && value <= float(Act::Count) && world->held(Act(int(value) - 1));
        case Gone: return std::ranges::none_of(world->find(n.text), [&](size_t i) { return there(*world, i); });
        case Clock: return all->now >= value;
        }
        return false;
    }
    float score(size_t i) {
        auto& n = brain.nodes[i];
        if (n.kind != "score")
            return 1;
        auto& m = mind();
        float v = n.values[2];
        switch (By(int(n.values[0]))) {
        case Same: break;
        case FoeNear: v = m.about() ? length(m.about()->at - at()) : 1e6f; break;
        case Health: v = healthOf(*world, self); break;
        case Note: v = m.notes.contains(n.text) ? m.notes.at(n.text) : 0; break;
        case Rested: v = runs[i].was == Mind::Goes && runs[i].count + 1 == count ? n.values[2] : float(std::min(all->now - runs[i].ended, 1e6)); break;
        case Luck: v = mix(n.values[1], n.values[2], chance()); break;
        case Company: v = float(friendsNear(*world, self, 15)); break;
        }
        const float span = n.values[2] - n.values[1];
        const float part = span == 0 ? float(v >= n.values[2]) : std::clamp((v - n.values[1]) / span, 0.f, 1.f);
        return part * n.values[3] * (below[i].empty() ? 1 : score(below[i][0]));
    }
    int others(std::map<size_t, double>& list) { // Of its own team, at a foe.
        std::erase_if(list, [&](auto& p) { return p.second < all->now; });
        return int(std::count_if(list.begin(), list.end(), [&](auto& p) { return p.first != self && all->team(p.first) == all->team(self); }));
    }
    bool turn(std::map<size_t, double>& list, int most) {
        if (const int now = others(list); most && !list.contains(self) && now >= most)
            return false;
        list[self] = all->now + .3;
        return true;
    }
    Result attack(const Brain::Node& n, Run& r, float dt) {
        auto& m = mind();
        const auto* foe = m.about();
        if (!foe || !foe->sight || !there(*world, *m.foe))
            return Mind::Fails;
        const auto to = placeOf(*world, *m.foe), from = at(), way = to - from;
        const float far = length(way);
        const bool shoots = n.get("shoots") > 0;
        if (far > n.get("reach") || !open(*world, from, self, to, *m.foe))
            return Mind::Fails;
        if (shoots)
            if (auto hit = world->physics().raycast(from, way, far, 0xffff, self); hit && all->team(hit->object) == all->team(self))
                return Mind::Fails; // A friend is in the way.
        if (!turn(all->attackers[*m.foe], int(n.get("most"))))
            return Mind::Fails;
        face(way, dt);
        const float every = n.get("every");
        if (all->now >= r.ended && r.time >= std::min(.25f, every)) {
            r.ended = all->now + every, r.at++;
            Vec3 end = to;
            bool hits = true;
            if (shoots) {
                const float wrong = std::tan(n.get("spread") * pi / 180) * far;
                const auto ahead = unit(way), side = unit(cross(ahead, std::abs(ahead.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
                const float a = between(-wrong, wrong), b = between(-wrong, wrong);
                end = to + side * a + cross(side, ahead) * b, hits = std::hypot(a, b) < .45f;
                shots.all.clear(), addLine(shots, from + ahead * .5f, end, {1, .85f, .5f}, .05f), shine = .06f;
            }
            if (hits && n.get("damage") > 0)
                world->hurt(*m.foe, n.get("damage"), from);
            if (n.get("noise") > 0)
                world->noise(from, n.get("noise"));
            sound();
        }
        if (!n.text.empty() && r.ended - all->now > every - std::min(every, .6f))
            world->cover(self, n.text, .1f, 1, false);
        return n.get("times") > 0 && float(r.at) >= n.get("times") ? Mind::Works : Mind::Goes;
    }
    Result circle(const Brain::Node& n, Run& r, float dt) {
        auto& m = mind();
        const auto* foe = m.about();
        if (!foe)
            return Mind::Fails;
        if (n.get("seconds") > 0 && r.time > n.get("seconds"))
            return Mind::Works;
        auto& list = all->circling[*m.foe];
        turn(list, 0);
        size_t place = 0;
        for (auto& [who, until] : list)
            place += who < self;
        const float angle = 2 * pi * float(place) / float(list.size()) + float(std::fmod(all->now * .15, 2 * pi));
        const auto to = foe->at + around(angle, n.get("distance"));
        if (away(to) < .6f || !walk(to, n.get("speed"), dt))
            face(foe->at - at(), dt);
        return Mind::Goes;
    }
    Result cover(const Brain::Node& n, Run& r, float dt) {
        auto& m = mind();
        const auto* foe = m.about();
        if (!foe || world->plane() == Plane::Side)
            return Mind::Fails;
        auto hidden = [&](Vec3 from) {
            const auto way = foe->at - from;
            auto wall = world->physics().raycast(from, way, length(way), 0xffff, self);
            return wall && world->object(wall->object).body == Body::Fixed && !all->teams.contains(wall->object);
        };
        if (!r.has) {
            std::erase_if(all->covers, [&](auto& p) { return p.second.until < all->now; });
            std::vector<std::pair<float, Vec3>> found;
            const float within = n.get("within"), ring = std::max(1.5f, within / 8);
            for (float d = 0; d <= within; d += ring)
                for (int k = 0; k < (d > 0 ? 12 : 1); k++) {
                    auto p = stand(at() + around(float(k) * pi / 6 + d, d));
                    if (!p || !hidden(*p) || std::any_of(all->covers.begin(), all->covers.end(), [&](auto& c) { return c.first != self && length(c.second.at - *p) < 1; }))
                        continue;
                    const float gap = length(foe->at - *p);
                    found.push_back({away(*p) + (gap < 4 ? (4 - gap) * 5 : 0), *p});
                }
            std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
            auto& nav = world->navigation();
            const Vec3 feet{0, legs.above(), 0};
            for (size_t k = 0; k < std::min<size_t>(found.size(), 4) && !r.has; k++) // A way to it takes the most time to find.
                if (!nav || nav->maps().empty() || nav->route(at() - feet, found[k].second - feet, legs.can).complete)
                    r.to = found[k].second, r.has = true;
            if (!r.has)
                return Mind::Fails;
        }
        all->covers[self] = {r.to, all->now + .5};
        if (!r.at) {
            const auto went = reach(r, r.to, n.get("speed"), .35f, dt);
            if (went == Mind::Works)
                r.at = 1, r.time = 0;
            return went == Mind::Fails ? went : Mind::Goes;
        }
        face(foe->at - at(), dt);
        return r.time > n.get("seconds") ? Mind::Works : hidden(at()) || r.time < .3f ? Mind::Goes : Mind::Fails;
    }
    Result flee(const Brain::Node& n, Run& r, float dt) {
        const auto from = danger();
        if (!from)
            return Mind::Fails;
        if (length(world->ground(at() - *from)) >= n.get("distance"))
            return Mind::Works;
        if (!r.has || away(r.to) < .7f || r.left > .3f) {
            float best = -1e9f;
            r.has = false, r.left = 0;
            auto& nav = world->navigation();
            const Vec3 feet{0, legs.above(), 0};
            for (int k = 0; k < 12; k++) {
                auto p = stand(at() + around(float(k) * pi / 6, 5));
                if (!p || (nav && !nav->maps().empty() && !nav->route(at() - feet, *p - feet, legs.can).complete))
                    continue;
                if (const float good = length(world->ground(*p - *from)) + (nav && nav->maps().empty() && !open(*world, at(), self, *p, self) ? -10 : 0); good > best)
                    best = good, r.to = *p, r.has = true;
            }
            if (!r.has)
                return Mind::Fails;
        }
        r.left = walk(r.to, n.get("speed"), dt) ? 0 : r.left + dt;
        return Mind::Goes;
    }
    Result stroll(Run& r, Vec3 middle, float radius, float speed, float wait, float dt) { // Always, or until it cannot.
        if (r.left > 0 && !r.has) {
            r.left -= dt;
            return Mind::Goes;
        }
        if (!r.has) {
            const auto p = stand(middle + around(chance() * 2 * pi, radius * std::sqrt(chance())));
            if (!p)
                return Mind::Goes; // Another place in the next step.
            r.to = *p, r.has = true, r.left = 0;
        }
        if (reach(r, r.to, speed, .4f, dt) != Mind::Goes)
            r.has = false, r.left = wait * between(.5f, 1.5f);
        return Mind::Goes;
    }
    Result patrol(const Brain::Node& n, Run& r, float dt) {
        std::vector<size_t> points;
        for (auto& name : splitNames(n.text))
            for (auto i : world->find(name))
                points.push_back(i);
        if (points.size() == 1) {
            std::vector<size_t> under;
            for (size_t i = 0; i < world->size(); i++)
                if (world->object(i).parent == int(points[0]))
                    under.push_back(i);
            if (!under.empty())
                points = std::move(under);
        }
        if (points.empty())
            return Mind::Fails;
        if (r.has) { // It waits at the point.
            if ((r.left -= dt) <= 0)
                r.has = false, r.left = 0, r.point = n.get("chance") > 0 ? random() : r.point + 1;
            return Mind::Goes;
        }
        auto to = world->position(points[r.point % points.size()]);
        if (world->plane() == Plane::None) // A point can lie on the floor.
            if (auto p = stand(to + Vec3{0, legs.above(), 0}))
                to.y = p->y;
        if (reach(r, to, n.get("speed"), .5f, dt) != Mind::Goes)
            r.has = true, r.left = n.get("wait");
        return Mind::Goes;
    }
    Result use(const Brain::Node& n, Run& r, float dt) {
        if (!r.has) {
            std::vector<size_t> free;
            for (auto& [i, s] : all->spots)
                if ((s.by == self || s.until < all->now) && (n.text.empty() || world->object(i).name == n.text) && !world->hidden().contains(i) && away(world->position(i)) < n.get("within"))
                    free.push_back(i);
            if (free.size() > 1)
                std::erase(free, r.point); // Not the last one again.
            if (free.empty())
                return Mind::Fails;
            r.point = free[random() % free.size()], r.has = true;
        }
        auto it = all->spots.find(r.point);
        if (it == all->spots.end())
            return Mind::Fails;
        auto& s = it->second;
        s.by = self, s.until = all->now + .5;
        if (!r.at) {
            auto to = world->position(r.point);
            to.y += world->plane() == Plane::None ? legs.above() : 0;
            const auto went = reach(r, to, n.get("speed"), .5f, dt);
            if (went == Mind::Works)
                r.at = 1, r.time = 0, r.left = between(s.low, s.high);
            return went == Mind::Fails ? went : Mind::Goes;
        }
        const auto m = world->pose(r.point);
        face({m.m[8], m.m[9], m.m[10]}, dt);
        if (!s.clip.empty())
            world->cover(self, s.clip, .3f);
        const bool ends = r.time >= r.left;
        if (s.channel)
            tell(s.channel, !ends), used = ends ? 0 : s.channel, usedAt = count;
        return ends ? Mind::Works : Mind::Goes;
    }
    std::vector<Vec3> wanted; // Where the copies that it asked for go.
    void made(size_t object) override {
        if (!wanted.empty())
            world->bring(object, wanted.front()), wanted.erase(wanted.begin());
    }
    int used = 0; // The channel of the Spot that it uses.
    size_t usedAt = 0;
    void tell(int channel, bool on) {
        if (auto& was = sent[channel]; was != on)
            world->send(channel, was = on);
    }
    Result task(const Brain::Node& n, Run& r, float dt) {
        auto& m = mind();
        auto& k = n.kind;
        if (k == "number") {
            world->keep(n.text, (n.get("add") > 0 ? world->kept(n.text) : 0) + n.get("value"));
            return Mind::Works;
        }
        if (k == "copy") {
            const auto of = world->find(n.text);
            if (of.empty())
                return Mind::Fails;
            wanted.push_back(n.get("here") > 0 ? at() : world->position(of.front())), world->copy(of.front());
            return Mind::Works;
        }
        if (k == "game")
            return world->ask(Components::Ask(1 + int(n.get("does")))), Mind::Works;
        if (k == "bring") {
            const auto to = n.text.empty() ? std::vector<size_t>{} : world->find(n.text);
            if (n.text.empty())
                world->sendBack();
            else if (!to.empty())
                world->place(world->position(to.front()));
            return n.text.empty() || !to.empty() ? Mind::Works : Mind::Fails;
        }
        if (k == "harm" && n.text == "player")
            return world->hurt(player, n.get("amount"), at()), Mind::Works;
        if (k == "show" || k == "move" || k == "sound" || k == "harm") {
            const auto of = n.text.empty() ? std::vector<size_t>{self} : world->find(n.text);
            if (of.empty())
                return Mind::Fails;
            const float part = k == "move" ? std::min(1.f, n.get("seconds") > 0 ? (r.time + dt) / n.get("seconds") : 1.f) : 1;
            for (auto i : of) {
                if (k == "show")
                    world->show(i, n.get("on") > 0);
                else if (k == "sound")
                    world->play(i, n.get("volume"));
                else if (k == "harm")
                    world->hurt(i, n.get("amount"), at());
                else if (world->object(i).body != Body::Dynamic) {
                    const auto& t = world->object(i).transform;
                    world->move(i, t.position + Vec3{n.get("x"), n.get("y"), n.get("z")} * (part - r.to.x), t.rotation);
                }
            }
            r.to.x = part;
            return part < 1 ? Mind::Goes : Mind::Works;
        }
        if (rules && (k == "go" || k == "patrol" || k == "wander" || k == "attack" || k == "circle" || k == "cover" || k == "flee" || k == "search" || k == "look" || k == "use"))
            return Mind::Fails; // It does not walk.
        if (k == "go") {
            std::optional<Vec3> to;
            switch (To(int(n.get("to")))) {
            case ToFoe:
                if (m.about())
                    to = m.about()->at;
                break;
            case ToOdd: to = m.odd; break;
            case ToHome: to = home; break;
            case ToObject:
                if (n.text == "player") {
                    if (world->walker())
                        to = world->middle();
                } else if (auto all = world->find(n.text); !all.empty())
                    to = world->position(all.front());
            }
            return to ? reach(r, *to, n.get("speed"), n.get("near"), dt) : Mind::Fails;
        }
        if (k == "patrol")
            return patrol(n, r, dt);
        if (k == "wander")
            return stroll(r, home, n.get("radius"), n.get("speed"), n.get("wait"), dt);
        if (k == "attack")
            return attack(n, r, dt);
        if (k == "circle")
            return circle(n, r, dt);
        if (k == "cover")
            return cover(n, r, dt);
        if (k == "flee")
            return flee(n, r, dt);
        if (k == "search") {
            const auto place = danger();
            if (!place)
                return Mind::Fails;
            if (r.time > n.get("seconds")) {
                m.known.clear(), m.foe.reset(), m.odd.reset();
                return Mind::Works;
            }
            if (!r.has && !r.at) // First to the place itself.
                r.to = *place, r.has = true, r.at = 1;
            return stroll(r, *place, n.get("radius"), n.get("speed"), .7f, dt);
        }
        if (k == "look") {
            const auto place = danger();
            if (!place)
                return Mind::Fails;
            face(*place - at(), dt);
            return r.time >= n.get("seconds") ? Mind::Works : Mind::Goes;
        }
        if (k == "wait") {
            if (!r.has)
                r.has = true, r.left = between(n.get("low"), std::max(n.get("low"), n.get("high")));
            return r.time >= r.left ? Mind::Works : Mind::Goes;
        }
        if (k == "clip") {
            if (!r.has) {
                const auto clips = world->clips(self);
                r.has = true, r.left = std::find(clips.begin(), clips.end(), n.text) == clips.end() ? 0 : world->clipLength(self, n.text);
            }
            if (r.time >= r.left)
                return Mind::Works;
            world->cover(self, n.text, .15f, 1, false);
            return Mind::Goes;
        }
        if (k == "say") {
            world->label(at() + Vec3{0, world->object(self).transform.scale.y / 2 + .8f, 0}, world->say(n.text));
            return r.time >= n.get("seconds") ? Mind::Works : Mind::Goes;
        }
        if (k == "channel")
            return tell(int(n.get("channel")), n.get("on") > 0), Mind::Works;
        if (k == "note") {
            auto& note = m.notes[n.text];
            note = n.get("add") > 0 ? note + n.get("value") : n.get("value");
            return Mind::Works;
        }
        return use(n, r, dt);
    }
    Result think(size_t i, float dt) {
        auto& n = brain.nodes[i];
        auto& r = runs[i];
        const bool fresh = r.was != Mind::Goes || r.count + 1 != count;
        if (fresh)
            r = {.ended = r.ended, .point = r.point};
        else
            r.time += dt;
        auto child = [&](size_t k) { return think(below[i][k], dt); };
        auto only = [&] { return below[i].empty() ? Mind::Works : child(0); };
        auto& k = n.kind;
        Result out = Mind::Fails;
        if (k == "first") {
            for (size_t c = 0; c < below[i].size() && out == Mind::Fails; c++)
                out = child(c);
        } else if (k == "steps") {
            out = Mind::Works;
            while (r.at < below[i].size() && (out = child(r.at)) == Mind::Works)
                r.at++;
        } else if (k == "best") {
            std::vector<std::pair<float, size_t>> order;
            for (size_t c = 0; c < below[i].size(); c++) {
                auto& other = runs[below[i][c]];
                const bool on = other.was == Mind::Goes && other.count + 1 == count;
                order.push_back({score(below[i][c]) + (on ? .1f : 0), c}); // It does not change its mind for a little.
            }
            std::stable_sort(order.begin(), order.end(), [](auto& a, auto& b) { return a.first > b.first; });
            for (size_t c = 0; c < order.size() && out == Mind::Fails; c++)
                if (order[c].first > 0)
                    out = child(order[c].second);
        } else if (k == "random") {
            if (!below[i].empty()) {
                if (fresh)
                    r.at = random() % below[i].size();
                out = child(r.at);
            }
        } else if (k == "together") {
            for (size_t c = 0; c < below[i].size(); c++)
                if (const auto one = child(c); !c)
                    out = one;
        } else if (k == "rules") {
            for (size_t c = 0; c < below[i].size(); c++)
                child(c);
            out = Mind::Goes;
        } else if (k == "when") { // has: it was true. left: it does its children. point: how often it did.
            Run asked;
            const bool now = holds(n, asked, true) != (n.get("not") > 0);
            if (now && !r.has && r.left <= 0 && (n.get("times") <= 0 || float(r.point) < n.get("times")))
                r.left = 1, r.at = 0, r.point++;
            r.has = now;
            if (r.left > 0) {
                while (r.at < below[i].size() && child(r.at) != Mind::Goes)
                    r.at++;
                if (r.at >= below[i].size())
                    r.left = 0;
            }
            out = Mind::Goes;
        } else if (k == "if") {
            if (holds(n, r, fresh) != (n.get("not") > 0))
                out = only();
        } else if (k == "score") {
            out = only(), r.ended = all->now;
        } else if (k == "repeat") {
            out = Mind::Goes;
            if (only() != Mind::Goes && ++r.at >= size_t(n.values[0]) && n.values[0] > 0)
                out = Mind::Works;
        } else if (k == "pause") {
            if (!fresh || all->now - r.ended >= n.values[0]) {
                out = only();
                if (out != Mind::Goes)
                    r.ended = all->now;
            }
        } else if (k == "limit")
            out = r.time >= n.values[0] ? Mind::Works : only();
        else if (k == "try")
            out = only() == Mind::Goes ? Mind::Goes : Mind::Works;
        else {
            out = task(n, r, dt);
            if (out == Mind::Goes)
                doing = Brain::kind(k).title;
        }
        r.count = count, r.was = out;
        return out;
    }
    void update(float dt) override {
        shine -= dt;
        if (world->hidden().contains(self))
            return;
        owed += dt;
        // Far away it thinks and walks only in each fourth step.
        if (steps++; far > 0 && world->walker() && Behaviour::away() > far && (steps + self) % 4)
            return;
        count++, moved = false, doing.clear();
        const float span = std::exchange(owed, 0.f);
        think(0, span);
        if (used && usedAt != count) // Something took it away from there.
            tell(std::exchange(used, 0), false);
        if (!moved && !rules)
            legs.rest(*world, self);
        auto& m = mind();
        if (rules && std::ranges::any_of(world->object(self).components, [](auto& c) { return c.type == "Brain"; }))
            return; // AQUA shows that one.
        m.nodes.resize(places.size());
        for (size_t k = 0; k < places.size(); k++)
            m.nodes[k] = runs[places[k]].count == count ? runs[places[k]].was : Mind::No;
        if (shows)
            world->label(at() + Vec3{0, world->object(self).transform.scale.y / 2 + .3f, 0}, doing, {.8f, .9f, 1}, 16);
    }
};
} // namespace
std::vector<ComponentType> mindTypes() {
    using Needs = ComponentType::Needs;
    return {{"Team", "Whose side it is on. Characters with Senses hunt those of other teams. The player is of team 1, when no Team says something else.",
             {{"team", 2, 0, 16, true, "1: that of the player. 0: nobody's foe"}, {"who", 0, 0, 1, true, "Whose team it is", "This object\0The player\0"}},
             Needs::Nothing, makeBehaviour<Team>},
            {"Senses", "Sees and hears foes: the player and all of other teams. It remembers where they were, and tells its friends. For a Brain. Without a Team, it is of team 2.",
             {{"sees", 16, .1f, 1000, false, "Meters"},
              {"angle", 120, 1, 360, false, "Degrees that it sees from side to side"},
              {"near", 2, 0, 100, false, "Meters that it also feels behind it"},
              {"notice", .5f, 0, 30, false, "Seconds until it is sure. Longer for one far away"},
              {"forget", 12, .1f, 3600, false, "Seconds that it remembers one that it does not see"},
              {"hears", 1, 0, 1, true, "It hears noises"},
              {"tells", 15, 0, 1000, false, "Meters. Friends as near as this know what it sees. 0: it tells nobody"},
              {"channel", 0, 0, 64, true, "On while it knows of a foe. 0: none"},
              {"marks", 0, 0, 1, true, "A ? over it for something odd, and a ! for a foe"}},
             Needs::Nothing, makeBehaviour<Senses>},
            {"Brain", "Decides what a character does, with the tree of a .brain file. Tools > Brain edits it. Add Senses, so that it knows what is around it.",
             {{"far", 60, 0, 100000, false, "Farther than this from the player, it thinks four times less often. 0: never less"}, {"shows", 0, 0, 1, true, "What it does shows over it"}},
             Needs::Still, makeBehaviour<Thinker>, ".brain", false, false, true},
            {"Rules", "What happens in this level, without code: when something becomes true, it does things. A .brain file that begins with Rules. Tools > Brain edits it.",
             {}, Needs::Nothing, makeBehaviour<Thinker>, ".brain"},
            {"Spot", "A place where a character with a Brain does something: a bench, a bar, a workbench. One at a time. It looks along the blue axis of this object.",
             {{"low", 4, 0, 3600, false, "Seconds that it stays, at least"}, {"high", 9, 0, 3600, false, "Seconds that it stays, at most"}, {"channel", 0, 0, 64, true, "On while somebody uses it. 0: none"}},
             Needs::Nothing, makeBehaviour<Spot>, "", true}};
}
} // namespace engine
