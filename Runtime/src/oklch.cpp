// Colors as the eye sees them: how light, how strong and which hue.
#include <engine/effect.hpp>
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <numbers>
namespace engine {
// From IceShard, color_details.hxx and color_data.hxx, MIT, (c) 2019-2026 Daniel Penkala, with functions of Björn Ottosson, MIT, (c) 2021.
// Changed. See Docs/Borrowed-code.md.
struct OkLAB {
    float lightness, a, b;
};
struct OkLCH {
    float lightness, chroma, hue; // hue in radians.
};
// The strongest color of a hue that a screen can show.
struct HueCusp {
    float a, b;
    float lightness;
    float chroma;
};
static Color from_oklab_to_lrgb(OkLAB from)
{
    // OKLab → LMS
    float const l2 = (from.lightness * 1.0f) + (from.a * 0.3963377774f) + (from.b * 0.2158037573f);
    float const m2 = (from.lightness * 1.0f) + (from.a * -0.1055613458f) + (from.b * -0.0638541728f);
    float const s2 = (from.lightness * 1.0f) + (from.a * -0.0894841775f) + (from.b * -1.291485548f);
    // Cube
    float const l3 = l2 * l2 * l2;
    float const m3 = m2 * m2 * m2;
    float const s3 = s2 * s2 * s2;
    float const r_lin = (+4.0767416621f * l3) - (3.3077115913f * m3) + (0.2309699292f * s3);
    float const g_lin = (-1.2684380046f * l3) + (2.6097574011f * m3) - (0.3413193965f * s3);
    float const b_lin = (-0.0041960863f * l3) - (0.7034186147f * m3) + (1.7076147010f * s3);
    // Oklch to Oklab
    return { r_lin, g_lin, b_lin };
}

static float compute_max_saturation(float a, float b)
{
    // Max saturation will be when one of r, g or b goes below zero.
    // Select different coefficients depending on which component goes below zero first
    float k0, k1, k2, k3, k4, wl, wm, ws;
    if (-1.88170328f * a - 0.80936493f * b > 1)
    {
        // Red component
        k0 = +1.19086277f; k1 = +1.76576728f; k2 = +0.59662641f; k3 = +0.75515197f; k4 = +0.56771245f;
        wl = +4.0767416621f; wm = -3.3077115913f; ws = +0.2309699292f;
    }
    else if (1.81444104f * a - 1.19445276f * b > 1)
    {
        // Green component
        k0 = +0.73956515f; k1 = -0.45954404f; k2 = +0.08285427f; k3 = +0.12541070f; k4 = +0.14503204f;
        wl = -1.2684380046f; wm = +2.6097574011f; ws = -0.3413193965f;
    }
    else
    {
        // Blue component
        k0 = +1.35733652f; k1 = -0.00915799f; k2 = -1.15130210f; k3 = -0.50559606f; k4 = +0.00692167f;
        wl = -0.0041960863f; wm = -0.7034186147f; ws = +1.7076147010f;
    }
    // Approximate max saturation using a polynomial:
    float const s_initial = k0 + k1 * a + k2 * b + k3 * a * a + k4 * a * b;
    // Do one step Halley's method to get closer
    // this gives an error less than 10e6, except for some blue hues where the dS/dh is close to infinite
    // this should be sufficient for most applications, otherwise do two/three steps
    float const k_l = +0.3963377774f * a + 0.2158037573f * b;
    float const k_m = -0.1055613458f * a - 0.0638541728f * b;
    float const k_s = -0.0894841775f * a - 1.2914855480f * b;
    {
        float const l_ = 1.f + s_initial * k_l;
        float const m_ = 1.f + s_initial * k_m;
        float const s_ = 1.f + s_initial * k_s;
        float const l = l_ * l_ * l_;
        float const m = m_ * m_ * m_;
        float const s = s_ * s_ * s_;
        float const l_ds = 3.f * k_l * l_ * l_;
        float const m_ds = 3.f * k_m * m_ * m_;
        float const s_ds = 3.f * k_s * s_ * s_;
        float const l_ds2 = 6.f * k_l * k_l * l_;
        float const m_ds2 = 6.f * k_m * k_m * m_;
        float const s_ds2 = 6.f * k_s * k_s * s_;
        float const f  = wl * l     + wm * m     + ws * s;
        float const f1 = wl * l_ds  + wm * m_ds  + ws * s_ds;
        float const f2 = wl * l_ds2 + wm * m_ds2 + ws * s_ds2;
        return s_initial - f * f1 / (f1*f1 - 0.5f * f * f2);
    }
}

static HueCusp find_cusp(float a, float b)
{
    // First, find the maximum saturation (saturation S = C/L)
    float const s_cusp = compute_max_saturation(a, b);
    // Convert to linear sRGB to find the first point where at least one of r,g or b >= 1:
    Color const rgb_at_max = from_oklab_to_lrgb({ 1, s_cusp * a, s_cusp * b });
    float const l_cusp = std::cbrt(
        1.f / std::max({rgb_at_max.r, rgb_at_max.g, rgb_at_max.b})
    );
    float const c_cusp = l_cusp * s_cusp;
    return { a, b, l_cusp , c_cusp };
}

static float find_gamut_intersection(
    HueCusp cusp,
    float L1,
    float C1,
    float L0
)
{
    // Find the intersection for upper and lower half seprately
    float t = 0.0f;
    if (((L1 - L0) * cusp.chroma - (cusp.lightness - L0) * C1) <= 0.f)
    {
        // Lower half
        t = cusp.chroma * L0 / (C1 * cusp.lightness + cusp.chroma * (L0 - L1));
    }
    else
    {
        // Upper half
        // First intersect with triangle
        t = cusp.chroma * (L0 - 1.f) / (C1 * (cusp.lightness - 1.f) + cusp.chroma * (L0 - L1));
        // Then one step Halley's method
        {
            float const dL = L1 - L0;
            float const dC = C1;
            float const k_l = +0.3963377774f * cusp.a + 0.2158037573f * cusp.b;
            float const k_m = -0.1055613458f * cusp.a - 0.0638541728f * cusp.b;
            float const k_s = -0.0894841775f * cusp.a - 1.2914855480f * cusp.b;
            float const l_dt = dL + dC * k_l;
            float const m_dt = dL + dC * k_m;
            float const s_dt = dL + dC * k_s;
            // If higher accuracy is required, 2 or 3 iterations of the following block can be used:
            //for (ice::u32 iter = 0; iter < 3; ++iter)
            {
                float const L = L0 * (1.f - t) + t * L1;
                float const C = t * C1;
                float const l_ = L + C * k_l;
                float const m_ = L + C * k_m;
                float const s_ = L + C * k_s;
                float const l = l_ * l_ * l_;
                float const m = m_ * m_ * m_;
                float const s = s_ * s_ * s_;
                float const ldt = 3 * l_dt * l_ * l_;
                float const mdt = 3 * m_dt * m_ * m_;
                float const sdt = 3 * s_dt * s_ * s_;
                float const ldt2 = 6 * l_dt * l_dt * l_;
                float const mdt2 = 6 * m_dt * m_dt * m_;
                float const sdt2 = 6 * s_dt * s_dt * s_;
                float const r = 4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s - 1;
                float const r1 = 4.0767416621f * ldt - 3.3077115913f * mdt + 0.2309699292f * sdt;
                float const r2 = 4.0767416621f * ldt2 - 3.3077115913f * mdt2 + 0.2309699292f * sdt2;
                float const u_r = r1 / (r1 * r1 - 0.5f * r * r2);
                float const t_r = -r * u_r;
                float const g = -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s - 1;
                float const g1 = -1.2684380046f * ldt + 2.6097574011f * mdt - 0.3413193965f * sdt;
                float const g2 = -1.2684380046f * ldt2 + 2.6097574011f * mdt2 - 0.3413193965f * sdt2;
                float const u_g = g1 / (g1 * g1 - 0.5f * g * g2);
                float const t_g = -g * u_g;
                float const b0 = -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s - 1;
                float const b1 = -0.0041960863f * ldt - 0.7034186147f * mdt + 1.7076147010f * sdt;
                float const b2 = -0.0041960863f * ldt2 - 0.7034186147f * mdt2 + 1.7076147010f * sdt2;
                float const u_b = b1 / (b1 * b1 - 0.5f * b0 * b2);
                float const t_b = -b0 * u_b;
                float const t_r2 = u_r >= 0.f ? t_r : FLT_MAX;
                float const t_g2 = u_g >= 0.f ? t_g : FLT_MAX;
                float const t_b2 = u_b >= 0.f ? t_b : FLT_MAX;
                t += std::min({t_r2, t_g2, t_b2});
            }
        }
    }
    return t;
}
static OkLCH to_oklch(Color c) {
    float const L = 0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b;
    float const M = 0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b;
    float const S = 0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b;
    float const l3r = std::cbrt(L);
    float const m3r = std::cbrt(M);
    float const s3r = std::cbrt(S);
    float const oklab_lightness = 0.2104542553f * l3r + 0.7936177850f * m3r - 0.0040720468f * s3r;
    float const oklab_a = 1.9779984951f * l3r - 2.4285922050f * m3r + 0.4505937099f * s3r;
    float const oklab_b = 0.0259040371f * l3r + 0.7827717662f * m3r - 0.8086757660f * s3r;
    return {oklab_lightness, std::sqrt(oklab_a * oklab_a + oklab_b * oklab_b), std::atan2(oklab_b, oklab_a)};
}
// Less strong and a little lighter or darker, until a screen can show it.
static OkLCH gammut_corrected(OkLCH c, float coefficient = 0.5f) {
    float const L = c.lightness;
    float const C = std::max(1e-6f, c.chroma);
    HueCusp const cusp = find_cusp(std::cos(c.hue), std::sin(c.hue));
    float const Ld = L - 0.5f;
    float const e1 = 0.5f + std::abs(Ld) + coefficient * C;
    float const L0 = 0.5f * (1.f + (Ld < 0 ? -1.f : 1.f) * (e1 - std::sqrt(std::max(0.f, e1 * e1 - 2.f * std::abs(Ld)))));
    float const t = find_gamut_intersection(cusp, L, C, L0);
    if (!(t * C < C))
        return c;
    return {L0 * (1.f - t) + t * L, t * C, c.hue};
}
// The hue goes the short way around. A plain mix of red, green and blue goes through grey. These are linear, as light is.
static Color mixHues(Color a, Color b, float part) {
    const float strongA = std::max({a.r, a.g, a.b, 1.f}), strongB = std::max({b.r, b.g, b.b, 1.f}); // Above 1 it glows.
    auto from = to_oklch(a * (1 / strongA)), to = to_oklch(b * (1 / strongB));
    if (from.chroma < .02f) // White, grey and black have no hue.
        from.hue = to.hue;
    if (to.chroma < .02f)
        to.hue = from.hue;
    const float turn = std::remainder(to.hue - from.hue, 2 * std::numbers::pi_v<float>);
    const auto c = gammut_corrected({std::lerp(from.lightness, to.lightness, part), std::lerp(from.chroma, to.chroma, part), from.hue + turn * part});
    const auto out = from_oklab_to_lrgb({c.lightness, c.chroma * std::cos(c.hue), c.chroma * std::sin(c.hue)});
    const float strong = std::lerp(strongA, strongB, part);
    return {std::clamp(out.r, 0.f, 1.f) * strong, std::clamp(out.g, 0.f, 1.f) * strong, std::clamp(out.b, 0.f, 1.f) * strong};
}
std::array<Color, 5> matching(Color color) {
    const float strong = std::max({color.r, color.g, color.b, 1.f}); // Above 1 it glows.
    const auto from = to_oklch(color * (1 / strong));
    std::array<Color, 5> out{color, color, color, color, color};
    for (size_t k = 0; k < out.size() && from.chroma >= .02f; k++) { // Those of a grey are grey.
        constexpr float turns[]{180, 120, -120, 30, -30};
        const auto c = gammut_corrected({from.lightness, from.chroma, from.hue + turns[k] * std::numbers::pi_v<float> / 180});
        const auto light = from_oklab_to_lrgb({c.lightness, c.chroma * std::cos(c.hue), c.chroma * std::sin(c.hue)});
        out[k] = Color{std::clamp(light.r, 0.f, 1.f), std::clamp(light.g, 0.f, 1.f), std::clamp(light.b, 0.f, 1.f)} * strong;
    }
    return out;
}
int Effect::Part::mixColors(size_t k) {
    if (k + 1 >= colors.size() || colors.size() >= 32)
        return 0;
    const auto a = colors[k], b = colors[k + 1];
    const int count = std::min({7, int(32 - colors.size()), int((b.at - a.at) / .02f) - 1}); // The window keeps .01 between two.
    for (int n = 1; n <= count; n++) {
        const float part = float(n) / float(count + 1);
        colors.insert(colors.begin() + std::ptrdiff_t(k) + n, {std::lerp(a.at, b.at, part), mixHues(a.color, b.color, part)});
    }
    return std::max(count, 0);
}
} // namespace engine
