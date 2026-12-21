#pragma once
namespace arcade {
inline const char* tracks[] = {"Afterglow", "Solar Drive", "Cold Circuit", "Orbital"};
struct Score {
    int bpm = 120, key = 0;
    float bass = .72f, lead = .65f, drums = .8f;
    std::array<int, 16> pattern{1, 0, 3, 5, 0, 4, 0, 3, 1, 0, 5, 6, 0, 5, 3, 0};
    bool operator==(const Score&) const = default;
};
inline Score preset(int i) {
    Score s;
    if (i == 1) {
        s.bpm = 132;
        s.key = 3;
        s.pattern = {1, 3, 0, 1, 5, 0, 4, 3, 1, 0, 2, 4, 3, 6, 0, 5};
    }
    if (i == 2) {
        s.bpm = 112;
        s.key = 5;
        s.drums = .57f;
        s.pattern = {6, 0, 0, 5, 0, 3, 0, 0, 4, 0, 3, 0, 1, 0, 0, 5};
    }
    if (i == 3) {
        s.bpm = 144;
        s.key = -2;
        s.pattern = {1, 5, 3, 5, 6, 0, 5, 4, 3, 4, 3, 2, 1, 0, 3, 5};
    }
    return s;
}
inline std::vector<short> compose(const Score& s, float volume) {
    constexpr float tau = 6.283185307f;
    const int frames = int(std::round(44100 * 15. / s.bpm));
    std::vector<float> mix(frames * 64);
    auto frequency = [&](int note) { return 55.f * std::exp2((s.key + note) / 12.f); };
    constexpr int scale[] = {0, 0, 3, 5, 7, 10, 12};
    constexpr int chords[] = {0, -4, 3, -2};
    unsigned seed = 387;
    float previous = 0;
    for (int k = 0; k < 64; ++k) {
        int root = chords[k / 16], note = s.pattern[k % 16];
        const float f = frequency(root), lead = frequency(root + scale[note] + 24);
        for (int j = 0; j < frames; ++j) {
            int index = k * frames + j;
            float t = j / 44100.f, beat = (j + frames * (k % 4)) / 44100.f, q = float(j) / frames;
            float env = std::min(t * 350, 1.f) * std::min(1.f, (1 - q) * 12);
            float phase = tau * t * lead;
            if (note) {
                float pluck =
                    s.lead * .32f * env * std::exp(-3.f * q) * (std::sin(phase) + .27f * std::sin(phase * 2.004f));
                mix[index] += pluck;
                mix[(index + frames * 3) % mix.size()] += pluck * .32f;
                mix[(index + frames * 6) % mix.size()] += pluck * .13f;
            }
            float b = tau * f * beat;
            float pulse = std::min(1.f, beat * 90) * std::min(1.f, (4 - k % 4 - q) * 14);
            mix[index] += s.bass * .43f * pulse * std::exp(-beat * 3) *
                          (std::sin(b) + .35f * std::sin(2 * b) + .16f * std::sin(3 * b));
            seed = 1664525u * seed + 1013904223u;
            float noise = float(seed >> 16) / 32768.f - 1;
            float hat = (noise - previous) * std::exp(-t * 82) * (k % 4 == 2 ? .115f : .035f);
            previous = noise;
            float kick =
                .64f * std::sin(tau * (48 * beat + 2.7f * (1 - std::exp(-beat * 45)))) * std::exp(-beat * 14);
            float snare = (k % 8 == 4) ? (.31f * noise + .15f * std::sin(t * tau * 176)) * std::exp(-t * 25) : 0;
            mix[index] += s.drums * (kick * pulse + (snare + hat) * env);
        }
    }
    std::vector<short> pcm(mix.size());
    for (size_t i = 0; i < mix.size(); i++)
        pcm[i] = short(std::clamp(mix[i], -1.f, 1.f) * 24000 * volume);
    return pcm;
}
inline void readScore(std::istream& in, Score& s) {
    if (!(in >> s.bpm >> s.key >> s.lead >> s.bass >> s.drums) || s.bpm < 80 || s.bpm > 180 ||
        std::abs(float(s.key)) > 12 ||
        !(s.bass >= 0 && s.bass <= 1 && s.drums >= 0 && s.drums <= 1 && s.lead >= 0 && s.lead <= 1))
        throw std::runtime_error("Invalid music settings");
    for (int& n : s.pattern)
        if (!(in >> n) || n < 0 || n > 6)
            throw std::runtime_error("Invalid melody");
}
inline void writeScore(std::ostream& out, const Score& s) {
    out << s.bpm << " " << s.key << " " << s.lead << " " << s.bass << " " << s.drums;
    for (int n : s.pattern)
        out << " " << n;
    out << "\n";
}
} // namespace arcade
