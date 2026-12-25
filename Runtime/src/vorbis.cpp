// Reads Ogg Vorbis sound. Written from the Vorbis I specification of Xiph.Org, which is free to use.
#include "internal.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstring>
#include <stdexcept>
namespace engine {
namespace {
constexpr float turn = 3.14159265358979f;
[[noreturn]] void fail(const char* why) { throw std::runtime_error(why); }
int bitsFor(uint32_t v) { // ilog of the specification: 0 for 0, 3 for 7.
    int n = 0;
    for (; v; v >>= 1)
        n++;
    return n;
}
struct Bits { // Of one packet, the lowest bit of a byte first.
    const std::vector<unsigned char>& bytes;
    size_t at = 0;
    bool over = false; // Read past the end, which is normal in a packet of sound.
    uint32_t get(int count) {
        uint32_t v = 0;
        if (at + size_t(count) > bytes.size() * 8)
            return over = true, at = bytes.size() * 8, 0;
        for (int i = 0; i < count; i++, at++)
            v |= uint32_t(bytes[at / 8] >> (at % 8) & 1) << i;
        return v;
    }
};
struct Codebook {
    size_t dimensions = 0, entries = 0;
    std::vector<std::array<int, 2>> tree{{0, 0}}; // By bit: the next node, or -1 - entry. 0: nothing.
    std::vector<float> vectors;                   // entries * dimensions, or empty.
    std::vector<bool> full{false};
    bool put(size_t node, int depth, int entry) { // In the first free place of this depth.
        if (full[node])
            return false;
        auto shut = [&](int n) { return n < 0 || (n > 0 && full[size_t(n)]); };
        for (int side : {0, 1}) {
            int next = tree[node][size_t(side)];
            if (depth == 1 && !next) {
                tree[node][size_t(side)] = -1 - entry;
                full[node] = shut(tree[node][0]) && shut(tree[node][1]);
                return true;
            }
            if (depth == 1 || next < 0)
                continue;
            if (!next)
                next = int(tree.size()), tree[node][size_t(side)] = next, tree.push_back({0, 0}), full.push_back(false);
            if (put(size_t(next), depth - 1, entry)) {
                full[node] = shut(tree[node][0]) && shut(tree[node][1]);
                return true;
            }
        }
        return false;
    }
    explicit Codebook(Bits& in) {
        if (in.get(24) != 0x564342)
            fail("broken codebook");
        dimensions = in.get(16), entries = in.get(24);
        if (in.over || !dimensions || !entries || entries > 1u << 20)
            fail("broken codebook");
        std::vector<unsigned char> lengths(entries);
        if (in.get(1)) { // Ordered by length.
            uint32_t length = in.get(5) + 1;
            for (size_t i = 0; i < entries; length++) {
                const uint32_t many = in.get(bitsFor(uint32_t(entries - i)));
                if (in.over || many > entries - i || length > 32)
                    fail("broken codebook");
                std::fill_n(lengths.begin() + ptrdiff_t(i), many, static_cast<unsigned char>(length)), i += many;
            }
        } else {
            const bool sparse = in.get(1);
            for (auto& l : lengths)
                l = !sparse || in.get(1) ? static_cast<unsigned char>(in.get(5) + 1) : 0;
        }
        if (in.over)
            fail("broken codebook");
        const auto used = std::ranges::count_if(lengths, [](auto l) { return l > 0; });
        for (size_t i = 0; i < entries; i++)
            if (lengths[i] && !put(0, lengths[i], int(i)))
                fail("broken codebook");
        if (used == 1 && tree[0][0] < 0)
            tree[0][1] = tree[0][0];
        const uint32_t kind = in.get(4);
        if (kind > 2)
            fail("broken codebook");
        if (!kind)
            return;
        auto decimal = [&] {
            const uint32_t v = in.get(32);
            const auto whole = float(v & 0x1fffff);
            return std::ldexp(v >> 31 ? -whole : whole, int(v >> 21 & 0x3ff) - 788);
        };
        const float least = decimal(), step = decimal();
        const int width = int(in.get(4)) + 1;
        const bool sums = in.get(1);
        size_t values = entries * dimensions;
        if (values > 1u << 24)
            fail("codebook too large");
        if (kind == 1) { // The largest number whose power `dimensions` is not above the entries.
            values = 0;
            auto fits = [&](size_t n) {
                size_t power = 1;
                for (size_t i = 0; i < dimensions && power <= entries; i++)
                    power *= n;
                return power <= entries;
            };
            while (values < entries && fits(values + 1))
                values++;
        }
        if (values * size_t(width) > in.bytes.size() * 8)
            fail("broken codebook");
        std::vector<float> from(values);
        for (auto& f : from)
            f = float(in.get(width));
        vectors.resize(entries * dimensions);
        for (size_t i = 0; i < entries; i++) {
            float last = 0;
            for (size_t k = 0, divide = 1; k < dimensions; k++) {
                const float v = from[kind == 1 ? i / divide % values : i * dimensions + k] * step + least + last;
                vectors[i * dimensions + k] = v;
                if (sums)
                    last = v;
                divide = std::min(divide * values, size_t(1) << 40);
            }
        }
    }
    int read(Bits& in) const { // An entry. -1: the packet is over.
        for (int node = 0;;) {
            node = tree[size_t(node)][in.get(1)];
            if (in.over || !node)
                return in.over = true, -1;
            if (node < 0)
                return -1 - node;
        }
    }
};
struct Floor {
    struct Class {
        int dimensions = 0, subclasses = 0, master = 0;
        std::array<int, 8> books{};
    };
    std::vector<int> parts; // Class numbers.
    std::array<Class, 16> classes;
    int multiplier = 1;
    std::vector<int> x;
    std::vector<size_t> order, low, high; // By x, and the neighbors of each point among those before it.
};
struct Residue {
    uint32_t kind = 0, begin = 0, end = 0, part = 1;
    int classes = 1, book = 0;
    std::vector<std::array<int, 8>> books;
};
struct Mapping {
    std::vector<std::pair<int, int>> couples;
    std::vector<int> mux;
    std::vector<std::pair<int, int>> maps; // A floor and a residue.
};
struct Mode {
    bool large;
    int mapping;
};
// The inverse MDCT: n values from n / 2, by a complex FFT of n / 4 values.
struct Transform {
    using C = std::complex<float>;
    size_t n, m, q;
    std::vector<C> twist, after, root, work;
    std::vector<float> line, slope;
    explicit Transform(size_t n) : n(n), m(n / 2), q(n / 4), twist(q), after(q), root(q / 2 + 1), work(q), line(m), slope(m) {
        for (size_t i = 0; i < q; i++)
            twist[i] = std::polar(1.f, -turn * float(4 * i + 1) / float(4 * m)), after[i] = std::polar(1.f, -turn * float(i) / float(m));
        for (size_t i = 0; i < root.size(); i++)
            root[i] = std::polar(1.f, -2 * turn * float(i) / float(q));
        for (size_t i = 0; i < m; i++) {
            const float s = std::sin((float(i) + .5f) / float(m) * turn / 2);
            slope[i] = std::sin(turn / 2 * s * s);
        }
    }
    void run(const std::vector<float>& in, std::vector<float>& out) {
        for (size_t i = 0; i < q; i++)
            work[i] = C{in[2 * i], in[m - 1 - 2 * i]} * twist[i];
        for (size_t i = 1, j = 0; i < q; i++) {
            size_t bit = q >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            if (i < (j ^= bit))
                std::swap(work[i], work[j]);
        }
        for (size_t size = 2; size <= q; size *= 2)
            for (size_t at = 0; at < q; at += size)
                for (size_t k = 0; k < size / 2; k++) {
                    const C a = work[at + k], b = work[at + k + size / 2] * root[k * (q / size)];
                    work[at + k] = a + b, work[at + k + size / 2] = a - b;
                }
        for (size_t i = 0; i < q; i++) {
            const C v = work[i] * after[i];
            line[2 * i] = v.real(), line[m - 1 - 2 * i] = -v.imag();
        }
        out.resize(n);
        for (size_t i = 0; i < n; i++) {
            const size_t k = i + m / 2;
            out[i] = k < m ? line[k] : k < 2 * m ? -line[2 * m - 1 - k] : -line[k - 2 * m];
        }
    }
};
struct Decoder {
    uint32_t channels = 0, rate = 0;
    std::vector<Codebook> books;
    std::vector<Floor> floors;
    std::vector<Residue> residues;
    std::vector<Mapping> mappings;
    std::vector<Mode> modes;
    std::vector<Transform> sizes; // The short and the long block.
    std::vector<std::vector<float>> before; // The second half of the last block, by channel.
    std::array<float, 256> loud;
    const Codebook& book(int i) const { return books.at(size_t(i)); }
    void head(const std::vector<unsigned char>& packet) {
        Bits in{packet, 56};
        const uint32_t version = in.get(32);
        channels = in.get(8), rate = in.get(32);
        in.get(32), in.get(32), in.get(32);
        const int small = int(in.get(4)), large = int(in.get(4));
        if (in.over || version || channels < 1 || channels > 8 || small < 6 || large > 13 || small > large)
            fail("not Vorbis I sound");
        sizes.emplace_back(size_t(1) << small), sizes.emplace_back(size_t(1) << large);
        for (size_t i = 0; i < 256; i++) // floor1_inverse_dB_table: from 0.0000001 to 1.
            loud[i] = float(std::pow(10., -7 * (1 - double(i + 1) / 256)));
    }
    void setup(const std::vector<unsigned char>& packet) {
        Bits in{packet, 56};
        auto below = [&](uint32_t v, size_t count) {
            if (in.over || v >= count)
                fail("broken header");
            return int(v);
        };
        for (uint32_t i = 0, many = in.get(8) + 1; i < many; i++)
            books.emplace_back(in);
        for (uint32_t i = 0, many = in.get(6) + 1; i < many; i++)
            in.get(16);
        for (uint32_t i = 0, many = in.get(6) + 1; i < many; i++) {
            if (in.get(16) != 1)
                fail("this sound is from before 2001. Save it again");
            auto& f = floors.emplace_back();
            f.parts.resize(in.get(5));
            int most = -1;
            for (auto& p : f.parts)
                p = int(in.get(4)), most = std::max(most, p);
            for (int c = 0; c <= most; c++) {
                auto& k = f.classes[size_t(c)];
                k.dimensions = int(in.get(3)) + 1, k.subclasses = int(in.get(2));
                if (k.subclasses)
                    k.master = below(in.get(8), books.size());
                for (int s = 0; s < 1 << k.subclasses; s++)
                    k.books[size_t(s)] = below(in.get(8), books.size() + 1) - 1;
            }
            f.multiplier = int(in.get(2)) + 1;
            const int width = int(in.get(4));
            f.x = {0, 1 << width};
            for (int p : f.parts)
                for (int k = 0; k < f.classes[size_t(p)].dimensions; k++)
                    f.x.push_back(int(in.get(width)));
            f.order.resize(f.x.size()), f.low.resize(f.x.size()), f.high.resize(f.x.size());
            for (size_t k = 0; k < f.x.size(); k++) {
                f.order[k] = k, f.low[k] = 0, f.high[k] = 1;
                for (size_t j = 0; j < k; j++) {
                    if (f.x[j] < f.x[k] && f.x[j] > f.x[f.low[k]])
                        f.low[k] = j;
                    if (f.x[j] > f.x[k] && f.x[j] < f.x[f.high[k]])
                        f.high[k] = j;
                }
            }
            std::ranges::sort(f.order, {}, [&](size_t k) { return f.x[k]; });
            for (size_t k = 1; k < f.order.size(); k++)
                if (f.x[f.order[k]] == f.x[f.order[k - 1]])
                    fail("broken floor");
        }
        for (uint32_t i = 0, many = in.get(6) + 1; i < many; i++) {
            auto& r = residues.emplace_back();
            r.kind = in.get(16), r.begin = in.get(24), r.end = in.get(24), r.part = in.get(24) + 1, r.classes = int(in.get(6)) + 1;
            r.book = below(in.get(8), books.size());
            if (r.kind > 2 || r.end < r.begin)
                fail("broken residue");
            std::vector<uint32_t> cascade;
            for (int c = 0; c < r.classes; c++) {
                const uint32_t low = in.get(3);
                cascade.push_back(low | (in.get(1) ? in.get(5) << 3 : 0));
            }
            for (auto bits : cascade) {
                auto& passes = r.books.emplace_back();
                for (int p = 0; p < 8; p++) {
                    passes[size_t(p)] = bits >> p & 1 ? below(in.get(8), books.size()) : -1;
                    if (passes[size_t(p)] >= 0 && book(passes[size_t(p)]).vectors.empty())
                        fail("broken residue");
                }
            }
        }
        for (uint32_t i = 0, many = in.get(6) + 1; i < many; i++) {
            if (in.get(16))
                fail("broken mapping");
            auto& m = mappings.emplace_back();
            const uint32_t maps = in.get(1) ? in.get(4) + 1 : 1;
            if (in.get(1))
                for (uint32_t k = 0, steps = in.get(8) + 1; k < steps; k++) {
                    const int a = below(in.get(bitsFor(channels - 1)), channels), b = below(in.get(bitsFor(channels - 1)), channels);
                    if (a == b)
                        fail("broken mapping");
                    m.couples.emplace_back(a, b);
                }
            in.get(2);
            m.mux.assign(channels, 0);
            if (maps > 1)
                for (auto& c : m.mux)
                    c = below(in.get(4), maps);
            for (uint32_t k = 0; k < maps; k++) {
                in.get(8);
                const int f = below(in.get(8), floors.size());
                m.maps.emplace_back(f, below(in.get(8), residues.size()));
            }
        }
        for (uint32_t i = 0, many = in.get(6) + 1; i < many; i++) {
            const bool large = in.get(1);
            in.get(32);
            modes.push_back({large, below(in.get(8), mappings.size())});
        }
        if (!in.get(1) || in.over)
            fail("broken header");
    }
    // The curve that the rest is multiplied with. False: this channel is silent.
    bool readFloor(Bits& in, const Floor& f, std::vector<int>& y) {
        static constexpr int ranges[]{256, 128, 86, 64};
        const int range = ranges[f.multiplier - 1], width = bitsFor(uint32_t(range - 1));
        if (!in.get(1))
            return false;
        y.clear();
        y.push_back(int(in.get(width))), y.push_back(int(in.get(width)));
        for (int p : f.parts) {
            auto& c = f.classes[size_t(p)];
            int value = c.subclasses ? book(c.master).read(in) : 0;
            for (int k = 0; k < c.dimensions; k++) {
                const int b = c.books[size_t(value & ((1 << c.subclasses) - 1))];
                value >>= c.subclasses;
                y.push_back(b >= 0 ? book(b).read(in) : 0);
                if (in.over)
                    return false;
            }
        }
        return !in.over;
    }
    void drawFloor(const Floor& f, const std::vector<int>& read, std::vector<float>& out) {
        static constexpr int ranges[]{256, 128, 86, 64};
        const int range = ranges[f.multiplier - 1];
        std::vector<int> y = read;
        std::vector<bool> used(y.size(), false);
        used[0] = used[1] = true;
        auto between = [](int x0, int y0, int x1, int y1, int x) {
            const int off = std::abs(y1 - y0) * (x - x0) / (x1 - x0);
            return y1 < y0 ? y0 - off : y0 + off;
        };
        for (size_t i = 2; i < y.size(); i++) {
            const size_t a = f.low[i], b = f.high[i];
            const int guess = between(f.x[a], y[a], f.x[b], y[b], f.x[i]), value = read[i], up = range - guess, room = std::min(up, guess) * 2;
            if (!value) {
                y[i] = guess;
                continue;
            }
            used[a] = used[b] = used[i] = true;
            y[i] = value >= room ? (up > guess ? value : guess - value + up - 1) : value & 1 ? guess - (value + 1) / 2 : guess + value / 2;
        }
        const int half = int(out.size());
        int x0 = 0, y0 = y[0] * f.multiplier;
        auto level = [&](int v) { return loud[size_t(std::clamp(v, 0, 255))]; };
        for (size_t k = 1; k < f.order.size(); k++) {
            const size_t i = f.order[k];
            if (!used[i])
                continue;
            const int x1 = f.x[i], y1 = y[i] * f.multiplier, dx = x1 - x0, whole = (y1 - y0) / dx, sign = y1 < y0 ? -1 : 1, rest = std::abs(y1 - y0) - std::abs(whole) * dx;
            for (int x = x0, v = y0, error = 0; x < std::min(x1, half); x++) {
                out[size_t(x)] *= level(v);
                if ((error += rest) >= dx)
                    error -= dx, v += sign;
                v += whole;
            }
            x0 = x1, y0 = y1;
        }
        for (int x = x0; x < half; x++)
            out[size_t(x)] *= level(y0);
    }
    void readResidue(Bits& in, const Residue& r, std::vector<std::vector<float>*>& out) { // Null: silent.
        if (out.empty() || std::ranges::all_of(out, [](auto* v) { return !v; }))
            return;
        std::vector<float> joined;
        std::vector<std::vector<float>*> all = out;
        size_t half = 0;
        for (auto* v : out)
            if (v)
                half = v->size();
        if (r.kind == 2)
            joined.assign(half * out.size(), 0), all = {&joined};
        const size_t size = r.kind == 2 ? joined.size() : half, begin = std::min<size_t>(r.begin, size), end = std::min<size_t>(r.end, size), parts = (end - begin) / r.part;
        auto& words = book(r.book);
        std::vector<std::vector<int>> kinds(all.size(), std::vector<int>(parts + words.dimensions));
        for (size_t pass = 0; pass < 8 && !in.over; pass++)
            for (size_t p = 0; p < parts && !in.over;) {
                if (!pass)
                    for (size_t c = 0; c < all.size(); c++)
                        if (all[c]) {
                            int value = words.read(in);
                            for (size_t k = words.dimensions; k-- > 0 && !in.over;)
                                kinds[c][p + k] = value % r.classes, value /= r.classes;
                        }
                for (size_t k = 0; k < words.dimensions && p < parts && !in.over; k++, p++)
                    for (size_t c = 0; c < all.size(); c++) {
                        const int b = all[c] ? r.books[size_t(kinds[c][p])][pass] : -1;
                        if (b < 0)
                            continue;
                        auto& from = book(b);
                        float* to = all[c]->data() + begin + p * r.part;
                        const size_t dims = from.dimensions, steps = r.part / dims;
                        for (size_t s = 0; s < steps; s++) {
                            const int entry = from.read(in);
                            if (entry < 0)
                                break;
                            for (size_t d = 0; d < dims; d++)
                                to[r.kind == 0 ? s + d * steps : s * dims + d] += from.vectors[size_t(entry) * dims + d];
                        }
                    }
            }
        if (r.kind == 2)
            for (size_t c = 0; c < out.size(); c++)
                if (out[c])
                    for (size_t i = 0; i < half; i++)
                        (*out[c])[i] = joined[i * out.size() + c];
    }
    void sound(const std::vector<unsigned char>& packet, std::vector<short>& pcm) {
        Bits in{packet};
        if (packet.empty() || in.get(1))
            return;
        const auto number = in.get(bitsFor(uint32_t(modes.size() - 1)));
        if (in.over || number >= modes.size())
            return;
        const auto& mode = modes[number];
        auto& size = sizes[mode.large];
        const auto& map = mappings[size_t(mode.mapping)];
        bool largeBefore = false, largeAfter = false;
        if (mode.large)
            largeBefore = in.get(1), largeAfter = in.get(1);
        const size_t n = size.n, half = n / 2;
        std::vector<std::vector<int>> points(channels);
        std::vector<std::vector<float>> lines(channels, std::vector<float>(half));
        std::vector<char> speaks(channels), curved;
        for (size_t c = 0; c < channels; c++)
            speaks[c] = readFloor(in, floors[size_t(map.maps[size_t(map.mux[c])].first)], points[c]);
        curved = speaks;
        for (auto [a, b] : map.couples)
            if (speaks[size_t(a)] || speaks[size_t(b)])
                speaks[size_t(a)] = speaks[size_t(b)] = true;
        for (size_t k = 0; k < map.maps.size(); k++) {
            std::vector<std::vector<float>*> to;
            for (size_t c = 0; c < channels; c++)
                if (size_t(map.mux[c]) == k)
                    to.push_back(speaks[c] ? &lines[c] : nullptr);
            // With kind 2 all of them are in one line, also those that are silent.
            const auto& r = residues[size_t(map.maps[k].second)];
            if (!in.over)
                readResidue(in, r, to);
        }
        for (size_t k = map.couples.size(); k-- > 0;) {
            auto &a = lines[size_t(map.couples[k].first)], &b = lines[size_t(map.couples[k].second)];
            for (size_t i = 0; i < half; i++) {
                const float m = a[i], s = b[i];
                a[i] = s > 0 ? m : m > 0 ? m + s : m - s;
                b[i] = s > 0 ? (m > 0 ? m - s : m + s) : m;
            }
        }
        const size_t left = mode.large && !largeBefore ? sizes[0].m : half, right = mode.large && !largeAfter ? sizes[0].m : half;
        const auto &rise = sizes[left == half ? size_t(mode.large) : 0].slope, &fall = sizes[right == half ? size_t(mode.large) : 0].slope;
        const size_t old = before.empty() ? 0 : before[0].size(), count = old ? old / 2 + n / 4 : 0, start = pcm.size();
        pcm.resize(start + count * channels);
        before.resize(channels);
        std::vector<float> wave;
        for (size_t c = 0; c < channels; c++) {
            if (curved[c])
                drawFloor(floors[size_t(map.maps[size_t(map.mux[c])].first)], points[c], lines[c]);
            else
                std::ranges::fill(lines[c], 0.f);
            size.run(lines[c], wave);
            for (size_t i = 0; i < half; i++) {
                const ptrdiff_t up = ptrdiff_t(i) - ptrdiff_t(n / 4 - left / 2), down = ptrdiff_t(i) - ptrdiff_t(n / 4 - right / 2);
                wave[i] *= up < 0 ? 0 : up < ptrdiff_t(left) ? rise[size_t(up)] : 1;
                wave[half + i] *= down < 0 ? 1 : down < ptrdiff_t(right) ? fall[right - 1 - size_t(down)] : 0;
            }
            for (size_t i = 0; i < count; i++) { // From the middle of the last block to that of this one.
                const ptrdiff_t at = ptrdiff_t(i) + ptrdiff_t(n / 4) - ptrdiff_t(old / 2);
                const float v = (i < old ? before[c][i] : 0) + (at >= 0 && size_t(at) < half ? wave[size_t(at)] : 0);
                pcm[start + i * channels + c] = short(std::clamp(v, -1.f, 1.f) * 32767);
            }
            before[c].assign(wave.begin() + ptrdiff_t(half), wave.end());
        }
    }
};
} // namespace
VorbisSound readVorbis(std::string_view file, size_t most) {
    Decoder d;
    VorbisSound out;
    std::vector<unsigned char> packet;
    int packets = 0;
    uint32_t stream = 0;
    uint64_t length = 0;
    auto byte = [&](size_t at) { return static_cast<unsigned char>(file[at]); };
    auto number = [&](size_t at, int bytes) {
        uint64_t v = 0;
        for (int i = 0; i < bytes; i++)
            v |= uint64_t(byte(at + size_t(i))) << (8 * i);
        return v;
    };
    for (size_t at = 0; at + 27 <= file.size();) {
        if (file.substr(at, 4) != "OggS") { // Something else between two pages.
            at = file.find("OggS", at + 1);
            if (at == file.npos)
                break;
            continue;
        }
        const size_t segments = byte(at + 26);
        size_t body = at + 27 + segments;
        if (body > file.size())
            break;
        const auto serial = uint32_t(number(at + 14, 4));
        const bool begins = byte(at + 5) & 2;
        if (begins && !packets && file.substr(body, 7) == "\x01vorbis")
            stream = serial;
        const bool ours = packets || (begins && stream == serial && file.substr(body, 7) == "\x01vorbis");
        if (!(byte(at + 5) & 1))
            packet.clear();
        for (size_t s = 0; s < segments; s++) {
            const size_t size = std::min<size_t>(byte(at + 27 + s), file.size() - body);
            if (ours && serial == stream) {
                packet.insert(packet.end(), file.begin() + ptrdiff_t(body), file.begin() + ptrdiff_t(body + size));
                if (byte(at + 27 + s) < 255) {
                    if (packets < 3 && (packet.size() < 7 || packet[0] != packets * 2 + 1 || std::memcmp(packet.data() + 1, "vorbis", 6)))
                        fail("broken header");
                    if (packets == 0)
                        d.head(packet);
                    else if (packets == 2)
                        d.setup(packet);
                    else if (packets > 2)
                        d.sound(packet, out.samples);
                    packets++, packet.clear();
                    if (out.samples.size() > most)
                        fail("the sound is longer than about 19 minutes");
                }
            }
            body += size;
        }
        if (const auto end = number(at + 6, 8); ours && serial == stream && end != ~0ull)
            length = end;
        at = body;
    }
    if (packets < 4)
        fail("no Vorbis sound in this file");
    if (length < out.samples.size() / d.channels && length) // The last block is longer than the sound.
        out.samples.resize(size_t(length) * d.channels);
    out.channels = d.channels, out.rate = d.rate;
    return out;
}
} // namespace engine
