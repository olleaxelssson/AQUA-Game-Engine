#include <engine/log.hpp>
#include <engine/voice.hpp>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <sapi.h>
namespace engine {
std::string withoutDigits(const std::string& text) {
    auto out = text;
    std::erase_if(out, [](char c) { return c >= '0' && c <= '9'; });
    return out;
}
std::string MenuReader::next(const MenuWords& now, const std::string& between) {
    std::string out;
    auto add = [&](const std::string& words) {
        if (!words.empty())
            out += (out.empty() ? "" : ". ") + words;
    };
    const bool page = now.page != last.page;
    if (!now.page.empty()) {
        for (auto& t : now.texts)
            if (page || std::ranges::none_of(last.texts, [&](auto& l) { return withoutDigits(l) == withoutDigits(t); }))
                add(t);
        if (!now.name.empty() && (page || now.name != last.name || now.at != last.at))
            add(now.name), add(now.kind), add(now.value), add(std::to_string(now.at) + " " + between + " " + std::to_string(now.of));
        else if (!now.name.empty() && now.value != last.value)
            add(now.value);
    }
    last = now;
    return out;
}
bool readsScreen() {
    BOOL runs = FALSE;
    return SystemParametersInfoW(SPI_GETSCREENREADER, 0, &runs, 0) && runs;
}
struct Voice::Data {
    struct Line {
        std::wstring text;
        bool waits;
    };
    std::mutex lock;
    std::condition_variable signal;
    std::deque<Line> lines;
    std::atomic<bool> busy = false, none = false;
    bool ends = false;
    std::thread thread;
    static ISpVoice* open(float volume, const std::wstring& like) {
        ISpVoice* voice = nullptr;
        if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&voice))))
            return nullptr;
        bool good = true;
        if (!like.empty()) {
            ISpObjectTokenCategory* all = nullptr;
            IEnumSpObjectTokens* some = nullptr;
            ISpObjectToken* one = nullptr;
            good = SUCCEEDED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&all))) && SUCCEEDED(all->SetId(SPCAT_VOICES, FALSE)) &&
                   SUCCEEDED(all->EnumTokens(like.c_str(), nullptr, &some)) && some->Next(1, &one, nullptr) == S_OK && SUCCEEDED(voice->SetVoice(one));
            for (IUnknown* p : {static_cast<IUnknown*>(one), static_cast<IUnknown*>(some), static_cast<IUnknown*>(all)})
                if (p)
                    p->Release();
        }
        ISpObjectToken* used = nullptr;
        good = good && SUCCEEDED(voice->GetVoice(&used)) && used && SUCCEEDED(voice->SetVolume(USHORT(std::clamp(volume, 0.f, 1.f) * 100)));
        if (used)
            used->Release();
        if (!good)
            voice->Release(), voice = nullptr;
        return voice;
    }
    void run(float volume, const std::wstring& like) {
        const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        auto* voice = open(volume, like);
        if (!voice)
            none = true, warn("voice", "This computer has no voice for the menus");
        std::unique_lock guard(lock);
        while (!ends) {
            if (lines.empty() && !busy)
                signal.wait(guard, [&] { return ends || !lines.empty(); });
            else
                signal.wait_for(guard, std::chrono::milliseconds(30), [&] { return ends || !lines.empty(); });
            auto now = std::exchange(lines, {});
            guard.unlock();
            for (auto& l : now)
                if (voice && FAILED(voice->Speak(l.text.c_str(), DWORD(SPF_ASYNC | SPF_IS_NOT_XML | (l.waits ? 0 : SPF_PURGEBEFORESPEAK)), nullptr)))
                    none = true, voice->Release(), voice = nullptr, warn("voice", "The voice of Windows stopped"); // As without a device for sound.
            SPVOICESTATUS state{};
            const bool speaks = voice && SUCCEEDED(voice->GetStatus(&state, nullptr)) && state.dwRunningState != SPRS_DONE;
            guard.lock();
            busy = speaks || !lines.empty();
        }
        guard.unlock();
        if (voice)
            voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr), voice->Release();
        if (com)
            CoUninitialize();
    }
};
static std::wstring wideText(const std::string& text) {
    std::wstring out(size_t(MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0)), L' ');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), int(out.size()));
    return out;
}
Voice::Voice(float volume, const std::string& like) : data(std::make_unique<Data>()) {
    data->thread = std::thread([d = data.get(), volume, like = wideText(like)] { d->run(volume, like); });
}
Voice::~Voice() {
    {
        std::lock_guard guard(data->lock);
        data->ends = true;
    }
    data->signal.notify_one();
    data->thread.join();
}
void Voice::say(const std::string& text, bool waits) {
    if (data->none)
        return;
    {
        std::lock_guard guard(data->lock);
        if (!waits)
            data->lines.clear();
        data->lines.push_back({wideText(text), waits});
        data->busy = true;
    }
    data->signal.notify_one();
}
bool Voice::speaks() const { return data->busy && !data->none; }
bool Voice::missing() const { return data->none; }
} // namespace engine
