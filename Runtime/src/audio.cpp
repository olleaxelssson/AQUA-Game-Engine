#include <engine/sound.hpp>
#include <engine/flat.hpp>
#include <engine/log.hpp>
#include <engine/make.hpp>
#include <engine/math.hpp>
#include "head.hpp"
#include "internal.hpp"
#include "soundways.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <fstream>
#include <future>
#include <mutex>
#include <thread>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <wrl/client.h>
#endif
namespace engine {
#ifdef _WIN32
struct AudioStream::Data {
    static constexpr int block = 735; // 1/60 s.
    HWAVEOUT device = nullptr;
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::array<WAVEHDR, 4> headers{};
    std::array<std::array<short, block * 2>, 4> buffers{};
    std::function<void(float*, int)> fill;
    std::atomic<bool> stop{false};
    std::thread thread;
    void run() {
        std::vector<float> mixed(block * 2);
        while (!stop) {
            for (size_t i = 0; i < headers.size(); i++) {
                if (!(headers[i].dwFlags & WHDR_DONE))
                    continue;
                std::fill(mixed.begin(), mixed.end(), 0.f);
                fill(mixed.data(), block);
                for (size_t k = 0; k < mixed.size(); k++)
                    buffers[i][k] = short(std::clamp(mixed[k], -1.f, 1.f) * 32000);
                waveOutWrite(device, &headers[i], sizeof(WAVEHDR));
            }
            WaitForSingleObject(ready, 100);
        }
    }
    ~Data() {
        stop = true;
        SetEvent(ready);
        if (thread.joinable())
            thread.join();
        if (device) {
            waveOutReset(device);
            for (auto& h : headers)
                waveOutUnprepareHeader(device, &h, sizeof(h));
            waveOutClose(device);
        }
        CloseHandle(ready);
    }
};
AudioStream::AudioStream(std::function<void(float*, int)> fill) : data(std::make_unique<Data>()) {
    auto& d = *data;
    d.fill = std::move(fill);
    WAVEFORMATEX f{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
    if (waveOutOpen(&d.device, WAVE_MAPPER, &f, DWORD_PTR(d.ready), 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        d.device = nullptr;
        warn("audio", "No audio device. The game is silent.");
        return;
    }
    for (size_t i = 0; i < d.headers.size(); i++) {
        d.headers[i].lpData = reinterpret_cast<char*>(d.buffers[i].data());
        d.headers[i].dwBufferLength = DWORD(d.buffers[i].size() * sizeof(short));
        waveOutPrepareHeader(d.device, &d.headers[i], sizeof(WAVEHDR));
        d.headers[i].dwFlags |= WHDR_DONE;
    }
    d.thread = std::thread([&d] { d.run(); });
}
bool AudioStream::working() const { return data->device; }
#else
struct AudioStream::Data {};
AudioStream::AudioStream(std::function<void(float*, int)>) : data(std::make_unique<Data>()) {}
bool AudioStream::working() const { return false; }
#endif
AudioStream::~AudioStream() = default;
namespace {
constexpr size_t largest = 200'000'000; // Bytes of a sound, after decoding.
struct Pcm {
    std::vector<unsigned char> bytes; // 16-bit samples.
    uint32_t channels = 0, rate = 0;
};
#ifdef _WIN32
using Microsoft::WRL::ComPtr;
struct Com { // One for each thread that decodes. It outlives the readers.
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED); // Fails on a thread that chose another mode, which works too.
    ~Com() {
        if (SUCCEEDED(result))
            CoUninitialize();
    }
};
constexpr DWORD soundStream = DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
void check(HRESULT r, const std::filesystem::path& file) {
    if (FAILED(r))
        throw std::runtime_error(file.string() + ": Windows cannot decode the sound (" + std::format("{:08x}", uint32_t(r)) + ")");
}
// MP3, AAC and FLAC, with the decoders of Windows. Loaded by name: Windows N comes without them, and the program must still start.
// rate: 0 keeps the rate and the channels of the file. Else 2 channels.
ComPtr<IMFSourceReader> openReader(const std::filesystem::path& file, const std::string& bytes, uint32_t rate) {
    auto check = [&](HRESULT r) { engine::check(r, file); };
    static const HMODULE platform = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32),
                         readers = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!platform || !readers)
        throw std::runtime_error(file.string() + ": this Windows has no Media Feature Pack. Use a .wav file");
    static const auto startup = reinterpret_cast<decltype(&MFStartup)>(GetProcAddress(platform, "MFStartup"));
    static const auto newType = reinterpret_cast<decltype(&MFCreateMediaType)>(GetProcAddress(platform, "MFCreateMediaType"));
    static const auto open = reinterpret_cast<decltype(&MFCreateSourceReaderFromByteStream)>(GetProcAddress(readers, "MFCreateSourceReaderFromByteStream"));
    static const auto wrap = reinterpret_cast<decltype(&MFCreateMFByteStreamOnStream)>(GetProcAddress(platform, "MFCreateMFByteStreamOnStream"));
    static const HRESULT started = startup(MF_VERSION, MFSTARTUP_LITE); // For the life of the program.
    check(started);
    ComPtr<IMFSourceReader> reader;
    ComPtr<IMFMediaType> wanted;
    ComPtr<IStream> memory;
    memory.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()), UINT(bytes.size())));
    ComPtr<IMFByteStream> source;
    ComPtr<IMFAttributes> about;
    check(memory ? wrap(memory.Get(), &source) : E_OUTOFMEMORY);
    if (SUCCEEDED(source.As(&about))) // The end of the name helps Windows to find the decoder.
        about->SetString(MF_BYTESTREAM_ORIGIN_NAME, file.filename().c_str());
    check(open(source.Get(), nullptr, &reader));
    check(newType(&wanted));
    check(wanted->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
    check(wanted->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM));
    check(wanted->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
    if (rate) {
        check(wanted->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate));
        check(wanted->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2));
    }
    check(reader->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE)); // A cover picture is a stream too.
    check(reader->SetStreamSelection(soundStream, TRUE));
    check(reader->SetCurrentMediaType(soundStream, nullptr, wanted.Get()));
    return reader;
}
// Adds the next samples. False: that was the end.
bool readMore(IMFSourceReader& reader, std::vector<unsigned char>& bytes, const std::filesystem::path& file) {
    ComPtr<IMFSample> sample;
    DWORD flags = 0;
    check(reader.ReadSample(soundStream, 0, nullptr, &flags, nullptr, &sample), file);
    if (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) && !bytes.empty())
        check(MF_E_INVALIDMEDIATYPE, file);
    if (sample) {
        ComPtr<IMFMediaBuffer> buffer;
        BYTE* data = nullptr;
        DWORD size = 0;
        check(sample->ConvertToContiguousBuffer(&buffer), file);
        check(buffer->Lock(&data, nullptr, &size), file);
        bytes.insert(bytes.end(), data, data + size);
        buffer->Unlock();
    }
    return !(flags & MF_SOURCE_READERF_ENDOFSTREAM);
}
Pcm decode(const std::filesystem::path& file, const std::string& bytes) {
    Com com;
    auto reader = openReader(file, bytes, 0);
    Pcm out;
    while (readMore(*reader.Get(), out.bytes, file))
        if (out.bytes.size() > largest)
            throw std::runtime_error(file.string() + ": the sound is longer than about 19 minutes");
    ComPtr<IMFMediaType> given;
    check(reader->GetCurrentMediaType(soundStream, &given), file);
    check(given->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &out.channels), file);
    check(given->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &out.rate), file);
    return out;
}
#else
Pcm decode(const std::filesystem::path& file, const std::string&) { throw std::runtime_error(file.string() + ": use a .wav file"); }
#endif
// From Panda3D, mulaw_table and alaw_table of wavAudioCursor.cxx, BSD 3-Clause, (c) Carnegie Mellon University. See Docs/Borrowed-code.md.
constexpr int16_t muLaw[256]{
    -32124, -31100, -30076, -29052, -28028, -27004, -25980, -24956, -23932, -22908, -21884, -20860, -19836, -18812, -17788, -16764,
    -15996, -15484, -14972, -14460, -13948, -13436, -12924, -12412, -11900, -11388, -10876, -10364, -9852, -9340, -8828, -8316,
    -7932, -7676, -7420, -7164, -6908, -6652, -6396, -6140, -5884, -5628, -5372, -5116, -4860, -4604, -4348, -4092,
    -3900, -3772, -3644, -3516, -3388, -3260, -3132, -3004, -2876, -2748, -2620, -2492, -2364, -2236, -2108, -1980,
    -1884, -1820, -1756, -1692, -1628, -1564, -1500, -1436, -1372, -1308, -1244, -1180, -1116, -1052, -988, -924,
    -876, -844, -812, -780, -748, -716, -684, -652, -620, -588, -556, -524, -492, -460, -428, -396,
    -372, -356, -340, -324, -308, -292, -276, -260, -244, -228, -212, -196, -180, -164, -148, -132,
    -120, -112, -104, -96, -88, -80, -72, -64, -56, -48, -40, -32, -24, -16, -8, -1,
    32124, 31100, 30076, 29052, 28028, 27004, 25980, 24956, 23932, 22908, 21884, 20860, 19836, 18812, 17788, 16764,
    15996, 15484, 14972, 14460, 13948, 13436, 12924, 12412, 11900, 11388, 10876, 10364, 9852, 9340, 8828, 8316,
    7932, 7676, 7420, 7164, 6908, 6652, 6396, 6140, 5884, 5628, 5372, 5116, 4860, 4604, 4348, 4092,
    3900, 3772, 3644, 3516, 3388, 3260, 3132, 3004, 2876, 2748, 2620, 2492, 2364, 2236, 2108, 1980,
    1884, 1820, 1756, 1692, 1628, 1564, 1500, 1436, 1372, 1308, 1244, 1180, 1116, 1052, 988, 924,
    876, 844, 812, 780, 748, 716, 684, 652, 620, 588, 556, 524, 492, 460, 428, 396,
    372, 356, 340, 324, 308, 292, 276, 260, 244, 228, 212, 196, 180, 164, 148, 132,
    120, 112, 104, 96, 88, 80, 72, 64, 56, 48, 40, 32, 24, 16, 8, 0,
};
constexpr int16_t aLaw[256]{
    -5504, -5248, -6016, -5760, -4480, -4224, -4992, -4736, -7552, -7296, -8064, -7808, -6528, -6272, -7040, -6784,
    -2752, -2624, -3008, -2880, -2240, -2112, -2496, -2368, -3776, -3648, -4032, -3904, -3264, -3136, -3520, -3392,
    -22016, -20992, -24064, -23040, -17920, -16896, -19968, -18944, -30208, -29184, -32256, -31232, -26112, -25088, -28160, -27136,
    -11008, -10496, -12032, -11520, -8960, -8448, -9984, -9472, -15104, -14592, -16128, -15616, -13056, -12544, -14080, -13568,
    -344, -328, -376, -360, -280, -264, -312, -296, -472, -456, -504, -488, -408, -392, -440, -424,
    -88, -72, -120, -104, -24, -8, -56, -40, -216, -200, -248, -232, -152, -136, -184, -168,
    -1376, -1312, -1504, -1440, -1120, -1056, -1248, -1184, -1888, -1824, -2016, -1952, -1632, -1568, -1760, -1696,
    -688, -656, -752, -720, -560, -528, -624, -592, -944, -912, -1008, -976, -816, -784, -880, -848,
    5504, 5248, 6016, 5760, 4480, 4224, 4992, 4736, 7552, 7296, 8064, 7808, 6528, 6272, 7040, 6784,
    2752, 2624, 3008, 2880, 2240, 2112, 2496, 2368, 3776, 3648, 4032, 3904, 3264, 3136, 3520, 3392,
    22016, 20992, 24064, 23040, 17920, 16896, 19968, 18944, 30208, 29184, 32256, 31232, 26112, 25088, 28160, 27136,
    11008, 10496, 12032, 11520, 8960, 8448, 9984, 9472, 15104, 14592, 16128, 15616, 13056, 12544, 14080, 13568,
    344, 328, 376, 360, 280, 264, 312, 296, 472, 456, 504, 488, 408, 392, 440, 424,
    88, 72, 120, 104, 24, 8, 56, 40, 216, 200, 248, 232, 152, 136, 184, 168,
    1376, 1312, 1504, 1440, 1120, 1056, 1248, 1184, 1888, 1824, 2016, 1952, 1632, 1568, 1760, 1696,
    688, 656, 752, 720, 560, 528, 624, 592, 944, 912, 1008, 976, 816, 784, 880, 848,
};
} // namespace
SoundClip loadSound(const std::filesystem::path& file) {
    auto fail = [&](const char* why) { throw std::runtime_error(file.string() + ": " + why); };
    const auto name = file.string();
    const auto made = std::ranges::find_if(sounds::kinds, [&](auto* kind) { return name == std::string("@") + kind; });
    if (made == sounds::kinds.end() && assetFolder(file) != "Audio")
        fail("not a sound. Use .wav, .ogg, .mp3, .m4a or .flac");
    const auto bytesOnDisk = made != sounds::kinds.end() ? sounds::wav(sounds::make(sounds::some(size_t(made - sounds::kinds.begin()), 0))) : readFile(file);
    if (bytesOnDisk.size() > largest)
        fail("the sound is larger than 200 MB");
    std::vector<unsigned char> d(bytesOnDisk.begin(), bytesOnDisk.end());
    auto number = [&](size_t at, int bytes) {
        uint32_t v = 0;
        for (int i = 0; i < bytes; i++)
            v |= uint32_t(d[at + i]) << (8 * i);
        return v;
    };
    uint32_t kind = 0, channels = 0, rate = 0, bits = 0;
    size_t from = 0, size = 0;
    if (extensionOf(file) == ".ogg") {
        try {
            const auto pcm = readVorbis(bytesOnDisk, largest / 2);
            d.resize(pcm.samples.size() * 2), std::memcpy(d.data(), pcm.samples.data(), d.size());
            size = d.size(), channels = pcm.channels, rate = pcm.rate, kind = 1, bits = 16;
        } catch (const std::runtime_error& e) {
            fail(e.what());
        }
    } else if (extensionOf(file) != ".wav") {
        auto pcm = decode(file, bytesOnDisk);
        d = std::move(pcm.bytes), size = d.size(), channels = pcm.channels, rate = pcm.rate, kind = 1, bits = 16;
    } else if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4))
        fail("not a .wav file");
    for (size_t at = 12; extensionOf(file) == ".wav" && at + 8 <= d.size() && !size;) {
        size_t length = number(at + 4, 4), body = at + 8, left = d.size() - body;
        if (!std::memcmp(&d[at], "fmt ", 4) && length >= 16 && length <= left) {
            kind = number(body, 2), channels = number(body + 2, 2), rate = number(body + 4, 4), bits = number(body + 14, 2);
            if (kind == 0xfffe && length >= 26) // Extensible: the real kind is here.
                kind = number(body + 24, 2);
        } else if (!std::memcmp(&d[at], "data", 4))
            from = body, size = std::min(length, left); // Recorders that stop early leave a wrong length.
        if (length > left)
            break;
        at = body + length + (length & 1);
    }
    if ((kind == 6 || kind == 7) && bits == 8) { // Of telephones and old recorders: 8 bits that stand for 16.
        std::vector<unsigned char> wide(size * 2);
        for (size_t i = 0; i < size; i++) {
            const auto v = uint16_t((kind == 6 ? aLaw : muLaw)[d[from + i]]);
            wide[i * 2] = uint8_t(v), wide[i * 2 + 1] = uint8_t(v >> 8);
        }
        d = std::move(wide), from = 0, size *= 2, kind = 1, bits = 16;
    }
    const bool decimal = kind == 3 && bits == 32;
    if (channels < 1 || channels > 2 || rate < 8000 || rate > 192000 || !(decimal || (kind == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32))))
        fail("save the sound as 16-bit PCM, with 1 or 2 channels");
    const size_t bytes = bits / 8, frames = size / (bytes * channels);
    if (!frames)
        fail("the sound is empty");
    auto sample = [&](size_t frame, size_t channel) {
        size_t at = from + (frame * channels + channel % channels) * bytes;
        if (bits == 8)
            return (float(d[at]) - 128) / 128;
        uint32_t v = number(at, int(bytes));
        if (!decimal)
            return float(int32_t(v << (32 - bits))) / 2147483648.f;
        float x;
        std::memcpy(&x, &v, 4);
        return std::isfinite(x) ? x : 0.f;
    };
    SoundClip clip;
    // A curve through four samples (Catmull and Rom, 1974) when the rate differs: it keeps more treble than a straight line.
    clip.samples.resize(size_t(double(frames) * AudioStream::rate / rate + .5) * 2);
    for (size_t i = 0; i < clip.samples.size() / 2; i++) {
        double place = double(i) * rate / AudioStream::rate;
        const size_t a = std::min(size_t(place), frames - 1);
        const float x = float(place - double(a));
        for (size_t c = 0; c < 2; c++) {
            const float p = sample(a, c);
            float v = p;
            if (x > 0) {
                const float o = sample(a ? a - 1 : 0, c), q = sample(std::min(a + 1, frames - 1), c), r = sample(std::min(a + 2, frames - 1), c);
                v = p + x / 2 * (q - o + x * (2 * o - 5 * p + 4 * q - r + x * (3 * (p - q) + r - o)));
            }
            clip.samples[i * 2 + c] = short(std::clamp(v, -1.f, 1.f) * 32767);
        }
    }
    return clip;
}
// Long music: only the next seconds of it are in the memory. A thread of Sounds reads it.
struct Music {
    std::string file;
    bool loop = false;
    std::mutex lock; // Of the rest. Inside that of Sounds.
    std::vector<short> next; // As SoundClip::samples: what comes now.
    bool ended = false;      // next goes to the end of the file.
    std::optional<double> seek; // Seconds. The reader goes there, and next is empty until then.
};
// The sound of a room: what goes in comes back from its walls, each time softer and duller. Eight lines of delay that feed each
// other (Jot and Chaigne, 1991).
struct Hall {
    static constexpr std::array<size_t, 8> lengths{1123, 1361, 1597, 1847, 2099, 2341, 2593, 2857}; // Primes, 25 to 65 ms.
    std::array<std::vector<float>, 8> lines;
    std::array<float, 8> dull{};
    size_t at = 0;
    float seconds = 1, wanted = 0, now = 0; // seconds: until it is 60 dB softer. The rest: how loud.
    int left = 0;                           // Samples until nothing is in the lines.
    void add(const std::vector<float>& in, float* out, int frames) {
        if (wanted > 0)
            left = int(seconds * AudioStream::rate * 1.5f);
        else if ((left -= frames) <= 0)
            return void(lines[0].clear());
        if (lines[0].empty())
            for (size_t i = 0; i < 8; i++)
                lines[i].assign(lengths[i], 0.f), dull[i] = 0;
        std::array<float, 8> keep;
        for (size_t i = 0; i < 8; i++)
            keep[i] = std::pow(10.f, -3 * float(lengths[i]) / (seconds * AudioStream::rate));
        const float step = (wanted - now) / float(frames);
        for (int k = 0; k < frames; k++, at++) {
            now += step;
            float x[8], sum = 0;
            for (size_t i = 0; i < 8; i++)
                x[i] = dull[i] += (lines[i][at % lengths[i]] - dull[i]) * .6f, sum += x[i];
            for (size_t i = 0; i < 8; i++)
                lines[i][at % lengths[i]] = in[size_t(k)] * now + (x[i] - sum / 4) * keep[i];
            out[k * 2] += (x[0] - x[2] + x[4] - x[6]) * .5f, out[k * 2 + 1] += (x[1] - x[3] + x[5] - x[7]) * .5f;
        }
        now = wanted;
    }
};
constexpr float dullest = .08f; // Of the filter: takes away what is above 600 Hz.
struct Sounds::Data {
    using Key = std::pair<size_t, size_t>; // The object, and which of its sounds: see soundsOf.
    struct Voice {
        SoundSource sound;
        std::shared_ptr<const SoundClip> clip;
        std::shared_ptr<Music> music; // In place of the clip.
        double at = 0; // In samples. Between two of them with another pitch.
        float pitch = 1, own = 1; // From play(), and of this start: see SoundSource::vary.
        bool on = false, ending = false, played = false; // played: its music is not at the beginning.
        std::optional<Vec3> left;  // Where its object was, when that is gone.
        SoundBus bus = SoundBus::Effects;
        float group = 1;           // From the SoundGroups around it.
        float behind = 0;          // A wall: 1 far from its ends.
        float away = -1, shift = 1; // Meters to the ear, and what its speed does to the pitch.
        float low = 0, high = 0, bright = 1; // The filter that takes the treble away.
        float force = 1, wanted[2]{1, 1}, now[2]{}; // force: from play(). The rest: left and right, from update().
        Vec3 way{0, 0, 1};               // For headphones: to the right, up and ahead.
        std::optional<head::Head> head;  // While it plays for headphones.
        std::optional<SoundWays::Way> around; // The way around walls that it takes, if there is one.
        double looked = -1;              // When that was found, or not.
        Vec3 aside{};                    // From the straight direction to the one that it comes from.
        float detour = 0;                // How loud it is on that way.
    };
    mutable std::mutex lock;
    std::map<Key, Voice> voices;
    static constexpr size_t mostTails = 3; // Of each object.
    std::map<std::string, std::future<std::shared_ptr<const SoundClip>>> loading; // Long sounds. Until then their voices have no clip.
    std::map<std::string, std::shared_ptr<const SoundClip>> blasts; // Those of effects, by file. Null: it cannot be read.
    std::vector<std::pair<Key, Voice>> tails; // Sounds that began again before their end. They go on to it.
    template <class F> void each(F call) {
        for (auto& [i, v] : voices)
            call(i, v);
        for (auto& [i, v] : tails)
            call(i, v);
    }
    template <class F> void layers(F call) {
        for (auto& [i, song] : songs)
            for (auto& l : song.layers)
                call(l);
    }
    void cut(size_t object) { std::erase_if(tails, [&](auto& t) { return t.first.first == object; }); }
    bool paused = false, audible = false, headphones = false;
    SoundWays ways;
    double searched = -1;
    float limit = 1, volume = 1, peak = 0;
    struct Bus { // Of the mixer.
        std::vector<float> sum, room; // room: what sounds at a place, for the hall of all.
        Hall hall;
        float player = 1, level = 1, dull = 0, most = 1; // The last three: of the level, at this moment.
        float now = 1, bright = 1, low[2]{}, limit = 1, peak = 0;
        std::optional<std::map<std::string, float>> tuned;
        bool known = false; // It has values.
    };
    std::array<Bus, size_t(SoundBus::Count)> buses;
    struct Layer { // Of music, see the component MusicLayer.
        size_t slot = 0;
        std::string file;
        std::shared_ptr<const SoundClip> clip;
        int plays = 0;
        float seconds = 0, goal = 0, now = 0, asked = 0; // asked: what the last update wanted.
        std::optional<std::pair<float, uint64_t>> next;  // Another goal, from that sample of the song on.
        uint64_t start = 0;
    };
    struct Song {
        double beat = 0; // Samples.
        int bar = 4;
        uint64_t clock = 0;            // Samples since it began. All layers count from here, so they never drift apart.
        float wanted = 1, loud = 0;    // Of the groups around it, someone who speaks and the pause. Without waiting for a beat.
        bool on = false;
        std::vector<Layer> layers;
        bool ready() const { return std::ranges::all_of(layers, [](auto& l) { return bool(l.clip); }); }
        uint64_t border(int change) const { // The first sample of the next beat or bar.
            if (!change)
                return clock;
            const double length = beat * (change == 2 ? bar : 1);
            uint64_t k = uint64_t(double(clock) / length), at;
            while ((at = uint64_t(std::llround(double(k) * length))) < clock)
                k++;
            return at;
        }
    };
    std::map<size_t, Song> songs; // By object.
    void play(Song& song, int frames);
    std::map<size_t, std::pair<float, float>> groups; // What each SoundGroup does now: its volume, and how dull.
    float music = 1;  // While someone speaks: less.
    double clock = 0; // Of the world, at the last update.
    std::minstd_rand random;
    std::vector<float> sum, room, mono; // room: what sounds at a place, for the hall.
    Hall hall;
    // Reads for all music. It holds what it reads weakly: a voice that goes away ends that.
    std::vector<std::weak_ptr<Music>> reading;
    std::vector<std::shared_ptr<Music>> broken; // These could not be read in parts. update() loads them whole.
    std::condition_variable wake;
    bool stop = false;
    std::thread reader;
    static bool streams(const SoundSource& s) { return s.start != SoundSource::Start::Touch && (s.loop || s.reach <= 0) && fileSize(s.file) > 1'000'000 && extensionOf(s.file) != ".ogg"; } // Windows does not read .ogg in parts.
    std::shared_ptr<Music> song(const SoundSource& s) {
        auto out = std::make_shared<Music>();
        out->file = s.file, out->loop = s.loop;
        reading.push_back(out);
        if (!reader.joinable())
            reader = std::thread([this] { read(); });
        wake.notify_one();
        return out;
    }
    void read();
    ~Data() {
        stream.reset();
        {
            std::lock_guard hold(lock);
            stop = true;
        }
        wake.notify_one();
        if (reader.joinable())
            reader.join();
    }
    std::optional<AudioStream> stream; // Last: its thread uses the rest.
};
void Sounds::Data::read() {
#ifdef _WIN32
    Com com;
    struct Open {
        std::weak_ptr<Music> song;
        ComPtr<IMFSourceReader> reader;
    };
    std::vector<Open> open;
    std::unique_lock hold(lock);
    while (!stop) {
        std::erase_if(open, [](auto& o) { return o.song.expired(); });
        for (auto& s : std::exchange(reading, {}))
            open.push_back({s, nullptr});
        hold.unlock();
        bool all = true; // Each has enough.
        for (size_t k = 0; k < open.size(); k++) {
            auto song = open[k].song.lock();
            if (!song)
                continue;
            auto& reader = open[k].reader;
            try {
                if (!reader)
                    reader = openReader(song->file, readFile(song->file), AudioStream::rate);
                std::optional<double> to;
                {
                    std::lock_guard in(song->lock);
                    to = std::exchange(song->seek, {});
                    if (!to && (song->ended || song->next.size() > size_t(AudioStream::rate) * 2 * 2)) // 2 s.
                        continue;
                }
                auto go = [&](double seconds) {
                    PROPVARIANT at{};
                    at.vt = VT_I8, at.hVal.QuadPart = LONGLONG(seconds * 1e7);
                    check(reader->SetCurrentPosition(GUID_NULL, at), song->file);
                };
                if (to)
                    go(*to);
                std::vector<unsigned char> bytes;
                bool more = true;
                while (more && bytes.size() < size_t(AudioStream::rate)) // A quarter of a second.
                    more = readMore(*reader.Get(), bytes, song->file);
                if (!more && song->loop)
                    go(0);
                std::lock_guard in(song->lock);
                if (song->seek) // It began again while this was reading.
                    more = true;
                else {
                    const size_t before = song->next.size();
                    song->next.resize(before + bytes.size() / 4 * 2);
                    std::memcpy(song->next.data() + before, bytes.data(), bytes.size() / 4 * 4);
                    song->ended = !more && (!song->loop || song->next.empty()); // A file without sound must not repeat for ever.
                }
                all = false;
            } catch (const std::exception&) {
                std::lock_guard again(lock);
                broken.push_back(song), open.erase(open.begin() + ptrdiff_t(k--));
            }
        }
        hold.lock();
        if (all && !stop && reading.empty())
            wake.wait_for(hold, std::chrono::milliseconds(100));
    }
#else
    std::lock_guard hold(lock);
    for (auto& s : std::exchange(reading, {}))
        if (auto song = s.lock())
            broken.push_back(song);
#endif
}
// The layers of an object's Music, with their places in its components.
static std::vector<std::pair<size_t, const Component*>> layersOf(const Object& o) {
    std::vector<std::pair<size_t, const Component*>> out;
    if (!o.components.empty() && findComponent(o, "Music"))
        for (size_t k = 0; k < o.components.size(); k++)
            if (auto& c = o.components[k]; c.type == "MusicLayer" && !c.file.empty())
                out.emplace_back(k, &c);
    return out;
}
SoundClips loadSounds(const Level& level) {
    SoundClips out;
    for (auto& o : level.objects) {
        auto read = [&](const std::string& file) {
            if (!out.contains(file))
                try {
                    out[file] = std::make_shared<const SoundClip>(loadSound(file));
                } catch (const std::exception& e) {
                    warn("audio", "{} has no sound. {}", o.name, e.what());
                }
        };
        for (auto& [slot, s] : soundsOf(o))
            if (!Sounds::Data::streams(s))
                read(s.file);
        for (auto& c : o.components)
            if (c.type == "Effect" && !c.file.empty())
                try {
                    for (auto& p : Effect::of(c.file).parts)
                        if (p.kind == Effect::Kind::Sound)
                            read(p.file);
                } catch (const std::exception&) { // The component says it when it starts.
                }
        for (auto& [slot, c] : layersOf(o)) // Whole, because layers begin at the same sample.
            read(c->file);
    }
    return out;
}
Sounds::Sounds(const Level& level, bool audible) : data(std::make_unique<Data>()) {
    data->audible = audible;
    Level brief; // The level begins without waiting for long music. A sound that starts before it is there begins when it is.
    for (auto& o : level.objects) {
        auto later = [&](const std::string& file) {
            if (!data->loading.contains(file) && fileSize(file) > 1'000'000)
                data->loading[file] = std::async(std::launch::async, [file] { return std::make_shared<const SoundClip>(loadSound(file)); });
            return data->loading.contains(file);
        };
        for (auto& [slot, s] : soundsOf(o))
            if (!Data::streams(s) && !later(s.file))
                brief.objects.push_back({.name = o.name, .sound = s});
        for (auto& [slot, c] : layersOf(o))
            if (!later(c->file))
                brief.objects.push_back({.name = o.name, .components = {Component{"Music"}, *c}});
        for (auto& c : o.components)
            if (c.type == "Effect")
                brief.objects.push_back({.name = o.name, .components = {c}});
    }
    std::vector<size_t> all(level.objects.size());
    for (size_t i = 0; i < all.size(); i++)
        all[i] = i;
    auto clips = loadSounds(brief);
    for (auto& [file, later] : data->loading)
        clips[file] = nullptr;
    add(all, level, clips);
}
void Sounds::add(const std::vector<size_t>& at, const Level& level, const SoundClips& clips) {
    {
        std::lock_guard hold(data->lock);
        data->ways.clear();
        for (auto i : at) {
            data->cut(i);
            for (auto& [slot, s] : soundsOf(level.objects[i])) {
                const auto clip = clips.find(s.file);
                const bool streams = Data::streams(s);
                if (!streams && clip == clips.end())
                    continue;
                auto& v = data->voices[{i, slot}] = {};
                v.sound = s, v.bus = busOf(level.objects[i], s);
                if (streams)
                    v.music = data->song(s);
                else
                    v.clip = clip->second;
                v.sound.loop &= s.start != SoundSource::Start::Touch;
                if (s.reach > 0) // Silent until update() knows where it is.
                    v.wanted[0] = v.wanted[1] = 0;
            }
            for (auto& c : level.objects[i].components)
                if (c.type == "Effect")
                    for (auto& [file, clip] : clips)
                        data->blasts.try_emplace(file, clip);
            Data::Song song;
            for (auto& [slot, c] : layersOf(level.objects[i]))
                if (const auto clip = clips.find(c->file); clip != clips.end())
                    song.layers.push_back({.slot = slot, .file = c->file, .clip = clip->second, .plays = int(valueOf(*c, "plays", 0)), .seconds = valueOf(*c, "seconds", .05f)});
            if (!song.layers.empty()) {
                auto& c = *findComponent(level.objects[i], "Music");
                song.beat = 60. * AudioStream::rate / valueOf(c, "tempo", 120), song.bar = int(valueOf(c, "bar", 4));
                data->songs[i] = std::move(song);
            } else
                data->songs.erase(i);
        }
        if (data->voices.empty() && data->songs.empty())
            return;
    }
    open();
}
void Sounds::open() {
    if (data->audible && !data->stream)
        data->stream.emplace([this](float* samples, int frames) { mix(samples, frames); });
}
// shortcut: a sound that no Effect of the level has is read here, in the middle of the game. Read it on another thread when one is long.
void Sounds::blast(const std::string& file, Vec3 at, float volume, float pitch, float reach) {
    {
        std::lock_guard hold(data->lock);
        auto it = data->blasts.find(file);
        if (it == data->blasts.end()) {
            std::shared_ptr<const SoundClip> clip;
            try {
                clip = std::make_shared<const SoundClip>(loadSound(file));
            } catch (const std::exception& e) {
                warn("audio", "No sound. {}", e.what());
            }
            it = data->blasts.emplace(file, std::move(clip)).first;
        }
        if (!it->second)
            return;
        constexpr Data::Key nobody{size_t(-1), size_t(-1)};
        auto same = [&](auto& t) { return t.first == nobody; };
        if (std::ranges::count_if(data->tails, same) >= 32)
            data->tails.erase(std::ranges::find_if(data->tails, same)); // The oldest.
        auto& v = data->tails.emplace_back(nobody, Data::Voice{}).second;
        v.sound.file = file, v.sound.loop = false, v.sound.volume = volume, v.sound.reach = reach, v.clip = it->second, v.left = at, v.on = true;
        v.pitch = std::clamp(pitch, .1f, 4.f);
        if (reach > 0) // Silent until update() knows where it is.
            v.wanted[0] = v.wanted[1] = 0;
    }
    open();
}
void Sounds::remove(const std::vector<size_t>& at) {
    std::lock_guard hold(data->lock);
    data->ways.clear();
    for (auto i : at)
        std::erase_if(data->voices, [&](auto& v) { return v.first.first == i; }), data->cut(i), data->songs.erase(i);
}
void Sounds::leave(const std::vector<size_t>& at, Components& world) {
    hear(world);
    {
        std::lock_guard hold(data->lock);
        for (auto i : at) {
            const auto place = world.position(i);
            for (auto& [key, v] : data->voices)
                if (key.first == i && v.on && !v.sound.loop)
                    data->tails.emplace_back(key, v);
            for (auto& [key, v] : data->tails)
                if (key.first == i)
                    key.first = size_t(-1), v.left = place;
        }
    }
    remove(at);
}
void Sounds::copy(size_t from, size_t to) {
    std::lock_guard hold(data->lock);
    std::vector<std::pair<Data::Key, Data::Voice>> made;
    for (auto& [key, of] : data->voices)
        if (key.first == from) {
            auto& v = made.emplace_back(Data::Key{to, key.second}, Data::Voice{}).second;
            v.sound = of.sound, v.clip = of.clip, v.bus = of.bus;
            if (of.music)
                v.music = data->song(v.sound);
            if (v.sound.reach > 0)
                v.wanted[0] = v.wanted[1] = 0;
        }
    for (auto& [key, v] : made)
        data->voices.insert_or_assign(key, std::move(v));
    if (auto it = data->songs.find(from); it != data->songs.end()) {
        auto song = it->second;
        song.clock = 0, song.loud = 0, song.on = false;
        for (auto& l : song.layers)
            l.goal = l.now = l.asked = 0, l.next.reset();
        data->songs[to] = std::move(song);
    }
}
Sounds::~Sounds() = default;
// How much the walls between two places take away, 0 to 1. Sound that goes a little out of its way, around a corner or through a
// door, loses less. It looks 1 and 2.5 m beside the wall that it hits. SoundWays finds the longer ways.
static float behindWall(Components& world, const Camera& ear, Vec3 from, Vec3 to, size_t sound) {
    auto wall = [&](Vec3 a, Vec3 b) { return SoundWays::wall(world, a, b, sound); };
    if (!wall(from, to))
        return 0;
    const auto hit = world.physics().raycast(from, to - from, length(to - from), 0xffff, sound);
    const Vec3 way = unit(to - from), at = from + way * std::max(0.f, hit->distance - .02f);
    const Vec3 side = unit(cross(ear.ortho > 0 ? ear.target - ear.eye : std::abs(way.y) < .9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, way));
    const Vec3 up = ear.ortho > 0 ? side : cross(way, side); // In a flat view, nothing goes past in front of the level.
    float least = 1;
    for (float beside : {1.f, 2.5f})
        for (auto& d : {side, side * -1.f, up, up * -1.f}) {
            const Vec3 corner = at + d * beside;
            const float detour = (length(corner - from) + length(to - corner) - length(to - from)) / 2; // 2 m more is as bad as the wall.
            if (detour < least && !wall(from, corner) && !wall(corner, to))
                least = std::max(0.f, detour);
        }
    return least;
}
void Sounds::update(Components& world, const std::vector<Matrix>& places, const Camera& ear, bool paused) {
    auto ahead = ear.target - ear.eye;
    Vec3 right = unit(cross(ear.up, ahead));
    // The smallest Echo around the ear.
    std::pair<float, float> echo{0, 1};
    float least = INFINITY;
    for (size_t i = 0; i < world.size(); i++)
        if (auto* c = world.object(i).components.empty() ? nullptr : findComponent(world.object(i), "Echo"); c && !world.hidden().contains(i)) {
            const auto m = world.pose(i);
            const Vec3 to = (ear.ortho > 0 ? ear.target : ear.eye) - Vec3{m.m[12], m.m[13], m.m[14]};
            bool inside = true;
            float size = 1;
            for (int k : {0, 4, 8}) {
                const Vec3 axis{m.m[k], m.m[k + 1], m.m[k + 2]};
                inside &= std::abs(dot(to, axis)) <= dot(axis, axis) / 2, size *= length(axis);
            }
            if (inside && size < least)
                least = size, echo = {valueOf(*c, "strength", .4f), valueOf(*c, "seconds", 1.5f)};
        }
    {
        std::lock_guard hold(data->lock);
        data->hall.wanted = echo.first;
        if (echo.first > 0)
            data->hall.seconds = echo.second;
        for (auto& song : std::exchange(data->broken, {})) {
            data->each([&](auto&, auto& v) { if (v.music == song) v.music = nullptr; });
            if (!data->loading.contains(song->file))
                data->loading[song->file] = std::async(std::launch::async, [file = song->file] { return std::make_shared<const SoundClip>(loadSound(file)); });
        }
        std::erase_if(data->loading, [&](auto& l) {
            auto& [file, later] = l;
            if (later.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return false;
            try {
                const auto clip = later.get();
                data->each([&](auto&, auto& v) { if (v.sound.file == file && !v.music) v.clip = clip; });
                data->layers([&](auto& l) { if (l.file == file) l.clip = clip; });
            } catch (const std::exception& e) {
                warn("audio", "No sound. {}", e.what());
                std::erase_if(data->voices, [&](auto& v) { return v.second.sound.file == file; });
                std::erase_if(data->tails, [&](auto& t) { return t.second.sound.file == file; });
                for (auto& [i, song] : data->songs)
                    std::erase_if(song.layers, [&](auto& l) { return l.file == file; });
            }
            return true;
        });
        data->paused = paused;
        const auto& air = world.air();
        const float passed = std::clamp(float(air.seconds - std::exchange(data->clock, air.seconds)), 0.f, .1f);
        float quiet = 1, fade = .4f;
        std::map<size_t, float> loud; // Of what speaks.
        data->each([&](auto& key, auto& v) {
            if (key.first >= world.size() || world.object(key.first).components.empty())
                return;
            auto& o = world.object(key.first);
            const bool plays = v.on && !v.ending && !paused;
            if (auto* c = findComponent(o, "Speech"))
                fade = valueOf(*c, "seconds", .4f), quiet = plays ? std::min(quiet, valueOf(*c, "music", .3f)) : quiet;
            if (!findComponent(o, "Lips"))
                return;
            float sum = 0;
            constexpr size_t part = AudioStream::rate / 25;
            auto measure = [&](const std::vector<short>& s) {
                for (size_t k = size_t(v.at) * 2, end = std::min(s.size(), k + part * 2); k < end; k++)
                    sum += float(s[k]) * float(s[k]) / (32768.f * 32768.f);
            };
            if (plays && v.music) {
                std::lock_guard in(v.music->lock);
                measure(v.music->next);
            } else if (plays && v.clip)
                measure(v.clip->samples);
            auto& most = loud[key.first];
            most = std::max(most, std::sqrt(sum / float(part * 2)) * v.sound.volume * v.force);
        });
        for (auto [object, now] : loud)
            world.voice(object, now);
        data->music += std::clamp(quiet - data->music, -passed / fade, passed / fade);
        for (size_t i = 0; i < world.size(); i++)
            if (auto* c = world.object(i).components.empty() ? nullptr : findComponent(world.object(i), "SoundGroup")) {
                const int channel = int(valueOf(*c, "channel", 0));
                const bool on = !channel || world.on(channel);
                const float loud = (on ? valueOf(*c, "volume", 1) : 1) * (c->text.empty() ? 1 : std::clamp(world.kept(c->text, 1), 0.f, 1.f)), dull = on ? valueOf(*c, "dull", 0) : 0;
                const float step = passed / std::max(valueOf(*c, "seconds", .5f), .001f);
                auto [it, first] = data->groups.try_emplace(i, loud, dull);
                it->second.first += std::clamp(loud - it->second.first, -step, step), it->second.second += std::clamp(dull - it->second.second, -step, step);
            } else
                data->groups.erase(i);
        std::array<const std::map<std::string, float>*, size_t(SoundBus::Count)> always{}, some{}; // The settings of each channel of the mixer. some: with a channel that is on. They win.
        for (size_t k = 0; k < data->buses.size(); k++)
            if (data->buses[k].tuned)
                always[k] = &*data->buses[k].tuned;
        for (size_t i = 0; i < world.size(); i++)
            for (auto& c : world.object(i).components)
                if (c.type == "SoundBus") {
                    const auto k = std::min(size_t(valueOf(c, "bus", 0)), size_t(SoundBus::Count) - 1);
                    const int channel = int(valueOf(c, "channel", 0));
                    if (channel ? world.on(channel) : !always[k])
                        (channel ? some : always)[k] = &c.values;
                }
        for (size_t k = 0; k < data->buses.size(); k++) {
            auto& bus = data->buses[k];
            const auto* from = some[k] ? some[k] : always[k];
            auto of = [&](const char* name, float normal) {
                if (!from)
                    return normal;
                auto it = from->find(name);
                return it == from->end() ? normal : it->second;
            };
            const float level = of("volume", 1), dull = of("dull", 0), back = of("echo", 0), most = of("most", 1), seconds = bus.tuned && !some[k] ? .05f : of("seconds", .5f);
            const float step = std::exchange(bus.known, true) ? passed / std::max(seconds, .001f) : 1;
            bus.level += std::clamp(level - bus.level, -step, step), bus.dull += std::clamp(dull - bus.dull, -step, step), bus.most += std::clamp(most - bus.most, -step, step);
            bus.hall.wanted = back;
            if (back > 0)
                bus.hall.seconds = of("tail", 1.5f);
        }
        for (auto& [i, song] : data->songs) {
            if (i >= world.size() || !song.ready())
                continue;
            auto& o = world.object(i);
            auto* c = findComponent(o, "Music");
            const int channel = c ? int(valueOf(*c, "channel", 0)) : 0;
            const bool on = c && !world.hidden().contains(i) && (!channel || world.on(channel));
            song.on |= on;
            song.wanted = paused ? 0 : data->music;
            for (int at = int(i); at >= 0 && size_t(at) < world.size(); at = world.object(size_t(at)).parent)
                if (auto it = data->groups.find(size_t(at)); it != data->groups.end())
                    song.wanted *= it->second.first; // shortcut: how dull a group is does not count for layers. Use a SoundBus.
            bool heard = false;
            for (auto& l : song.layers) {
                auto& part = o.components.at(l.slot);
                const int with = int(valueOf(part, "channel", 0)), change = int(valueOf(part, "change", 2));
                const float want = !on || (with && !world.on(with)) ? 0 : valueOf(part, "volume", 1) * (part.text.empty() ? 1 : std::clamp(world.kept(part.text, 0), 0.f, 1.f));
                const float before = std::exchange(l.asked, want);
                if (l.plays == 2) {
                    if (want > 0 && before == 0)
                        l.next = {want, song.border(change)};
                } else if (l.next)
                    l.next->first = want;
                else if (l.goal > 0 && want > 0) // It is here already: louder or softer without waiting.
                    l.goal = want;
                else if (want != l.goal)
                    l.next = {want, song.border(change)};
                heard |= l.next || l.goal > 0 || l.now > 0;
            }
            if (!on && !heard)
                song.on = false, song.clock = 0;
        }
        const bool walled = world.air().walls < 1;
        if (!walled)
            data->ways.clear();
        else if (data->ways.look(world, air.seconds))
            data->each([&](auto&, auto& v) { v.looked = -1; });
        Data::Voice* due = nullptr; // Finds its way anew in this frame: the one that waited the longest.
        size_t dueObject = 0;
        const Vec3 ears = ear.ortho > 0 ? ear.target : ear.eye;
        auto placeOf = [&](size_t i, const Data::Voice& v) {
            if (v.left)
                return *v.left;
            const auto& m = places.at(i).m;
            Vec3 at{m[12], m[13], m[14]};
            for (int k = 0; v.sound.box && k < 12; k += 4) // The point of the box that is nearest to the ear.
                if (const Vec3 axis{m[k], m[k + 1], m[k + 2]}; dot(axis, axis) > 0)
                    at = at + axis * std::clamp(dot(ears - Vec3{m[12], m[13], m[14]}, axis) / dot(axis, axis), -.5f, .5f);
            return at;
        };
        const bool under = ear.ortho <= 0 && world.water(ear.eye).value_or(-INFINITY) > ear.eye.y; // The ear is in water: all is dull.
        data->each([&](auto& key, auto& v) {
            const size_t i = key.first;
            if (v.sound.reach > 0) {
                Vec3 way = placeOf(i, v) - ears; // A flat view hears from its middle.
                float far0 = length(way), loud = std::clamp(1 - far0 / v.sound.reach, 0.f, 1.f);
                if (passed > 0) {
                    const float speed = v.away >= 0 ? (far0 - v.away) / passed : 0;
                    const float to = air.doppler > 0 && std::abs(speed) < 150 ? std::clamp(343 / std::max(343 + speed * air.doppler, 1.f), .5f, 2.f) : 1; // Faster than that is a jump.
                    v.shift = engine::mix(v.shift, to, 1 - std::exp(-12 * passed)), v.away = far0;
                }
                v.behind = 0;
                Vec3 from = far0 > 1e-3f ? way * (1 / far0) : Vec3{}, aside{};
                float detour = 0;
                if (const float walls = world.air().walls; walls < 1 && loud > 0 && far0 > .1f) {
                    v.behind = behindWall(world, ear, ears, ears + way, i);
                    loud *= 1 - v.behind * (1 - std::sqrt(walls)); // Its square is the volume.
                    if (v.behind > 0) {
                        if (v.around && !v.around->stands(world, ears, ears + way, i))
                            v.around.reset(), v.looked = -1;
                        if (v.on && air.seconds - v.looked > .25 && (!due || v.looked < due->looked))
                            due = &v, dueObject = i;
                        if (v.around) {
                            v.around->measure(ears, ears + way);
                            detour = std::max(0.f, 1 - v.around->length / v.sound.reach) * std::exp(-.12f * v.around->turn);
                            aside = unit(v.around->bends.empty() ? way : v.around->bends.front() - ears) - from;
                        }
                    } else
                        v.around.reset(), v.looked = -1;
                }
                const float soon = passed > 0 && v.away >= 0 && v.detour + detour > 0 ? 1 - std::exp(-10 * passed) : 1;
                v.detour = engine::mix(v.detour, detour, soon);
                if (v.detour > 1e-3f) {
                    const float a = loud * loud, b = v.detour * v.detour, share = b * b / (a * a + b * b);
                    if (detour > 0)
                        v.aside = v.aside + (aside - v.aside) * soon;
                    from = unit(from + v.aside * share, from);
                    if (v.behind > 0)
                        v.behind = engine::mix(v.behind, std::min(v.behind, .25f * (v.around ? v.around->turn : 1)), share);
                    loud = std::max(loud, v.detour);
                } else
                    v.aside = {};
                from = from * std::min(far0, 1.f); // Within a meter it moves to the middle.
                const float side = dot(from, right);
                if (under)
                    v.behind = std::max(v.behind, .9f);
                if (data->headphones) {
                    const Vec3 front = unit(ahead), up = cross(front, right);
                    v.way = {side, dot(from, up), dot(from, front) + 1 - std::min(far0, 1.f)};
                    v.wanted[0] = v.wanted[1] = loud * loud;
                } else {
                    v.wanted[0] = loud * loud * std::cos((side + 1) * pi / 4) * 1.4142f;
                    v.wanted[1] = loud * loud * std::sin((side + 1) * pi / 4) * 1.4142f;
                }
            }
            if (v.sound.loop && world.hidden().contains(i))
                v.wanted[0] = v.wanted[1] = 0;
            else if (v.sound.reach <= 0)
                v.wanted[0] = v.wanted[1] = v.bus == SoundBus::Music ? data->music : 1, v.behind = 0;
            if (!data->groups.empty() && !v.left) // A sound without its object keeps what it had.
                for (int at = (v.group = 1, int(i)); at >= 0 && size_t(at) < world.size(); at = world.object(size_t(at)).parent)
                    if (auto it = data->groups.find(size_t(at)); it != data->groups.end())
                        v.group *= it->second.first, v.behind = std::max(v.behind, it->second.second);
            for (float& w : v.wanted)
                w *= v.group;
        });
        if (due && std::abs(air.seconds - data->searched) > .02) { // shortcut: one search in 20 ms. With many sounds behind walls, each waits for its turn.
            const Vec3 at = placeOf(dueObject, *due);
            int flat = -1;
            if (ear.ortho > 0)
                flat = std::abs(ahead.x) > std::max(std::abs(ahead.y), std::abs(ahead.z)) ? 0 : std::abs(ahead.y) > std::abs(ahead.z) ? 1 : 2;
            SoundWays::Way way;
            const auto found = data->ways.find(world, ears, at, dueObject, std::min(due->sound.reach, 60.f), flat, way);
            if (found == SoundWays::Found::Yes)
                due->around = std::move(way);
            else if (found == SoundWays::Found::No)
                due->around.reset();
            if (found != SoundWays::Found::Later)
                due->looked = data->searched = air.seconds;
        }
    }
    hear(world);
}
void Sounds::hear(Components& world) {
    for (auto& e : world.sounds())
        if (!e.file.empty())
            blast(e.file, e.at, e.volume, e.pitch, e.reach);
        else if (e.keep) {
            std::lock_guard hold(data->lock);
            if (auto it = data->voices.find({e.object, e.slot}); it != data->voices.end())
                it->second.force = e.volume, it->second.pitch = e.pitch > 0 ? e.pitch : it->second.pitch; // mix() goes there without a jump.
        } else
            play(e.object, e.volume, e.from, e.pitch, e.slot);
}
void Sounds::play(size_t object, float volume, float from, float pitch, size_t slot) {
    std::lock_guard hold(data->lock);
    const Data::Key key{object, slot};
    auto it = data->voices.find(key);
    if (it == data->voices.end())
        return;
    auto& v = it->second;
    if (volume <= 0) {
        data->each([&](auto& i, auto& any) { any.ending |= i == key; });
        return;
    }
    if (v.on && !v.ending && !v.sound.loop && v.at < AudioStream::rate / 20 && volume <= v.force)
        return; // A body that rattles gives many hits.
    if (v.on && !v.ending && !v.sound.loop && !v.music) {
        auto same = [&](auto& t) { return t.first == key; };
        if (size_t(std::count_if(data->tails.begin(), data->tails.end(), same)) >= Data::mostTails)
            data->tails.erase(std::find_if(data->tails.begin(), data->tails.end(), same)); // The oldest.
        data->tails.emplace_back(key, v);
    }
    if (v.music) {
        std::lock_guard in(v.music->lock);
        if (v.played || from > 0) // Else it already has its beginning.
            v.music->seek = from, v.music->next.clear(), v.music->ended = false, data->wake.notify_one();
        from = 0, v.played = true;
    }
    v.on = true, v.ending = false, v.at = std::floor(double(from) * AudioStream::rate), v.pitch = pitch, v.force = volume, v.low = v.high = 0, v.bright = std::pow(dullest, v.behind);
    v.own = 1 + v.sound.vary * (float(data->random() % 2001) / 1000 - 1);
    for (int c : {0, 1})
        v.now[c] = v.wanted[c] * v.force * v.sound.volume; // At once: a fade would soften a knock.
}
size_t Sounds::playing() const {
    std::lock_guard hold(data->lock);
    size_t more = data->tails.size();
    data->layers([&](auto& l) { more += l.now > 0; });
    return size_t(std::count_if(data->voices.begin(), data->voices.end(), [](auto& v) { return v.second.on; })) + more;
}
std::vector<MemoryUse> Sounds::memory() const {
    std::lock_guard hold(data->lock);
    std::map<std::string, size_t> files;
    auto add = [&](const std::string& file, const std::shared_ptr<const SoundClip>& clip) {
        if (clip)
            files[file] = clip->samples.capacity() * sizeof(short);
    };
    data->each([&](auto&, auto& v) { add(v.sound.file, v.clip); });
    data->layers([&](auto& l) { add(l.file, l.clip); });
    std::vector<MemoryUse> out;
    for (auto& [file, bytes] : files)
        out.push_back({"Sound", file, bytes, false});
    return out;
}
void Sounds::volume(float volume) {
    std::lock_guard hold(data->lock);
    data->volume = std::clamp(volume, 0.f, 1.f);
}
void Sounds::headphones(bool on) {
    std::lock_guard hold(data->lock);
    data->headphones = on;
}
void Sounds::volume(SoundBus bus, float volume) {
    std::lock_guard hold(data->lock);
    data->buses.at(size_t(bus)).player = std::clamp(volume, 0.f, 1.f);
}
void Sounds::tune(SoundBus bus, std::map<std::string, float> values) {
    std::lock_guard hold(data->lock);
    auto& tuned = data->buses.at(size_t(bus)).tuned;
    values.empty() ? tuned.reset() : void(tuned = std::move(values));
}
std::array<float, size_t(SoundBus::Count) + 1> Sounds::levels() {
    std::lock_guard hold(data->lock);
    std::array<float, size_t(SoundBus::Count) + 1> out{};
    for (size_t k = 0; k < data->buses.size(); k++)
        out[k] = std::exchange(data->buses[k].peak, 0.f);
    out.back() = std::exchange(data->peak, 0.f);
    return out;
}
void Sounds::Data::play(Song& song, int frames) {
    if (!song.on || !song.ready() || (paused && song.loud == 0))
        return;
    auto& sum = buses[size_t(SoundBus::Music)].sum;
    const float to = (paused ? 0 : song.wanted) * volume;
    if (!song.clock) // At once: a fade would soften its first beat.
        song.loud = to;
    const float step = (to - song.loud) / float(frames);
    for (auto& l : song.layers) {
        const auto& s = l.clip->samples;
        const uint64_t length = s.size() / 2;
        const float fade = l.seconds > 0 ? 1 / (l.seconds * AudioStream::rate) : 1;
        for (int k = 0; k < frames; k++) {
            const uint64_t t = song.clock + uint64_t(k);
            if (l.next && t >= l.next->second) {
                l.goal = l.next->first;
                if (l.goal > 0 && (l.plays == 2 || l.now == 0))
                    l.start = l.next->second;
                l.next.reset();
            }
            l.now += std::clamp(l.goal - l.now, -fade, fade);
            if (l.now <= 0 || !length)
                continue;
            uint64_t at = l.plays ? t - l.start : t;
            if (at >= length && l.plays == 2) {
                l.goal = l.now = 0;
                continue;
            }
            at %= length;
            const float loud = l.now * (song.loud + step * float(k)) / 32768;
            sum[size_t(k) * 2] += float(s[at * 2]) * loud, sum[size_t(k) * 2 + 1] += float(s[at * 2 + 1]) * loud;
        }
    }
    song.loud = to, song.clock += uint64_t(frames);
}
void Sounds::mix(float* samples, int frames) {
    std::lock_guard hold(data->lock);
    auto& sum = data->sum;
    sum.assign(size_t(frames) * 2, 0), data->room.assign(size_t(frames), 0);
    for (auto& bus : data->buses)
        bus.sum.assign(size_t(frames) * 2, 0), bus.room.assign(size_t(frames), 0);
    data->each([&](auto&, auto& v) {
        auto &sum = data->buses[size_t(v.bus)].sum, &room = data->buses[size_t(v.bus)].room;
        if (!v.on || (!v.clip && !v.music))
            return;
        std::unique_lock<std::mutex> in;
        if (v.music)
            in = std::unique_lock(v.music->lock);
        const auto& s = v.music ? v.music->next : v.clip->samples;
        const size_t length = s.size() / 2;
        if (v.at >= double(length) && (!v.music || v.music->ended)) // It would begin after its end.
            return void(v.on = v.ending = false);
        if (!length)
            return; // Not read yet.
        const bool quiet = data->paused || v.ending;
        if (data->paused && v.now[0] == 0 && v.now[1] == 0)
            return; // It stays where it is.
        float goal[2], step[2];
        for (int c : {0, 1}) // Reaches the new loudness at the end of the block, without a click.
            goal[c] = quiet ? 0 : v.wanted[c] * v.force * v.sound.volume * data->volume, step[c] = (goal[c] - v.now[c]) / float(frames);
        const float bright = std::pow(dullest, v.behind), change = (bright - v.bright) / float(frames);
        if (v.sound.reach > 0 && data->headphones) {
            if (!v.head)
                v.head.emplace();
            v.head->block(head::way(v.way.x, v.way.y, v.way.z), frames);
        } else
            v.head.reset();
        for (int k = 0; k < frames && v.on; k++) {
            if (v.music && v.at >= double(length))
                break; // The rest is not there yet, or that was all.
            const size_t i = size_t(v.at), after = i + 1 < length ? i + 1 : v.sound.loop && !v.music ? 0 : i;
            const float part = float(v.at - double(i));
            float left = engine::mix(float(s[i * 2]), float(s[after * 2]), part) / 32768, right = engine::mix(float(s[i * 2 + 1]), float(s[after * 2 + 1]), part) / 32768;
            if (v.sound.reach > 0) // A place in the world has one ear's worth of sound, not a stereo width.
                left = right = v.low += ((left + right) / 2 - v.low) * (v.bright + change * float(k));
            else if (v.bright < 1 || bright < 1)
                left = v.low += (left - v.low) * (v.bright + change * float(k)), right = v.high += (right - v.high) * (v.bright + change * float(k));
            if (v.sound.reach > 0)
                room[size_t(k)] += left * (v.now[0] + v.now[1] + (step[0] + step[1]) * float(k)) / 2;
            if (v.head) {
                const auto both = (*v.head)(left);
                left = both[0], right = both[1];
            }
            sum[size_t(k) * 2] += left * (v.now[0] + step[0] * float(k));
            sum[size_t(k) * 2 + 1] += right * (v.now[1] + step[1] * float(k));
            if ((v.at += double(v.pitch) * v.own * v.shift) >= double(length) && !v.music)
                v.at = std::fmod(v.at, double(length)), v.on = v.sound.loop;
        }
        if (v.music) {
            const size_t used = std::min(size_t(v.at), length);
            v.music->next.erase(v.music->next.begin(), v.music->next.begin() + ptrdiff_t(used * 2)), v.at -= double(used);
        }
        v.now[0] = goal[0], v.now[1] = goal[1], v.bright = bright;
        if (v.ending)
            v.on = v.ending = false;
    });
    std::erase_if(data->tails, [](auto& t) { return !t.second.on; });
    for (auto& [i, song] : data->songs)
        data->play(song, frames);
    for (auto& bus : data->buses) {
        auto& wave = bus.sum;
        const float gain = bus.level * bus.player, bright = std::pow(dullest, bus.dull);
        const float up = (gain - bus.now) / float(frames), clear = (bright - bus.bright) / float(frames);
        if (gain != 1 || bus.now != 1)
            for (int k = 0; k < frames; k++) {
                const float g = bus.now + up * float(k);
                wave[size_t(k) * 2] *= g, wave[size_t(k) * 2 + 1] *= g, bus.room[size_t(k)] *= g;
            }
        if (bright < 1 || bus.bright < 1)
            for (int k = 0; k < frames; k++)
                for (size_t c : {0, 1}) {
                    float& x = wave[size_t(k) * 2 + c];
                    x = bus.low[c] += (x - bus.low[c]) * (bus.bright + clear * float(k));
                }
        bus.now = gain, bus.bright = bright;
        if (bus.hall.wanted > 0 || bus.hall.left > 0) {
            data->mono.resize(size_t(frames));
            for (size_t k = 0; k < size_t(frames); k++)
                data->mono[k] = (wave[k * 2] + wave[k * 2 + 1]) / 2;
            bus.hall.add(data->mono, wave.data(), frames);
        }
        float peak = 0;
        for (float x : wave)
            peak = std::max(peak, std::abs(x));
        const float before = bus.limit, after = bus.most < 1 ? std::min({1.f, bus.most / std::max(peak, 1e-6f), before + .02f}) : 1, scale = std::min(after, before); // As that of everything, below.
        bus.limit = after, bus.peak = std::max(bus.peak, peak * scale);
        for (size_t k = 0; k < wave.size(); k++)
            sum[k] += wave[k] * scale;
        for (size_t k = 0; k < bus.room.size(); k++)
            data->room[k] += bus.room[k] * scale;
    }
    data->hall.add(data->room, sum.data(), frames);
    float peak = 0;
    for (float x : sum)
        peak = std::max(peak, std::abs(x));
    const float before = data->limit, after = std::min({1.f, .95f / std::max(peak, 1e-6f), before + .02f}); // Down at once, up slowly.
    data->limit = after, data->peak = std::max(data->peak, peak * std::min(after, before));
    for (size_t k = 0; k < sum.size(); k++)
        samples[k] += sum[k] * std::min(after, before);
}
} // namespace engine
