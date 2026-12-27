#include <engine/log.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <csignal>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <tuple>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <exception>
#endif

namespace engine {
namespace {
struct LogState {
    std::mutex lock;
    std::deque<LogEntry> history;
    uint64_t count = 0;
    std::ofstream file;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};
LogState& logState() {
    static LogState state;
    return state;
}
int64_t profileClock() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct ProfileThread {
    std::mutex lock; // Only profileFrame() and its own thread take it, so it is nearly always free.
    std::vector<ProfileSpan> spans;
    std::string name;
    bool used = false;
    std::array<std::atomic<const char*>, 16> doing{}; // Without the lock: the report of a crash reads it.
    std::atomic<int> deep{0};                         // Can be more than doing has.
};
struct ProfileState {
    std::mutex lock;
    std::deque<std::unique_ptr<ProfileThread>> threads; // They stay, also when their thread ends.
    std::set<std::string, std::less<>> names;
    std::vector<ProfileSample> published;
    std::deque<std::shared_ptr<const ProfileFrame>> frames;
    int64_t start = profileClock();
};
ProfileState& profileState() {
    static auto& state = *new ProfileState; // Never destroyed: threads can end after main.
    return state;
}
struct ProfileSeat {
    ProfileThread* mine;
    uint16_t number = 0, depth = 0;
    ProfileSeat() {
        auto& s = profileState();
        std::lock_guard guard(s.lock);
        while (number < s.threads.size() && s.threads[number]->used)
            number++;
        if (number == s.threads.size())
            s.threads.push_back(std::make_unique<ProfileThread>());
        mine = s.threads[number].get(), mine->used = true, mine->name = number ? "Thread " + std::to_string(number + 1) : "Main";
        mine->spans.reserve(256);
    }
    ~ProfileSeat() {
        std::lock_guard guard(profileState().lock);
        mine->used = false;
    }
};
thread_local ProfileSeat profileSeat;
constexpr size_t mostSpans = 20000; // Of a thread in a frame, and of a program that never calls profileFrame().
constexpr const char* names[] = {"trace", "info", "warning", "error"};
} // namespace

void log(Severity severity, std::string_view channel, std::string text) {
    auto& s = logState();
    std::lock_guard guard(s.lock);
    double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - s.start).count();
    if (s.file.is_open()) {
        s.file << std::format("{:10.3f} {:7} [{}] {}\n", t, names[int(severity)], channel, text);
        s.file.flush(); // Keep the file complete if the process crashes.
    }
    s.history.push_back({t, severity, std::string(channel), std::move(text)});
    s.count++;
    if (s.history.size() > 512)
        s.history.pop_front();
}
uint64_t logCount() {
    auto& s = logState();
    std::lock_guard guard(s.lock);
    return s.count;
}
std::vector<LogEntry> logHistory() {
    auto& s = logState();
    std::lock_guard guard(s.lock);
    return {s.history.begin(), s.history.end()};
}
void logToFile(const std::filesystem::path& path) {
    auto& s = logState();
    std::lock_guard guard(s.lock);
    s.file.close();
    if (!path.empty())
        s.file.open(path, std::ios::app);
}
#ifdef _WIN32
namespace {
struct {
    std::filesystem::path folder;
    std::string program;
    bool tell = false;
    // Loaded before the fault: after it, less works.
    decltype(&MiniDumpWriteDump) dump = nullptr;
    decltype(&SymInitialize) begin = nullptr;
    decltype(&StackWalk64) walk = nullptr;
    decltype(&SymFunctionTableAccess64) table = nullptr;
    decltype(&SymGetModuleBase64) base = nullptr;
    decltype(&SymFromAddr) name = nullptr;
    decltype(&SymGetLineFromAddr64) line = nullptr;
} reports;
std::atomic<bool> crashed{false};
struct Fault {
    EXCEPTION_POINTERS* about;
    DWORD thread;
};
// Who called whom until the fault. The names need the .pdb of the program: without it, the place in the module, which is the same in
// each run. Adapted from the Lumix Engine (core/win/debug.cpp), MIT License, Copyright (c) 2013-9001 Mikulas Florek, see
// ThirdParty/Lumix/LICENSE.
void writeCalls(std::ostream& out, const Fault& fault) {
    auto& r = reports;
    const HANDLE process = GetCurrentProcess(), thread = OpenThread(THREAD_ALL_ACCESS, FALSE, fault.thread);
    if (!thread || !r.begin || !r.walk || !r.table || !r.base || !r.name || !r.line || !r.begin(process, nullptr, TRUE))
        return;
    CONTEXT context = *fault.about->ContextRecord; // The walk changes it.
    STACKFRAME64 frame{};
    frame.AddrPC.Offset = context.Rip, frame.AddrStack.Offset = context.Rsp, frame.AddrFrame.Offset = context.Rbp;
    frame.AddrPC.Mode = frame.AddrStack.Mode = frame.AddrFrame.Mode = AddrModeFlat;
    out << "Calls, the last one first:\n";
    for (int i = 0; i < 48 && r.walk(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr, r.table, r.base, nullptr) && frame.AddrPC.Offset; i++) {
        const DWORD64 at = frame.AddrPC.Offset - (i ? 1 : 0), base = r.base(process, at); // Of a caller: the call, not what comes after it.
        wchar_t path[MAX_PATH]{};
        if (base)
            GetModuleFileNameW(HMODULE(base), path, MAX_PATH);
        out << std::format("  {}+{:x}", std::filesystem::path(path).filename().string(), at - base);
        alignas(SYMBOL_INFO) char space[sizeof(SYMBOL_INFO) + 256]{};
        auto& symbol = *reinterpret_cast<SYMBOL_INFO*>(space);
        symbol.SizeOfStruct = sizeof(SYMBOL_INFO), symbol.MaxNameLen = 256;
        DWORD64 past = 0;
        if (r.name(process, at, &past, &symbol))
            out << " " << symbol.Name;
        IMAGEHLP_LINE64 line{.SizeOfStruct = sizeof(IMAGEHLP_LINE64)};
        DWORD beside = 0;
        if (r.line(process, at, &beside, &line))
            out << std::format(" {}:{}", std::filesystem::path(line.FileName).filename().string(), line.LineNumber);
        out << "\n";
    }
    CloseHandle(thread);
}
DWORD WINAPI writeReport(void* data) { // On a thread of its own: that of the fault can have no stack left.
    auto& fault = *static_cast<Fault*>(data);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    std::error_code ec;
    std::filesystem::create_directories(reports.folder, ec);
    // The name of a report is new, also when two programs stop at the same time, and the text is on the disk before the dump begins, as
    // the dump can fail too. From MoerEngine, CreateUniqueArtifactPair and WritePreDumpMetadata (WindowsCrashDiagnostics.cpp),
    // Apache-2.0, (c) 2023-2025 The MoerEngine Contributors. Changed for AQUA. See Docs/Borrowed-code.md.
    std::string name;
    HANDLE file = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 64; attempt++) {
        name = std::format("crash-{:04}{:02}{:02}-{:02}{:02}{:02}-{:03}-{}{}", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, GetCurrentProcessId(), attempt ? std::format("-{}", attempt) : "");
        const HANDLE text = CreateFileW((reports.folder / (name + ".txt")).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (text == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS)
                continue;
            break;
        }
        CloseHandle(text);
        file = CreateFileW((reports.folder / (name + ".dmp")).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE || GetLastError() != ERROR_FILE_EXISTS)
            break;
        DeleteFileW((reports.folder / (name + ".txt")).c_str());
    }
    auto& e = *fault.about->ExceptionRecord;
    HMODULE module = nullptr;
    wchar_t path[MAX_PATH]{};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(e.ExceptionAddress), &module))
        GetModuleFileNameW(module, path, MAX_PATH);
    const auto where = std::format("{} stopped by the fault {:08x} in {} at {:x}", reports.program, uint32_t(e.ExceptionCode), std::filesystem::path(path).filename().string(), uintptr_t(e.ExceptionAddress) - uintptr_t(module));
    std::ofstream out(reports.folder / (name + ".txt"));
    out << where << "\n";
    if (auto& p = profileState(); p.lock.try_lock()) {
        for (auto& t : p.threads) {
            const int deep = std::min(t->deep.load(), int(t->doing.size()));
            for (int i = 0; i < deep; i++)
                out << (i ? " > " : t->name + " was in: ") << t->doing[size_t(i)].load();
            if (deep)
                out << "\n";
        }
        p.lock.unlock();
    }
    out << "\n" << std::flush; // The walk through a broken stack can fail too.
    if (file != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION info{fault.thread, fault.about, FALSE};
        const bool made = reports.dump && reports.dump(GetCurrentProcess(), GetCurrentProcessId(), file, MINIDUMP_TYPE(MiniDumpWithDataSegs | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo), &info, nullptr, nullptr);
        if (!made)
            out << std::format("Windows made no dump: {:08x}\n\n", uint32_t(GetLastError())) << std::flush;
        CloseHandle(file);
    }
    writeCalls(out, fault);
    out << "\n";
    auto& s = logState();
    if (s.lock.try_lock()) { // The fault can be in the log itself.
        if (s.file.is_open())
            s.file << "           error   [crash] " << where << ". See " << name << ".txt\n" << std::flush;
        for (auto& l : s.history)
            out << std::format("{:10.3f} {:7} [{}] {}\n", l.seconds, names[int(l.severity)], l.channel, l.text);
        s.lock.unlock();
    }
    out.close();
    if (reports.tell)
        MessageBoxW(nullptr, (std::filesystem::path(reports.program).wstring() + L" stopped by a fault. The report is in\n" + (reports.folder / name).wstring() + L".txt").c_str(), L"AQUA", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    return 0;
}
LONG WINAPI onFault(EXCEPTION_POINTERS* about) {
    if (!crashed.exchange(true)) {
        Fault fault{about, GetCurrentThreadId()};
        if (HANDLE thread = CreateThread(nullptr, 0, writeReport, &fault, 0, nullptr))
            WaitForSingleObject(thread, INFINITE), CloseHandle(thread);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
} // namespace
void reportCrashes(const std::filesystem::path& folder, const std::string& program, bool tell) {
    reports.folder = std::filesystem::absolute(folder), reports.program = program, reports.tell = tell;
    if (HMODULE help = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); help && !reports.dump) {
        auto find = [&](auto& to, const char* name) { to = reinterpret_cast<std::remove_reference_t<decltype(to)>>(GetProcAddress(help, name)); };
        find(reports.dump, "MiniDumpWriteDump"), find(reports.begin, "SymInitialize"), find(reports.walk, "StackWalk64"), find(reports.table, "SymFunctionTableAccess64");
        find(reports.base, "SymGetModuleBase64"), find(reports.name, "SymFromAddr"), find(reports.line, "SymGetLineFromAddr64");
    }
    SetUnhandledExceptionFilter(onFault);
    std::set_terminate([] { RaiseException(0xE0000001, EXCEPTION_NONCONTINUABLE, 0, nullptr); }); // An exception that nobody caught.
    std::signal(SIGABRT, [](int) { RaiseException(0xE0000002, EXCEPTION_NONCONTINUABLE, 0, nullptr); }); // abort() alone would end without a word.
    ULONG spare = 64 * 1024; // So that the filter also runs after a stack overflow.
    SetThreadStackGuarantee(&spare);
    std::error_code ec;
    std::vector<std::filesystem::path> old;
    for (std::filesystem::directory_iterator it(reports.folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".txt" && it->path().filename().string().starts_with("crash-"))
            old.push_back(it->path());
    std::ranges::sort(old, std::greater{});
    for (size_t i = 10; i < old.size(); i++)
        std::filesystem::remove(old[i], ec), std::filesystem::remove(old[i].replace_extension(".dmp"), ec);
}
#else
void reportCrashes(const std::filesystem::path&, const std::string&, bool) {}
#endif
void assertionFailed(const char* expression, const char* file, int line) {
    auto text = std::format("{} failed at {}:{}", expression, std::filesystem::path(file).filename().string(), line);
    log(Severity::Error, "assert", text);
    throw AssertionError(text);
}
Doing::Doing(const char* name) {
    auto& mine = *profileSeat.mine;
    const int deep = mine.deep.load(std::memory_order_relaxed);
    if (deep < int(mine.doing.size()))
        mine.doing[size_t(deep)].store(name, std::memory_order_relaxed);
    mine.deep.store(deep + 1, std::memory_order_relaxed);
}
Doing::~Doing() {
    auto& deep = profileSeat.mine->deep;
    deep.store(deep.load(std::memory_order_relaxed) - 1, std::memory_order_relaxed);
}
ProfileScope::ProfileScope(const char* n) : name(n), doing(n) { profileSeat.depth++, start = profileClock(); }
ProfileScope::~ProfileScope() {
    const auto end = profileClock();
    auto& seat = profileSeat;
    seat.depth--;
    std::lock_guard guard(seat.mine->lock);
    if (seat.mine->spans.size() < mostSpans)
        seat.mine->spans.push_back({name, start, end, seat.depth, seat.number});
}
void profileFrame() {
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    auto frame = std::make_shared<ProfileFrame>();
    frame->start = s.start, frame->end = s.start = profileClock();
    for (auto& t : s.threads) {
        const size_t first = frame->spans.size();
        {
            std::lock_guard its(t->lock);
            frame->spans.insert(frame->spans.end(), t->spans.begin(), t->spans.end());
            t->spans.clear();
        }
        std::ranges::sort(frame->spans.begin() + ptrdiff_t(first), frame->spans.end(), [](auto& a, auto& b) { return std::tie(a.start, a.depth) < std::tie(b.start, b.depth); });
    }
    std::map<std::string_view, ProfileSample> sums;
    for (auto& p : frame->spans) {
        auto it = s.names.find(std::string_view(p.name));
        if (it == s.names.end())
            it = s.names.insert(p.name).first;
        p.name = it->c_str(); // The code with the first one can go away.
        auto& sum = sums[*it];
        sum.milliseconds += double(p.end - p.start) / 1e6, sum.calls++;
    }
    s.published.clear();
    for (auto& [name, sum] : sums)
        s.published.push_back({std::string(name), sum.milliseconds, sum.calls});
    s.frames.push_back(std::move(frame));
    if (s.frames.size() > 300)
        s.frames.pop_front();
}
std::vector<ProfileSample> profileResults() {
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    return s.published;
}
std::vector<std::shared_ptr<const ProfileFrame>> profileFrames() {
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    return {s.frames.begin(), s.frames.end()};
}
std::vector<std::string> profileThreads() {
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    std::vector<std::string> out;
    for (auto& t : s.threads)
        out.push_back(t->name);
    return out;
}
void nameProfileThread(const std::string& name) {
    auto* mine = profileSeat.mine;
    std::lock_guard guard(profileState().lock);
    mine->name = name;
}
void saveProfile(const std::vector<std::shared_ptr<const ProfileFrame>>& frames, const std::filesystem::path& file) {
    auto quoted = [](std::string_view text) {
        std::string out = "\"";
        for (char c : text)
            out += c == '"' || c == '\\' ? std::string("\\") + c : uint8_t(c) < 32 ? std::string(" ") : std::string(1, c);
        return out + "\"";
    };
    std::ofstream f(file, std::ios::binary);
    f << "{\"traceEvents\":[";
    const char* between = "\n";
    const auto threads = profileThreads();
    for (size_t i = 0; i < threads.size(); i++, between = ",\n")
        f << between << std::format("{{\"name\":\"thread_name\",\"ph\":\"M\",\"pid\":1,\"tid\":{},\"args\":{{\"name\":{}}}}}", i, quoted(threads[i]));
    const int64_t begin = frames.empty() ? 0 : frames[0]->start;
    auto add = [&](std::string_view name, int64_t from, int64_t to, size_t thread) {
        f << between << std::format("{{\"name\":{},\"ph\":\"X\",\"ts\":{:.3f},\"dur\":{:.3f},\"pid\":1,\"tid\":{}}}", quoted(name), double(from - begin) / 1000, double(to - from) / 1000, thread);
        between = ",\n";
    };
    for (size_t i = 0; i < frames.size(); i++) {
        add("Frame " + std::to_string(i + 1), frames[i]->start, frames[i]->end, threads.size()); // A row of their own.
        for (auto& p : frames[i]->spans)
            add(p.name, p.start, p.end, p.thread);
    }
    f << "\n]}\n";
    if (!f.flush())
        throw std::runtime_error("Could not write " + file.string());
}
} // namespace engine
