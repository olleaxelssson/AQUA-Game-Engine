#include <engine/typed.hpp>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <numbers>
#include <vector>
namespace engine {
namespace {
char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
std::string lower(std::string_view s) {
    std::string out(s);
    std::ranges::transform(out, out.begin(), [](char c) { return lower(c); });
    return out;
}

// From Godot, FuzzySearch (core/string/fuzzy_search.cpp), MIT, (c) 2014-present Godot Engine contributors, (c) 2007-2014 Juan Linietsky,
// Ariel Manzur. See Docs/Borrowed-code.md.
struct Span { // Both ends count. -1, -1: empty.
    int from = -1, to = -1;
    bool valid() const { return from >= 0 && to >= from; }
    bool meets(const Span& o) const { return valid() && o.valid() && to >= o.from && from <= o.to; }
    void grow(const Span& o) {
        if (!valid())
            *this = o;
        else if (o.valid())
            from = std::min(from, o.from), to = std::max(to, o.to);
    }
};
struct Run {
    int start, length;
};
struct Found { // One word of the search in the text.
    int word = -1, length = 0, matched = 0, score = 0;
    Span span;
    std::vector<Run> runs;
    int misses() const { return length - matched; }
    void add(Run r) { runs.push_back(r), matched += r.length, span.grow({r.start, r.start + r.length - 1}); }
};
struct Word {
    int index;
    std::string text;
    std::optional<Found> find(const std::string& target, size_t offset, int budget) const {
        Found f{index, int(text.size())};
        Run run{-1, 0};
        for (char c : text) {
            const size_t at = target.find(c, offset);
            if (at == target.npos) {
                if (--budget < 0)
                    return {};
                continue;
            }
            if (run.start == -1 || offset != at) {
                if (run.start != -1)
                    f.add(run);
                run = {int(at), 1};
            } else
                run.length++;
            offset = at + 1;
        }
        if (run.start != -1)
            f.add(run);
        return f;
    }
};
bool edgeOfWord(std::string_view s, int i) { return i == -1 || i == int(s.size()) || std::string_view("/\\-_. ").find(s[size_t(i)]) != std::string_view::npos; }
} // namespace
std::optional<int> searchScore(std::string_view query, std::string_view text) {
    std::vector<Word> words;
    size_t letters = 0;
    for (size_t at = 0; (at = query.find_first_not_of(' ', at)) != query.npos;) {
        const auto end = std::min(query.find(' ', at), query.size());
        words.push_back({int(words.size()), lower(query.substr(at, end - at))}), letters += end - at, at = end;
    }
    // The long ones first, as two words cannot have the same letters of the text.
    std::ranges::stable_sort(words, std::greater{}, [](auto& w) { return w.text.size(); });
    const std::string target = lower(text);
    const int folder = int(text.rfind('/')); // -1: none.
    int budget = int(std::min<size_t>(letters / 4, 2)), score = 0;
    Span all;
    std::vector<Found> found;
    for (auto& word : words) {
        Found best;
        for (size_t offset = 0;;) {
            auto f = word.find(target, offset, budget);
            if (!f)
                break;
            if (f->misses() <= budget && !(f->span.meets(all) && std::ranges::any_of(found, [&](auto& o) { return o.span.meets(f->span); }))) {
                const bool otherCase = std::ranges::any_of(f->runs, [&](Run r) { return text.substr(size_t(r.start), size_t(r.length)) != std::string_view(target).substr(size_t(r.start), size_t(r.length)); });
                f->score = -20 * f->misses() - (otherCase ? 3 : 0);
                for (auto r : f->runs) {
                    int s = r.length * r.length;
                    if (r.start > folder)
                        s *= 2;
                    if (edgeOfWord(text, r.start - 1) || edgeOfWord(text, r.start + r.length))
                        s += 4;
                    if (r.start - 1 == folder)
                        s += 4;
                    if (r.length == f->length)
                        s += 100;
                    f->score += s;
                }
                if (best.word == -1 || best.score < f->score)
                    best = *f;
            }
            if (!f->span.valid())
                break;
            offset = size_t(f->span.from) + 1;
        }
        if (best.word == -1)
            return {};
        score += best.score, budget -= best.misses(), all.grow(best.span), found.push_back(std::move(best));
    }
    if (words.empty())
        return 0;
    if (!all.valid())
        return {};
    std::ranges::sort(found, {}, &Found::word);
    std::erase_if(found, [](auto& f) { return !f.span.valid(); });
    return score + std::ranges::is_sorted(found, {}, [](auto& f) { return f.span.from; }); // A small bonus for the same order.
}
int searchCut(std::span<const int> scores) {
    if (scores.empty())
        return 0;
    double sum = 0;
    for (int s : scores)
        sum += s;
    const double mean = sum / double(scores.size());
    return int(std::ceil(std::min(30., std::lerp(mean, double(std::ranges::max(scores)), .1))));
}

namespace {
// From Godot, Expression::_get_token and _parse_expression (core/math/expression.cpp), MIT, (c) 2014-present Godot Engine contributors,
// (c) 2007-2014 Juan Linietsky, Ariel Manzur. See Docs/Borrowed-code.md.
struct Sum {
    enum Op { Number, Power, Negate, Multiply, Divide, Modulo, Add, Subtract };
    struct Node {
        Op op;
        double value = 0;
    };
    std::string_view text;
    size_t at = 0;
    void skip() {
        while (at < text.size() && text[at] <= ' ' && text[at] >= 0)
            at++;
    }
    bool take(char c) {
        skip();
        return at < text.size() && text[at] == c ? ++at : false;
    }
    std::optional<double> value() {
        if (take('(')) {
            auto v = parse();
            return v && take(')') ? v : std::nullopt;
        }
        for (auto [name, v] : {std::pair{std::string_view("PI"), std::numbers::pi}, {"TAU", 2 * std::numbers::pi}})
            if (lower(text.substr(at, name.size())) == lower(name))
                return at += name.size(), v;
        double v = 0;
        const auto [end, problem] = std::from_chars(text.data() + at, text.data() + text.size(), v);
        if (at >= text.size() || !((text[at] >= '0' && text[at] <= '9') || text[at] == '.') || problem != std::errc{})
            return {};
        return at = size_t(end - text.data()), v;
    }
    std::optional<double> parse() {
        std::vector<Node> nodes;
        for (;;) {
            if (take('-')) {
                nodes.push_back({Negate});
                continue;
            }
            if (take('+')) // It changes nothing.
                continue;
            const auto v = value();
            if (!v)
                return {};
            nodes.push_back({Number, *v});
            if (take('*'))
                nodes.push_back({at < text.size() && text[at] == '*' ? ++at, Power : Multiply});
            else if (take('/'))
                nodes.push_back({Divide});
            else if (take('%'))
                nodes.push_back({Modulo});
            else if (take('+'))
                nodes.push_back({Add});
            else if (take('-'))
                nodes.push_back({Subtract});
            else
                break;
        }
        while (nodes.size() > 1) { // The strongest operator first, and of equal ones the left one.
            constexpr int priorities[]{99, 0, 2, 3, 3, 3, 4, 4};
            const size_t next = size_t(std::ranges::min_element(nodes, {}, [&](auto& n) { return priorities[n.op]; }) - nodes.begin());
            if (nodes[next].op == Negate) {
                size_t number = next;
                while (nodes[number].op != Number)
                    number++; // The last one is always a number.
                for (size_t i = number; i-- > next;)
                    nodes[i] = {Number, -nodes[i + 1].value}, nodes.erase(nodes.begin() + std::ptrdiff_t(i) + 1);
                continue;
            }
            if (nodes[next + 1].op != Number)
                return {}; // Two operators, as in 2 ** -1.
            const double a = nodes[next - 1].value, b = nodes[next + 1].value;
            switch (nodes[next].op) {
            case Power: nodes[next - 1].value = std::pow(a, b); break;
            case Multiply: nodes[next - 1].value = a * b; break;
            case Divide: nodes[next - 1].value = a / b; break;
            case Modulo: nodes[next - 1].value = std::fmod(a, b); break;
            case Add: nodes[next - 1].value = a + b; break;
            default: nodes[next - 1].value = a - b;
            }
            nodes.erase(nodes.begin() + std::ptrdiff_t(next), nodes.begin() + std::ptrdiff_t(next) + 2);
        }
        return nodes[0].value;
    }
};
} // namespace
std::optional<double> calculate(std::string_view text) {
    if (std::ranges::count(text, '(') > 64) // Each one goes deeper.
        return {};
    Sum sum{text};
    const auto v = sum.parse();
    sum.skip();
    return v && sum.at == text.size() && std::isfinite(*v) ? v : std::nullopt;
}
} // namespace engine
