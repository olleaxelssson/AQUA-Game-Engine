#include "pictures.hpp"
#include <algorithm>
#include <climits>
#include <cmath>
#include <execution>
#include <numeric>
namespace engine {
// BC7 is a format that a GPU reads as it is: 16 bytes for each block of 4 x 4 pixels. This uses only mode 6: two colors with
// alpha, 7 bits and a shared low bit for each channel, and for each pixel one of 16 places between them. The format is in the
// Khronos Data Format Specification, chapter BPTC.
namespace {
constexpr int places[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64}; // Of 64.
int encode(const uint8_t (&px)[16][4], uint8_t* out) { // Gives the sum of the squared differences.
    float mean[4]{}, low[4], high[4];
    bool solid = true; // Alpha.
    for (auto& p : px) {
        for (int c = 0; c < 4; c++)
            mean[c] += p[c] / 16.f;
        solid &= p[3] == 255;
    }
    // The line through the colors: the direction in which they differ the most.
    float spread[4][4]{};
    for (auto& p : px)
        for (int a = 0; a < 4; a++)
            for (int b = 0; b < 4; b++)
                spread[a][b] += (p[a] - mean[a]) * (p[b] - mean[b]);
    int widest = 0;
    for (int c = 1; c < 4; c++)
        if (spread[c][c] > spread[widest][widest])
            widest = c;
    float axis[4];
    std::copy(spread[widest], spread[widest] + 4, axis);
    for (int n = 0; n < 4; n++) {
        float next[4]{}, size = 0;
        for (int a = 0; a < 4; a++) {
            for (int b = 0; b < 4; b++)
                next[a] += spread[a][b] * axis[b];
            size = std::max(size, std::abs(next[a]));
        }
        for (int a = 0; a < 4; a++)
            axis[a] = size > 0 ? next[a] / size : 0;
    }
    float square = 0, from = 0, to = 0;
    for (float a : axis)
        square += a * a;
    if (square > 0)
        for (auto& p : px) {
            float t = 0;
            for (int c = 0; c < 4; c++)
                t += (p[c] - mean[c]) * axis[c] / square;
            from = std::min(from, t), to = std::max(to, t);
        }
    for (int c = 0; c < 4; c++)
        low[c] = mean[c] + axis[c] * from, high[c] = mean[c] + axis[c] * to;
    int best = INT_MAX, ends[2][4], shared[2], at[16];
    for (int round = 0; round < 3; round++) {
        int q[2][4], bit[2], index[16], full[2][4], error = 0;
        for (int e = 0; e < 2; e++) {
            float least = INFINITY;
            for (int b = solid ? 1 : 0; b < 2; b++) { // Solid pixels stay solid: 255 needs the low bit.
                int t[4];
                float off = 0;
                for (int c = 0; c < 4; c++) {
                    const float want = (e ? high : low)[c];
                    t[c] = std::clamp(int(std::floor((want - b) / 2 + .5f)), 0, 127);
                    off += (t[c] * 2 + b - want) * (t[c] * 2 + b - want);
                }
                if (off < least)
                    least = off, bit[e] = b, std::copy(t, t + 4, q[e]);
            }
            for (int c = 0; c < 4; c++)
                full[e][c] = q[e][c] * 2 + bit[e];
        }
        int palette[16][4], way[4], length = 0;
        for (int c = 0; c < 4; c++) {
            way[c] = full[1][c] - full[0][c], length += way[c] * way[c];
            for (int k = 0; k < 16; k++)
                palette[k][c] = ((64 - places[k]) * full[0][c] + places[k] * full[1][c] + 32) >> 6;
        }
        for (int i = 0; i < 16; i++) {
            int t = 0, least = INT_MAX;
            for (int c = 0; c < 4; c++)
                t += (px[i][c] - full[0][c]) * way[c];
            const int guess = length ? std::clamp(int(float(t) / float(length) * 15 + .5f), 0, 15) : 0;
            for (int k = std::max(0, guess - 1); k <= std::min(15, guess + 1); k++) {
                int off = 0;
                for (int c = 0; c < 4; c++)
                    off += (palette[k][c] - px[i][c]) * (palette[k][c] - px[i][c]);
                if (off < least)
                    least = off, index[i] = k;
            }
            error += least;
        }
        if (error >= best)
            break;
        best = error;
        std::copy(q[0], q[0] + 8, ends[0]), std::copy(bit, bit + 2, shared), std::copy(index, index + 16, at);
        if (!error)
            break;
        // The two colors that fit these places best (least squares).
        float aa = 0, ab = 0, bb = 0, a[4]{}, b[4]{};
        for (int i = 0; i < 16; i++) {
            const float t = places[index[i]] / 64.f, s = 1 - t;
            aa += s * s, ab += s * t, bb += t * t;
            for (int c = 0; c < 4; c++)
                a[c] += s * px[i][c], b[c] += t * px[i][c];
        }
        const float d = aa * bb - ab * ab;
        if (std::abs(d) < 1e-4f)
            break;
        for (int c = 0; c < 4; c++)
            low[c] = std::clamp((a[c] * bb - b[c] * ab) / d, 0.f, 255.f), high[c] = std::clamp((b[c] * aa - a[c] * ab) / d, 0.f, 255.f);
    }
    if (at[0] > 7) { // The high bit of the first place is not stored: it must be 0.
        std::swap(ends[0], ends[1]), std::swap(shared[0], shared[1]);
        for (int& i : at)
            i = 15 - i;
    }
    uint64_t bits[2]{};
    int used = 0;
    auto put = [&](int value, int count) {
        for (int i = 0; i < count; i++, used++)
            bits[used / 64] |= uint64_t(value >> i & 1) << used % 64;
    };
    put(64, 7); // The mode.
    for (int c = 0; c < 4; c++)
        put(ends[0][c], 7), put(ends[1][c], 7);
    put(shared[0], 1), put(shared[1], 1);
    for (int i = 0; i < 16; i++)
        put(at[i], i ? 4 : 3);
    for (int i = 0; i < 16; i++)
        out[i] = uint8_t(bits[i / 8] >> i % 8 * 8);
    return best;
}
} // namespace
std::vector<uint8_t> compress(const Image& image, double* error) {
    if (image.width % 4 || image.height % 4)
        return {};
    std::vector<uint8_t> out;
    int w = image.width, h = image.height;
    for (size_t from = 0; from < image.pixels.size();) {
        const int across = (w + 3) / 4;
        const size_t at = out.size();
        std::vector<int> rows((h + 3) / 4);
        std::vector<double> off(rows.size());
        std::iota(rows.begin(), rows.end(), 0);
        out.resize(at + size_t(across) * rows.size() * 16);
        std::for_each(std::execution::par, rows.begin(), rows.end(), [&](int y) {
            for (int x = 0; x < across; x++) {
                uint8_t px[16][4];
                for (int i = 0; i < 16; i++) {
                    auto* p = &image.pixels[from + (size_t(std::min(y * 4 + i / 4, h - 1)) * w + std::min(x * 4 + i % 4, w - 1)) * 4];
                    std::copy(p, p + 4, px[i]);
                }
                off[size_t(y)] += encode(px, &out[at + (size_t(y) * across + x) * 16]);
            }
        });
        if (error && !from)
            *error = std::accumulate(off.begin(), off.end(), 0.) / (4. * w * h);
        from += size_t(w) * h * 4, w = std::max(1, w / 2), h = std::max(1, h / 2);
    }
    return out;
}
// BC5: for each of the two channels its highest and lowest value in a block, and for each pixel one of 8 places between them.
std::vector<uint8_t> compressTwo(const Image& image) {
    std::vector<uint8_t> out;
    int w = image.width, h = image.height;
    for (size_t from = 0; from < image.pixels.size();) {
        const int across = (w + 3) / 4, down = (h + 3) / 4;
        for (int y = 0; y < down; y++)
            for (int x = 0; x < across; x++)
                for (int c = 0; c < 2; c++) {
                    int px[16], high = 0, low = 255;
                    for (int i = 0; i < 16; i++) {
                        px[i] = image.pixels[from + (size_t(std::min(y * 4 + i / 4, h - 1)) * size_t(w) + size_t(std::min(x * 4 + i % 4, w - 1))) * 4 + size_t(c)];
                        high = std::max(high, px[i]), low = std::min(low, px[i]);
                    }
                    uint64_t bits = 0;
                    for (int i = 0; i < 16 && high > low; i++) {
                        const int step = ((high - px[i]) * 14 + (high - low)) / (2 * (high - low)); // 0 to 7 from the highest.
                        bits |= uint64_t(step == 0 ? 0 : step == 7 ? 1 : step + 1) << i * 3;
                    }
                    out.push_back(uint8_t(high)), out.push_back(uint8_t(low));
                    for (int i = 0; i < 6; i++)
                        out.push_back(uint8_t(bits >> i * 8));
                }
        from += size_t(w) * size_t(h) * 4, w = std::max(1, w / 2), h = std::max(1, h / 2);
    }
    return out;
}
} // namespace engine
