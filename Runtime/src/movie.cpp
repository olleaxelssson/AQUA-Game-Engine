#include <engine/movie.hpp>
#include "gif.hpp"
#include <algorithm>
#include <cstring>
#include <format>
#include <mutex>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <codecapi.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#endif
namespace engine {
#ifdef _WIN32
using Microsoft::WRL::ComPtr;
namespace {
void check(HRESULT r, const char* what) {
    if (FAILED(r))
        throw std::runtime_error(std::format("Windows cannot make the movie: {} ({:08x})", what, uint32_t(r)));
}
struct Encoders { // Loaded by name, as in audio.cpp: Windows N comes without them.
    decltype(&MFStartup) startup;
    decltype(&MFCreateMediaType) type;
    decltype(&MFCreateMemoryBuffer) memory;
    decltype(&MFCreateSample) sample;
    decltype(&MFCreateSinkWriterFromURL) writer;
    Encoders() {
        const HMODULE platform = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), files = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!platform || !files)
            throw std::runtime_error("This Windows has no Media Feature Pack, so it cannot make movies");
        auto get = [](HMODULE from, const char* name, auto& to) { to = reinterpret_cast<std::remove_reference_t<decltype(to)>>(GetProcAddress(from, name)); };
        get(platform, "MFStartup", startup), get(platform, "MFCreateMediaType", type), get(platform, "MFCreateMemoryBuffer", memory), get(platform, "MFCreateSample", sample);
        get(files, "MFCreateSinkWriterFromURL", writer);
        check(startup(MF_VERSION, MFSTARTUP_FULL), "it does not start");
    }
};
const Encoders& encoders() {
    static const Encoders all;
    return all;
}
constexpr LONGLONG second = 10'000'000;
constexpr uint32_t gifSide = 640, gifEach = 3, gifTime = 5; // At most so wide, one of three pictures, and each for 5/100 s.
} // namespace
struct Movie::Data {
    uint32_t width, height;
    std::mutex lock;
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IMFSinkWriter> writer;
    DWORD seen = 0, heard = 0;
    size_t pictures = 0, samples = 0;
    GifWriter gif{};
    std::vector<uint8_t> pixels; // Of the GIF: smaller, and red comes first.
    uint32_t part = 1;           // Pixels of the movie, along each side, in one of the GIF.
    ~Data() {
        gifEnd(&gif);
        writer.Reset();
        if (SUCCEEDED(com))
            CoUninitialize();
    }
    template <class F> void write(DWORD stream, DWORD bytes, LONGLONG from, LONGLONG to, F&& fill) {
        ComPtr<IMFMediaBuffer> buffer;
        ComPtr<IMFSample> sample;
        BYTE* into = nullptr;
        check(encoders().memory(bytes, &buffer), "no memory");
        check(buffer->Lock(&into, nullptr, nullptr), "no memory");
        fill(into);
        buffer->Unlock(), buffer->SetCurrentLength(bytes);
        check(encoders().sample(&sample), "no memory");
        sample->AddBuffer(buffer.Get()), sample->SetSampleTime(from), sample->SetSampleDuration(to - from);
        check(writer->WriteSample(stream, sample.Get()), "a write failed");
    }
};
Movie::Movie(const std::filesystem::path& file, uint32_t width, uint32_t height) : data(std::make_unique<Data>()) {
    auto& d = *data;
    if (!width || !height || width % 2 || height % 2)
        throw std::invalid_argument("A movie needs even numbers of pixels");
    d.width = width, d.height = height;
    if (file.extension() == ".gif") {
        d.part = (std::max(width, height) + gifSide - 1) / gifSide;
        d.pixels.resize(size_t(width / d.part) * (height / d.part) * 4, 255);
        if (!gifBegin(&d.gif, file, width / d.part, height / d.part, gifTime))
            throw std::runtime_error("Cannot write " + file.string());
        return;
    }
    auto& all = encoders();
    check(all.writer(file.c_str(), nullptr, nullptr, &d.writer), "the file cannot be made");
    auto type = [&](const GUID& major, const GUID& sub) {
        ComPtr<IMFMediaType> t;
        check(all.type(&t), "no memory");
        t->SetGUID(MF_MT_MAJOR_TYPE, major), t->SetGUID(MF_MT_SUBTYPE, sub);
        if (major == MFMediaType_Video) {
            t->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
            MFSetAttributeSize(t.Get(), MF_MT_FRAME_SIZE, width, height);
            MFSetAttributeRatio(t.Get(), MF_MT_FRAME_RATE, rate, 1), MFSetAttributeRatio(t.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
        } else
            t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, AudioStream::rate), t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2), t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        return t;
    };
    auto picture = type(MFMediaType_Video, MFVideoFormat_H264);
    picture->SetUINT32(MF_MT_AVG_BITRATE, uint32_t(std::min(uint64_t(width) * height * rate / 5, uint64_t(100'000'000)))); // 25 Mbit/s for 1080p.
    picture->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
    picture->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709), picture->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709), picture->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
    check(d.writer->AddStream(picture.Get(), &d.seen), "no H.264 encoder");
    auto pixels = type(MFMediaType_Video, MFVideoFormat_RGB32);
    pixels->SetUINT32(MF_MT_DEFAULT_STRIDE, width * 4); // From the top down.
    check(d.writer->SetInputMediaType(d.seen, pixels.Get(), nullptr), "the encoder does not take this size");
    auto sound = type(MFMediaType_Audio, MFAudioFormat_AAC);
    sound->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000);
    check(d.writer->AddStream(sound.Get(), &d.heard), "no AAC encoder");
    auto pcm = type(MFMediaType_Audio, MFAudioFormat_PCM);
    pcm->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4), pcm->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, AudioStream::rate * 4);
    check(d.writer->SetInputMediaType(d.heard, pcm.Get(), nullptr), "the encoder does not take the sound");
    check(d.writer->BeginWriting(), "it does not begin");
}
Movie::~Movie() = default;
void Movie::picture(const void* pixels, uint32_t pitch, bool upsideDown) {
    auto& d = *data;
    std::scoped_lock hold(d.lock);
    if (d.gif.f) {
        if (d.pictures++ % gifEach)
            return;
        const uint32_t wide = d.width / d.part, high = d.height / d.part, all = d.part * d.part;
        for (uint32_t y = 0; y < high; y++)
            for (uint32_t x = 0; x < wide; x++) {
                uint32_t sum[3] = {};
                for (uint32_t j = y * d.part; j < (y + 1) * d.part; j++)
                    for (uint32_t i = x * d.part; i < (x + 1) * d.part; i++)
                        for (uint32_t c = 0; c < 3; c++)
                            sum[c] += static_cast<const uint8_t*>(pixels)[size_t(upsideDown ? d.height - 1 - j : j) * pitch + size_t(i) * 4 + 2 - c];
                for (uint32_t c = 0; c < 3; c++)
                    d.pixels[(size_t(y) * wide + x) * 4 + c] = uint8_t((sum[c] + all / 2) / all);
            }
        gifWriteFrame(&d.gif, d.pixels.data(), wide, high, gifTime, false);
        return;
    }
    const auto at = LONGLONG(d.pictures) * second / rate, to = LONGLONG(d.pictures + 1) * second / rate;
    d.write(d.seen, d.width * d.height * 4, at, to, [&](BYTE* into) {
        for (uint32_t y = 0; y < d.height; y++)
            std::memcpy(into + size_t(y) * d.width * 4, static_cast<const BYTE*>(pixels) + size_t(upsideDown ? d.height - 1 - y : y) * pitch, size_t(d.width) * 4);
    });
    d.pictures++;
}
void Movie::sound(const float* samples, int frames) {
    auto& d = *data;
    std::scoped_lock hold(d.lock);
    if (d.gif.f)
        return;
    const auto at = LONGLONG(d.samples) * second / AudioStream::rate, to = LONGLONG(d.samples + size_t(frames)) * second / AudioStream::rate;
    d.write(d.heard, DWORD(frames) * 4, at, to, [&](BYTE* into) {
        for (int i = 0; i < frames * 2; i++) {
            const auto v = short(std::clamp(samples[i], -1.f, 1.f) * 32000);
            std::memcpy(into + i * 2, &v, 2);
        }
    });
    d.samples += size_t(frames);
}
size_t Movie::pictures() const {
    std::scoped_lock hold(data->lock);
    return data->pictures;
}
void Movie::finish() {
    std::scoped_lock hold(data->lock);
    if (data->gif.f) {
        if (!gifEnd(&data->gif))
            throw std::runtime_error("The GIF cannot be written. Is the disk full?");
        return;
    }
    check(data->writer->Finalize(), "the end cannot be written");
}
#else
struct Movie::Data {};
Movie::Movie(const std::filesystem::path&, uint32_t, uint32_t) { throw std::runtime_error("Movies need Windows"); }
Movie::~Movie() = default;
void Movie::picture(const void*, uint32_t, bool) {}
void Movie::sound(const float*, int) {}
size_t Movie::pictures() const { return 0; }
void Movie::finish() {}
#endif
} // namespace engine
