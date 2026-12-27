#include "internal.hpp"
#include <engine/log.hpp>
#include <engine/match.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <tinyexr/deps/miniz/miniz.h>
#include <bit>
#include <cstring>
#include <deque>
#include <random>
namespace engine {
namespace {
constexpr uint32_t magic = 0x31515541; // "AUQ1". Another number when the packets change.
constexpr size_t packet = 1200, piece = 1100, window = 48; // Bytes that every network takes in one packet, and pieces of the state on their way.
constexpr double patience = 10;                            // Seconds without a word.
enum class Kind : uint8_t { Join, No, State, Turns, Say, Bye, Find, Here };
struct Out {
    std::vector<uint8_t> bytes;
    template <class T> Out& put(const T& v) {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        const auto at = bytes.size();
        bytes.resize(at + sizeof(T)), std::memcpy(bytes.data() + at, &v, sizeof(T));
        return *this;
    }
    Out& put(const std::string& s) {
        const auto n = uint8_t(std::min<size_t>(s.size(), 255));
        put(n), bytes.insert(bytes.end(), s.begin(), s.begin() + n);
        return *this;
    }
};
struct In { // From the network: each read is checked.
    std::span<const uint8_t> bytes;
    struct Bad {};
    template <class T> T get() {
        T v;
        if (bytes.size() < sizeof(T))
            throw Bad();
        std::memcpy(&v, bytes.data(), sizeof(T)), bytes = bytes.subspan(sizeof(T));
        return v;
    }
    std::string text() {
        const size_t n = get<uint8_t>();
        if (bytes.size() < n)
            throw Bad();
        std::string s(reinterpret_cast<const char*>(bytes.data()), n);
        bytes = bytes.subspan(n);
        return s;
    }
    float number(float low, float high) {
        const float v = get<float>();
        if (!std::isfinite(v))
            throw Bad();
        return std::clamp(v, low, high);
    }
};
void put(Out& o, const PlayMoment& m) { o.put(int8_t(std::lround(m.side * 127))).put(int8_t(std::lround(m.ahead * 127))).put(m.yaw).put(m.pitch).put(m.keys); }
PlayMoment moment(In& in) {
    PlayMoment m;
    m.side = std::max(-1.f, in.get<int8_t>() / 127.f), m.ahead = std::max(-1.f, in.get<int8_t>() / 127.f);
    m.yaw = in.number(-1e5f, 1e5f), m.pitch = in.number(-1.6f, 1.6f), m.keys = in.get<uint16_t>();
    return m;
}
PlayMoment rounded(PlayMoment m) { // As the others get it.
    m.side = float(std::lround(std::clamp(m.side, -1.f, 1.f) * 127)) / 127.f, m.ahead = float(std::lround(std::clamp(m.ahead, -1.f, 1.f) * 127)) / 127.f;
    return m;
}
void put(Out& o, const ScreenTouch& t) { o.put(uint32_t(t.object)).put(uint8_t(t.place)).put(uint8_t(std::min(t.clicks, 255))).put(t.value).put(uint8_t(t.open | t.closed << 1)).put(t.typed); }
ScreenTouch touchOf(In& in) {
    ScreenTouch t;
    t.object = in.get<uint32_t>(), t.place = in.get<uint8_t>(), t.clicks = in.get<uint8_t>(), t.value = in.number(-1e9f, 1e9f);
    const auto how = in.get<uint8_t>();
    t.open = how & 1, t.closed = how & 2, t.typed = in.text();
    return t;
}
using Bytes = std::vector<uint8_t>;
using Address = sockaddr_in6; // An IPv4 address is in it as ::ffff:a.b.c.d.
Address mapped(uint32_t ip, uint16_t port) {
    Address a{};
    a.sin6_family = AF_INET6, a.sin6_port = htons(port), a.sin6_addr.s6_addr[10] = a.sin6_addr.s6_addr[11] = 0xff;
    ip = htonl(ip), std::memcpy(a.sin6_addr.s6_addr + 12, &ip, 4);
    return a;
}
std::string textOf(const Address& a) {
    char text[64]{};
    if (IN6_IS_ADDR_V4MAPPED(&a.sin6_addr))
        inet_ntop(AF_INET, a.sin6_addr.s6_addr + 12, text, sizeof(text));
    else
        getnameinfo(reinterpret_cast<const sockaddr*>(&a), sizeof(a), text, sizeof(text), nullptr, 0, NI_NUMERICHOST); // With the %3 of an address in the own network.
    return text;
}
class Socket { // For IPv4 and IPv6.
    SOCKET s = INVALID_SOCKET;
    struct Late {
        double at;
        Address to;
        Bytes bytes;
    };
    std::vector<Late> late; // For Trouble.
    std::minstd_rand random{7};

  public:
    Match::Trouble trouble;
    double now = 0;
    explicit Socket(uint16_t port) { // 0: any that is free.
        static const int ready = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d); }();
        s = ready ? INVALID_SOCKET : ::socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET)
            throw std::runtime_error("This computer has no network");
        Address a{}; // All of this computer.
        a.sin6_family = AF_INET6, a.sin6_port = htons(port);
        u_long yes = 1;
        BOOL off = FALSE;
        DWORD none = 0;
        int room = 1 << 20;
        setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<char*>(&off), sizeof(off));
        ioctlsocket(s, FIONBIO, &yes), setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char*>(&yes), sizeof(int)), setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<char*>(&room), sizeof(room));
        WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof(off), nullptr, 0, &none, nullptr, nullptr); // A side that is gone gives no errors here.
        if (::bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a))) {
            closesocket(s);
            throw std::runtime_error(std::format("Another program uses the network port {}", port));
        }
    }
    ~Socket() { closesocket(s); }
    Socket(const Socket&) = delete;
    std::string address(Address to) const { // Its own one, on the way to there. Connecting sends nothing.
        int size = sizeof(to);
        if (connect(s, reinterpret_cast<sockaddr*>(&to), sizeof(to)) || getsockname(s, reinterpret_cast<sockaddr*>(&to), &size))
            return {};
        return textOf(to);
    }
    void send(const Address& to, Bytes bytes) {
        auto part = [&] { return float(random() % 10000) / 10000; };
        if (trouble.loss > 0 && part() < trouble.loss)
            return;
        if (trouble.delay > 0 || trouble.vary > 0)
            return void(late.push_back({now + trouble.delay + trouble.vary * part(), to, std::move(bytes)}));
        sendto(s, reinterpret_cast<const char*>(bytes.data()), int(bytes.size()), 0, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    }
    void flush() {
        std::erase_if(late, [&](auto& l) {
            if (l.at > now)
                return false;
            sendto(s, reinterpret_cast<const char*>(l.bytes.data()), int(l.bytes.size()), 0, reinterpret_cast<const sockaddr*>(&l.to), sizeof(l.to));
            return true;
        });
    }
    template <class F> void receive(F each) { // each(from, in, kind)
        char bytes[2048];
        for (int i = 0; i < 4096; i++) { // A flood must not stop the game.
            Address from{};
            int size = sizeof(from);
            const int n = recvfrom(s, bytes, sizeof(bytes), 0, reinterpret_cast<sockaddr*>(&from), &size);
            if (n < 0)
                return;
            try {
                In in{{reinterpret_cast<const uint8_t*>(bytes), size_t(n)}};
                if (in.get<uint32_t>() == magic)
                    each(from, in, in.get<Kind>());
            } catch (const In::Bad&) { // Not from this program, or damaged.
            }
        }
    }
};
bool same(const Address& a, const Address& b) { return IN6_ADDR_EQUAL(&a.sin6_addr, &b.sin6_addr) && a.sin6_port == b.sin6_port; }
std::string nameOf(const Address& a) { return std::format("{}{}{}:{}", IN6_IS_ADDR_V4MAPPED(&a.sin6_addr) ? "" : "[", textOf(a), IN6_IS_ADDR_V4MAPPED(&a.sin6_addr) ? "" : "]", ntohs(a.sin6_port)); }
Out message(Kind kind) { return Out{}.put(magic).put(kind); }
bool after(uint16_t a, uint16_t b) { return int16_t(uint16_t(a - b)) > 0; } // Numbers begin again after 65535.
constexpr uint16_t edges = PlayMoment::Jump | PlayMoment::Skip;
} // namespace
struct Match::Data {
    std::string game{}, name{}, problem{};
    bool host = false;
    size_t seats = 0, number = 0;
    double now = 0;
    std::optional<Socket> socket;
    uint32_t epoch = 0; // Of the state. 0: none yet.
    // The state on its way, packed.
    Bytes packed;
    std::deque<PlayTurn> turns; // The host: those that a guest may not have. A guest: those to play.
    uint32_t first = 0;         // The number of turns[0].
    uint32_t played = 0;        // Turns that this side played, for check.
    std::map<uint32_t, uint64_t> sums;
    // The host.
    struct Guest {
        Address at{};
        uint64_t token = 0;
        double heard = 0, stateSent = -1;
        bool fresh = true; // It waits for state().
        uint32_t got = 0;  // Turns that it has.
        size_t pieces = 0; // Of the state that it has.
        std::deque<std::pair<uint16_t, PlayMoment>> queue; // With their numbers.
        uint16_t last = 0, used = 0, touched = 0; // Numbers of its newest moment, of the one that counted last, and of its next touch.
        PlayMoment now{};
    };
    std::array<std::optional<Guest>, 3> guests;
    std::vector<ScreenTouch> touches; // Of the guests, for the next turn.
    bool waits = false;
    double repaired = -100, wait = 5;
    // A guest.
    std::vector<Address> ways; // A name can have more than one address. Each is asked until one answers.
    size_t way = 0;
    Address to{};
    uint64_t token = 0;
    double heard = 0, asked = -100, told = -100;
    std::vector<bool> have;
    size_t pieces = 0;
    bool fresh = false;
    std::deque<PlayMoment> mine; // From number `mineFirst`: not in a turn yet, as far as this side knows.
    uint16_t mineFirst = 1, touchFirst = 0;
    std::deque<ScreenTouch> mineTouches;
    size_t others = 1;
    std::optional<std::pair<uint32_t, uint64_t>> sum;
    size_t received() const { return first + turns.size(); }

    void reset() { turns.clear(), first = played = 0, sums.clear(), sum.reset(); }
    // --- The host.
    size_t count() const { return size_t(std::ranges::count_if(guests, [](auto& g) { return bool(g); })); }
    void lose(size_t i, const char* why) {
        info("match", "Player {} left: {}", i + 2, why);
        guests[i].reset();
    }
    void hear(const Address& from, In& in, Kind kind) {
        if (kind == Kind::Find) {
            if (in.text() == game)
                socket->send(from, message(Kind::Here).put(game).put(name).put(uint8_t(count() + 1)).put(uint8_t(seats + 1)).bytes);
            return;
        }
        if (kind == Kind::Join) {
            const auto id = in.get<uint64_t>();
            if (std::ranges::any_of(guests, [&](auto& g) { return g && g->token == id; }))
                return; // It asks again until the state comes.
            const auto place = std::ranges::find_if(guests.begin(), guests.begin() + ptrdiff_t(seats), [](auto& g) { return !g; });
            const auto theirs = in.text();
            if (theirs != game || place == guests.begin() + ptrdiff_t(seats))
                return socket->send(from, message(Kind::No).put(id).put(std::string(theirs != game ? "The host has another version of the game" : "The game is full")).bytes);
            place->emplace(Guest{.at = from, .token = id, .heard = now});
            waits = true;
            info("match", "Player {} joins from {}", place - guests.begin() + 2, nameOf(from));
            return;
        }
        const auto id = in.get<uint64_t>();
        for (size_t i = 0; i < guests.size(); i++) {
            auto& g = guests[i];
            if (!g || g->token != id || !same(g->at, from))
                continue;
            g->heard = now;
            if (kind == Kind::Bye)
                return lose(i, "it ended");
            if (kind != Kind::Say || in.get<uint32_t>() != epoch)
                return;
            const auto got = in.get<uint32_t>(), have = in.get<uint32_t>();
            if (got > received() || have > (packed.size() + piece - 1) / piece)
                return;
            if (have > g->pieces)
                g->pieces = have, g->stateSent = -1;
            g->got = std::max(g->got, got);
            const auto at = in.get<uint32_t>();
            const auto theirs = in.get<uint64_t>();
            if (auto it = sums.find(at); at && it != sums.end() && it->second != theirs && !waits && now - repaired > wait) {
                warn("match", "The game of player {} is not the same after {} steps. All begin again from the host.", i + 2, at);
                waits = true, repaired = now, wait = std::min(wait * 2, 120.); // Not again and again, when it does not help.
            }
            auto n = in.get<uint16_t>();
            for (int k = in.get<uint8_t>(); k > 0; k--, n++) {
                auto m = moment(in);
                if (after(n, g->last))
                    g->queue.push_back({n, m}), g->last = n;
            }
            n = in.get<uint16_t>();
            for (int k = in.get<uint8_t>(); k > 0; k--, n++) {
                auto t = touchOf(in);
                if (n == g->touched)
                    touches.push_back(std::move(t)), g->touched++;
            }
            return;
        }
        if (kind == Kind::Say) // Of an earlier game at this port.
            socket->send(from, message(Kind::Bye).put(id).bytes);
    }
    void sendState(Guest& g) {
        const size_t all = (packed.size() + piece - 1) / piece;
        if (g.pieces >= all || (g.stateSent >= 0 && now - g.stateSent < .15))
            return;
        g.stateSent = now;
        for (size_t i = g.pieces; i < std::min(all, g.pieces + window); i++) {
            auto o = message(Kind::State).put(g.token).put(epoch).put(uint8_t(seat(g) + 1)).put(uint32_t(packed.size())).put(uint32_t(i));
            o.bytes.insert(o.bytes.end(), packed.begin() + ptrdiff_t(i * piece), packed.begin() + ptrdiff_t(std::min(packed.size(), (i + 1) * piece)));
            socket->send(g.at, std::move(o.bytes));
        }
    }
    size_t seat(const Guest& g) const { return size_t(std::ranges::find_if(guests, [&](auto& o) { return o && &*o == &g; }) - guests.begin()); }
    void sendTurns(Guest& g) {
        size_t at = std::max(g.got, first);
        for (int k = 0; k < 3 && at < received(); k++) {
            auto o = message(Kind::Turns).put(g.token).put(epoch).put(g.touched).put(uint8_t(count() + 1)).put(uint32_t(at));
            PlayTurn before;
            while (at < received()) {
                auto& t = turns[at - first];
                Out one;
                uint8_t changed = 0;
                for (size_t i = 0; i < t.who.size(); i++)
                    changed |= uint8_t(!(t.who[i] == before.who[i])) << i;
                one.put(changed).put(uint8_t(t.touches.size()));
                for (size_t i = 0; i < t.who.size(); i++)
                    if (changed >> i & 1)
                        put(one, t.who[i]);
                one.put(t.used[seat(g) + 1]);
                for (auto& s : t.touches)
                    put(one, s);
                if (o.bytes.size() + one.bytes.size() > packet && o.bytes.size() > 32) // One alone always goes.
                    break;
                o.bytes.insert(o.bytes.end(), one.bytes.begin(), one.bytes.end()), before = t, at++;
            }
            socket->send(g.at, std::move(o.bytes));
        }
    }
    // --- A guest.
    void listen(const Address& from, In& in, Kind kind) {
        if ((epoch ? !same(from, to) : std::ranges::none_of(ways, [&](auto& w) { return same(from, w); })) || in.get<uint64_t>() != token)
            return;
        heard = now, to = from;
        if (kind == Kind::No)
            problem = in.text();
        else if (kind == Kind::Bye)
            problem = "The host ended the game";
        else if (kind == Kind::State) {
            const auto e = in.get<uint32_t>();
            const size_t seat = in.get<uint8_t>(), size = in.get<uint32_t>(), i = in.get<uint32_t>(), all = (size + piece - 1) / piece;
            if (seat < 1 || seat > 3 || size == 0 || size > 1 << 26 || i >= all || in.bytes.size() != std::min(piece, size - i * piece) || int32_t(e - epoch) < 0)
                return;
            if (e != epoch) // The host began anew.
                epoch = e, number = seat, packed.assign(size, 0), have.assign(all, false), pieces = 0, fresh = false, reset(), mine.clear(), mineFirst = 1, mineTouches.clear(), touchFirst = 0;
            if (packed.size() != size || have[i])
                return;
            std::ranges::copy(in.bytes, packed.begin() + ptrdiff_t(i * piece));
            have[i] = true;
            while (pieces < all && have[pieces])
                pieces++;
            fresh = pieces == all;
        } else if (kind == Kind::Turns && in.get<uint32_t>() == epoch) {
            const auto touched = in.get<uint16_t>();
            while (!mineTouches.empty() && after(touched, touchFirst))
                mineTouches.pop_front(), touchFirst++;
            others = in.get<uint8_t>();
            PlayTurn t;
            for (size_t at = in.get<uint32_t>(); !in.bytes.empty(); at++) {
                const auto changed = in.get<uint8_t>(), n = in.get<uint8_t>();
                for (size_t i = 0; i < t.who.size(); i++)
                    if (changed >> i & 1)
                        t.who[i] = moment(in);
                t.used[number] = in.get<uint16_t>(), t.touches.clear();
                for (int k = 0; k < n; k++)
                    t.touches.push_back(touchOf(in));
                if (at == received() && turns.size() < 36000)
                    turns.push_back(t);
            }
        }
    }
    void tell() {
        auto o = message(Kind::Say).put(token).put(epoch).put(uint32_t(received())).put(uint32_t(pieces)).put(sum ? sum->first : 0u).put(sum ? sum->second : uint64_t(0));
        const size_t n = std::min<size_t>(mine.size(), 24), from = mine.size() - n;
        o.put(uint16_t(mineFirst + from)).put(uint8_t(n));
        for (size_t i = from; i < mine.size(); i++)
            put(o, mine[i]);
        Out all;
        uint8_t k = 0;
        for (; k < std::min<size_t>(mineTouches.size(), 200); k++) {
            Out one;
            put(one, mineTouches[k]);
            if (k && o.bytes.size() + all.bytes.size() + one.bytes.size() > packet)
                break;
            all.bytes.insert(all.bytes.end(), one.bytes.begin(), one.bytes.end());
        }
        o.put(touchFirst).put(k), o.bytes.insert(o.bytes.end(), all.bytes.begin(), all.bytes.end());
        socket->send(to, std::move(o.bytes)), told = now;
    }
};
static void sameNumbers() { _set_FMA3_enable(0); } // Else sin and cos end in other digits on another processor.
Match::Match(std::string game, std::string name, size_t seats, uint16_t at) : data(new Data{.game = std::move(game), .name = std::move(name), .host = true, .seats = std::min<size_t>(seats, 3)}) {
    sameNumbers();
    data->socket.emplace(at);
}
Match::Match(std::string game, const std::string& address) : data(new Data{.game = std::move(game), .host = false}) {
    sameNumbers();
    data->socket.emplace(uint16_t(0));
    // name, name:port, an IPv6 address, or [IPv6 address]:port.
    const auto colon = address.rfind(':'), close = address.starts_with('[') ? address.find(']') : std::string::npos;
    const bool ported = close != std::string::npos ? colon == close + 1 : colon != std::string::npos && address.find(':') == colon;
    const auto name = close != std::string::npos ? address.substr(1, close - 1) : address.substr(0, ported ? colon : std::string::npos), service = ported ? address.substr(colon + 1) : std::to_string(port);
    addrinfo want{}, *found = nullptr;
    want.ai_family = AF_INET6, want.ai_socktype = SOCK_DGRAM, want.ai_flags = AI_V4MAPPED | AI_ALL;
    if (!name.empty() && !getaddrinfo(name.c_str(), service.c_str(), &want, &found))
        for (auto* a = found; a; a = a->ai_next)
            if (a->ai_family == AF_INET6 && a->ai_addrlen >= sizeof(Address))
                std::memcpy(&data->ways.emplace_back(), a->ai_addr, sizeof(Address));
    if (found)
        freeaddrinfo(found);
    if (data->ways.empty())
        throw std::runtime_error("There is no computer with the address " + address);
    data->to = data->ways[0];
    std::random_device chance;
    data->token = uint64_t(chance()) << 32 | chance();
}
Match::~Match() {
    auto& d = *data;
    d.socket->trouble = {};
    for (int i = 0; i < 3; i++) // One can get lost.
        if (!d.host)
            d.socket->send(d.to, message(Kind::Bye).put(d.token).bytes);
        else
            for (auto& g : d.guests)
                if (g)
                    d.socket->send(g->at, message(Kind::Bye).put(g->token).bytes);
}
void Match::trouble(const Trouble& t) { data->socket->trouble = t; }
bool Match::hosts() const { return data->host; }
size_t Match::number() const { return data->number; }
size_t Match::players() const { return data->host ? data->count() + 1 : data->others; }
std::string Match::problem() const { return data->problem; }
void Match::update(double now) {
    auto& d = *data;
    if (d.now == 0)
        d.heard = now;
    d.now = d.socket->now = now, d.socket->flush();
    d.socket->receive([&](auto& from, In& in, Kind kind) { d.host ? d.hear(from, in, kind) : d.listen(from, in, kind); });
    if (d.host) {
        for (size_t i = 0; i < d.guests.size(); i++)
            if (auto& g = d.guests[i]; g && now - g->heard > patience)
                d.lose(i, "no word from it");
            else if (g && !g->fresh)
                d.sendState(*g);
        return;
    }
    if (d.problem.empty() && now - d.heard > patience)
        d.problem = d.epoch ? "The host does not answer any more" : "No game answers at this address";
    if (d.epoch == 0 && now - d.asked > .5)
        d.asked = now, d.to = d.ways[d.way++ % d.ways.size()], d.socket->send(d.to, message(Kind::Join).put(d.token).put(d.game).bytes);
    if (d.epoch && now - d.told > .05) // Also while this side loads, or has no steps.
        d.tell();
}
bool Match::somebodyWaits() const { return data->waits; }
void Match::state(const std::string& text) {
    auto& d = *data;
    mz_ulong size = mz_compressBound(mz_ulong(text.size()));
    d.packed.resize(size + 4);
    const auto whole = uint32_t(text.size());
    std::memcpy(d.packed.data(), &whole, 4);
    if (mz_compress2(d.packed.data() + 4, &size, reinterpret_cast<const uint8_t*>(text.data()), mz_ulong(text.size()), 6) != MZ_OK)
        throw std::runtime_error("The game is too large to send");
    d.packed.resize(size + 4);
    d.epoch++, d.waits = false, d.reset(), d.touches.clear();
    for (auto& g : d.guests)
        if (g) {
            Data::Guest anew{.at = g->at, .token = g->token, .heard = g->heard};
            anew.fresh = false, *g = std::move(anew);
        }
}
PlayTurn Match::turn(const PlayMoment& mine, std::vector<ScreenTouch> touches) {
    auto& d = *data;
    PlayTurn t{.touches = std::move(touches)};
    t.who[0] = rounded(mine);
    while (!d.touches.empty() && t.touches.size() < 100)
        t.touches.push_back(std::move(d.touches.front())), d.touches.erase(d.touches.begin());
    for (size_t i = 0; i < d.guests.size(); i++) {
        auto& g = d.guests[i];
        if (!g)
            continue;
        g->now.keys &= uint16_t(~edges);
        // Two wait for a packet that comes late. More would only make this player slower.
        for (bool more = !g->queue.empty(); more; more = g->queue.size() > 3) {
            const auto edge = uint16_t(g->now.keys & edges);
            std::tie(g->used, g->now) = g->queue.front(), g->now.keys |= edge, g->queue.pop_front();
        }
        t.who[i + 1] = g->now, t.used[i + 1] = g->used;
    }
    d.turns.push_back(t), d.played++;
    uint32_t have = d.first + uint32_t(d.turns.size());
    for (auto& g : d.guests)
        if (g && !g->fresh)
            have = std::min(have, g->got), d.sendTurns(*g);
    while (d.first < have)
        d.turns.pop_front(), d.first++;
    return t;
}
std::optional<std::string> Match::begin() {
    auto& d = *data;
    if (!std::exchange(d.fresh, false))
        return {};
    uint32_t whole = 0;
    if (d.packed.size() < 4 || (std::memcpy(&whole, d.packed.data(), 4), whole > 1u << 28))
        throw std::runtime_error("The host sent something else");
    std::string text(whole, 0);
    mz_ulong size = whole;
    if (mz_uncompress(reinterpret_cast<uint8_t*>(text.data()), &size, d.packed.data() + 4, mz_ulong(d.packed.size() - 4)) != MZ_OK || size != whole)
        throw std::runtime_error("The host sent something else");
    return text;
}
void Match::say(const PlayMoment& mine, std::vector<ScreenTouch> touches) {
    auto& d = *data;
    if (!d.epoch)
        return;
    d.mine.push_back(rounded(mine));
    if (d.mine.size() > 600) // The line is dead.
        d.mine.pop_front(), d.mineFirst++;
    std::ranges::move(touches, std::back_inserter(d.mineTouches));
    d.tell();
}
std::optional<PlayTurn> Match::next() {
    auto& d = *data;
    if (d.turns.empty() || d.fresh)
        return {};
    auto t = std::move(d.turns.front());
    d.turns.pop_front(), d.first++, d.played++;
    while (!d.mine.empty() && !after(d.mineFirst, t.used[d.number]))
        d.mine.pop_front(), d.mineFirst++;
    return t;
}
size_t Match::ready() const { return data->turns.size(); }
std::vector<PlayMoment> Match::unused() const { return {data->mine.begin(), data->mine.end()}; }
void Match::check(uint64_t sum) {
    auto& d = *data;
    if (!d.host)
        return void(d.sum = {d.played, sum});
    d.sums[d.played] = sum;
    while (d.sums.size() > 60)
        d.sums.erase(d.sums.begin());
}
std::string localAddress() {
    try {
        const auto four = Socket(0).address(mapped(0xc0000201, 9)); // Addresses for examples, which nobody has.
        Address away{};
        away.sin6_family = AF_INET6, away.sin6_port = htons(9), inet_pton(AF_INET6, "2001:db8::1", &away.sin6_addr);
        const auto six = Socket(0).address(away);
        return four + (four.empty() || six.empty() ? "" : ", ") + six;
    } catch (const std::exception&) {
        return {};
    }
}
uint64_t sumOf(const Physics& physics, const Components& parts) {
    uint64_t sum = 14695981039346656037ull; // FNV-1a.
    auto add = [&](uint32_t v) { sum = (sum ^ v) * 1099511628211ull; };
    std::vector<Matrix> places;
    physics.matrices(places);
    for (auto& m : places)
        for (int i = 12; i < 15; i++)
            add(std::bit_cast<uint32_t>(m.m[i]));
    for (auto& [name, value] : parts.kept())
        if (!name.starts_with("setting."))
            add(std::bit_cast<uint32_t>(value));
    return sum;
}
struct MatchFinder::Data {
    std::string game;
    Socket socket{0};
    double asked = -100;
    struct One {
        Found found;
        double heard;
    };
    std::map<std::string, One> all;
};
MatchFinder::MatchFinder(std::string game) : data(new Data{.game = std::move(game)}) {}
MatchFinder::~MatchFinder() = default;
void MatchFinder::update(double now) {
    auto& d = *data;
    d.socket.receive([&](auto& from, In& in, Kind kind) {
        if (kind != Kind::Here || in.text() != d.game)
            return;
        Found f{in.text(), nameOf(from), in.get<uint8_t>(), in.get<uint8_t>()};
        d.all[f.address] = {f, now};
    });
    std::erase_if(d.all, [&](auto& o) { return now - o.second.heard > 4; });
    if (now - d.asked < 1)
        return;
    d.asked = now;
    for (auto where : {u_long(INADDR_BROADCAST), u_long(INADDR_LOOPBACK)}) {
        d.socket.send(mapped(uint32_t(where), Match::port), message(Kind::Find).put(d.game).bytes);
    }
}
std::vector<MatchFinder::Found> MatchFinder::found() const {
    std::vector<Found> out;
    for (auto& [address, one] : data->all)
        out.push_back(one.found);
    return out;
}
} // namespace engine
