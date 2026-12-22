#pragma once
#include <mmsystem.h>
#include <array>
#include <iomanip>
#include <utility>

#include "music.hpp"
namespace arcade {
enum Event { Select, Start, Core, Crash, Retry, Pause, Clear, Complete, Count };
inline const char* names[] = {"Menu", "Launch", "Pickup", "Crash", "Retry", "Pause", "Finish", "Finale"};
inline const char* tones[] = {"Click", "Lift", "Chime", "Impact", "Rewind", "Pulse", "Chord", "Fanfare", "Silent"};
struct Cue {
    int tone;
    float pitch = 1, gain = .75f;
    bool operator==(const Cue&) const = default;
};
struct Stage {
    std::string name, path;
    int track = 0;
    bool operator==(const Stage&) const = default;
};
struct Campaign {
    bool menu = false;
    bool musicEnabled = false;
    float musicVolume = .38f;
    std::array<Score, 4> scores{preset(0), preset(1), preset(2), preset(3)};
    std::string title, subtitle = "Race the skyline. Collect every core.";
    float volume = .62f;
    float accent[3] = {.23f, .95f, .97f};
    std::vector<Stage> stages;
    std::array<Cue, Count> cues{{{0}, {1}, {2}, {3}, {4}, {5}, {6}, {7}}};
    bool operator==(const Campaign&) const = default;
    static void validatePath(const std::string& path) {
        const auto p = fs::path(path);
        if (p.has_root_path() || p.extension() != ".level" ||
            std::find(p.begin(), p.end(), fs::path("..")) != p.end())
            throw std::runtime_error("Choose a level inside this project.");
    }
    void read() {
        if (!fs::exists("game.campaign"))
            return;
        std::istringstream in(engine::readText("game.campaign"));
        std::string tag;
        int n;
        if (!(in >> tag >> menu >> std::quoted(title) >> std::quoted(subtitle) >> volume >> accent[0] >> accent[1] >>
              accent[2] >> n) ||
            (tag != "FLUX1" && tag != "FLUX2") || n < 0 || n > 32 || !(volume >= 0 && volume <= 1))
            throw std::runtime_error("Invalid campaign settings");
        for (float c : accent)
            if (!(c >= 0 && c <= 1))
                throw std::runtime_error("Invalid menu color");
        stages.resize(n);
        int defaultTrack = 0;
        for (auto& stage : stages) {
            stage.track = defaultTrack++ % 4;
            if (!(in >> std::quoted(stage.name) >> std::quoted(stage.path)))
                throw std::runtime_error("Invalid stage");
            if (tag == "FLUX2" && (!(in >> stage.track) || stage.track < -1 || stage.track >= 4))
                throw std::runtime_error("Invalid stage track");
            validatePath(stage.path);
        }
        for (auto& c : cues)
            if (!(in >> c.tone >> c.pitch >> c.gain) || c.tone < 0 || c.tone > 8 ||
                !(c.pitch >= .5f && c.pitch <= 2 && c.gain >= 0 && c.gain <= 1))
                throw std::runtime_error("Invalid audio cue");
        if (tag == "FLUX2") {
            if (!(in >> musicEnabled >> musicVolume) || !(musicVolume >= 0 && musicVolume <= 1))
                throw std::runtime_error("Invalid soundtrack");
            for (auto& score : scores)
                readScore(in, score);
        }
    }
    void save() const {
        if (menu && (title.empty() || stages.empty()))
            throw std::runtime_error("Add a title and at least one stage.");
        for (auto& stage : stages) {
            validatePath(stage.path);
            if (stage.name.empty() || !fs::is_regular_file(stage.path))
                throw std::runtime_error("Check stage: " + stage.path);
            engine::Course test(engine::Level::load(stage.path));
        }
        std::ofstream out("game.campaign.tmp");
        out.exceptions(std::ios::failbit | std::ios::badbit);
        out << "FLUX2 " << menu << " " << std::quoted(title) << " " << std::quoted(subtitle) << " " << volume;
        for (float c : accent)
            out << " " << c;
        out << " " << stages.size() << "\n";
        for (auto& stage : stages)
            out << std::quoted(stage.name) << " " << std::quoted(stage.path) << " " << stage.track << "\n";
        for (auto& c : cues)
            out << c.tone << " " << c.pitch << " " << c.gain << "\n";
        out << musicEnabled << " " << musicVolume << "\n";
        for (auto& score : scores)
            writeScore(out, score);
        out.close();
        fs::rename("game.campaign.tmp", "game.campaign");
    }
};

// Short mono PCM cues, generated locally. Each output owns its buffer until the device releases it.
inline std::vector<short> synth(Cue c, float volume) {
    constexpr int hz = 44100;
    float durations[] = {.09f, .38f, .34f, .52f, .28f, .22f, .86f, 1.48f};
    if (c.tone == 8 || volume == 0 || c.gain == 0)
        return {};
    float dur = durations[c.tone];
    std::vector<short> data(size_t(hz * dur));
    unsigned seed = 1729;
    float noise = 0, phase = 0;
    for (size_t i = 0; i < data.size(); ++i) {
        float t = float(i) / hz, u = t / dur, f = 440.f, env = 1 - u;
        auto notes = [&](std::initializer_list<float> melody, float beat) {
            int k = std::min(int(melody.size()) - 1, int(t / beat));
            float age = t - k * beat;
            env *= std::min(1.f, age * 250) * std::exp(-age * 5);
            return 440.f * std::exp2(melody.begin()[k] / 12.f);
        };
        switch (c.tone) {
        case 0:
            f = 980 - 380 * u;
            env *= env;
            break;
        case 1:
            f = 145 + 650 * u * u;
            break;
        case 2:
            f = notes({7, 14}, .085f);
            break;
        case 3:
            f = 155 * std::exp(-3 * u);
            break;
        case 4:
            f = 730 - 560 * u;
            break;
        case 5:
            f = notes({3, -2}, .09f);
            break;
        case 6:
            f = notes({0, 4, 7, 12}, .116f);
            break;
        case 7:
            f = notes({0, 4, 7, 12, 16, 19, 24}, .14f);
            break;
        }
        phase += 6.2831853f * f * c.pitch / hz;
        float value = std::sin(phase) + .22f * std::sin(2 * phase) + .085f * std::sin(3 * phase);
        if (c.tone == 3) {
            seed = seed * 1664525u + 1013904223u;
            noise = .72f * noise + .28f * (float(seed >> 16) / 32768 - 1);
            value = .66f * value + 1.6f * noise;
        }
        data[i] = short(std::clamp(value * env * std::min(t * 250, 1.f) * volume * c.gain, -1.f, 1.f) * 22600);
    }
    return data;
}
inline void writeWave(const fs::path& path, const std::vector<short>& data) {
    std::ofstream out(path, std::ios::binary);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    auto u32 = [&](uint32_t x) {
        for (int i = 0; i < 4; i++)
            out.put(char(x >> (8 * i)));
    };
    const auto bytes = uint32_t(data.size() * sizeof(short));
    out.write("RIFF", 4);
    u32(bytes + 36);
    out.write("WAVEfmt ", 8);
    u32(16);
    u32(0x00010001); // PCM, mono
    u32(44100);
    u32(88200);
    u32(0x00100002); // two-byte frames, 16 bits
    out.write("data", 4);
    u32(bytes);
    out.write(reinterpret_cast<const char*>(data.data()), bytes);
    out.close();
}
inline fs::path exportAudio(const Campaign& config) {
    fs::path folder = "Assets/Audio";
    fs::create_directories(folder);
    fs::path output = folder / "Campaign";
    for (int i = 2; fs::exists(output); ++i)
        output = folder / ("Campaign " + std::to_string(i));
    fs::create_directory(output);
    for (int n = 0; n < Count; ++n) {
        auto data = synth(config.cues[n], config.volume);
        if (data.empty())
            continue;
        writeWave(output / (std::string(names[n]) + ".wav"), data);
    }
    return output;
}
inline bool muted = false; // Automated runs submit silence.
struct Voice {
    HWAVEOUT device = nullptr;
    WAVEHDR header{};
    std::vector<short> samples;
    bool release() {
        if (!device || !(header.dwFlags & WHDR_PREPARED))
            return true;
        waveOutReset(device);
        return waveOutUnprepareHeader(device, &header, sizeof(header)) == MMSYSERR_NOERROR;
    }
    ~Voice() {
        if (device) {
            release();
            waveOutClose(device);
        }
    }
    bool play(std::vector<short> data, bool loop = false) {
        if (data.empty())
            return true;
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 1, 44100, 88200, 2, 16, 0};
        if (!device && waveOutOpen(&device, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
            return false;
        if (!release())
            return false;
        samples = std::move(data);
        if (muted)
            std::fill(samples.begin(), samples.end(), short(0));
        header = {};
        if (loop) {
            header.dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
            header.dwLoops = 0xffffffffu;
        }
        header.lpData = reinterpret_cast<char*>(samples.data());
        header.dwBufferLength = DWORD(samples.size() * sizeof(short));
        return waveOutPrepareHeader(device, &header, sizeof(header)) == 0 &&
               waveOutWrite(device, &header, sizeof(header)) == 0;
    }
};
} // namespace arcade
