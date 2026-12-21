#include <engine/audio.hpp>
#include <engine/log.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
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
} // namespace engine
