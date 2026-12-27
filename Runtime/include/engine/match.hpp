#pragma once
// Players at different computers. All of them run the same steps, and only what the players do goes over the network: the method
// is deterministic lockstep, see gafferongames.com/post/deterministic_lockstep. The host decides what happens in each step and
// never waits, so a slow line slows only its own player. Who joins gets the saved game of the host.
#include "playtest.hpp"
#include <memory>
#include <optional>
namespace engine {
class Match {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    static constexpr uint16_t port = 27045;
    struct Trouble { // For tests: a bad line, for what this side sends.
        float loss = 0;              // 0 to 1.
        double delay = 0, vary = 0; // Seconds.
    };
    // game: both sides must have the same, see Game::stamp. seats: players besides the host.
    Match(std::string game, std::string name, size_t seats, uint16_t at = port); // The host.
    Match(std::string game, const std::string& address);                         // A guest. "192.168.1.20", "192.168.1.20:27045", "::1", "[::1]:27045" or a name.
    ~Match(); // Tells the others.
    void trouble(const Trouble& t);
    bool hosts() const;
    size_t number() const;       // Of this player. 0: the host, and until the host has answered.
    size_t players() const;      // Now, with the host.
    std::string problem() const; // Why it ended. Empty: it goes on.
    void update(double now);     // Each frame, with a clock in seconds.

    // The host. somebodyWaits: give state() before the next turn(). Everybody begins again from it, the host too.
    bool somebodyWaits() const;
    void state(const std::string& text);
    PlayTurn turn(const PlayMoment& mine, std::vector<ScreenTouch> touches); // The next step, for everybody.

    // A guest.
    std::optional<std::string> begin();                             // The state, one time, when all of it is here.
    void say(const PlayMoment& mine, std::vector<ScreenTouch> touches); // Once for each step of its own clock.
    std::optional<PlayTurn> next();                                 // Nothing: it has not come yet.
    size_t ready() const;                                           // How many steps have come.
    std::vector<PlayMoment> unused() const;                         // What this player did, and no step of next() has yet.

    void check(uint64_t sum); // After each PlayRecord::rate steps: when a guest has another sum than the host, somebodyWaits.
};
std::string localAddress(); // Of this computer in its network: IPv4, IPv6 or "one, the other". Empty: it has none.
uint64_t sumOf(const Physics& physics, const Components& parts); // The places of all objects and the kept numbers.
// Looks for hosts in the same network.
class MatchFinder {
    struct Data;
    std::unique_ptr<Data> data;

  public:
    struct Found {
        std::string name, address;
        size_t players, seats; // Both with the host.
    };
    explicit MatchFinder(std::string game);
    ~MatchFinder();
    void update(double now); // Each frame.
    std::vector<Found> found() const;
};
} // namespace engine
