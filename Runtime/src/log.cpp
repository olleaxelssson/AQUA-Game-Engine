#include <engine/log.hpp>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <dbghelp.h>
#include <algorithm>
#include <exception>
#include <vector>
#endif

namespace engine {
namespace {
struct LogState {
    std::mutex lock;
    std::deque<LogEntry> history;
    std::ofstream file;
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};
LogState& logState() {
    static LogState state;
    return state;
}
struct ProfileState {
    std::mutex lock;
    std::map<std::string, ProfileSample> current;
    std::vector<ProfileSample> published;
};
ProfileState& profileState() {
    static ProfileState state;
    return state;
}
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
    if (s.history.size() > 512)
        s.history.pop_front();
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
    decltype(&MiniDumpWriteDump) dump = nullptr; // Loaded before the fault: after it, less works.
} reports;
std::atomic<bool> crashed{false};
struct Fault {
    EXCEPTION_POINTERS* about;
    DWORD thread;
};
DWORD WINAPI writeReport(void* data) { // On a thread of its own: that of the fault can have no stack left.
    auto& fault = *static_cast<Fault*>(data);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    const auto name = std::format("crash-{:04}{:02}{:02}-{:02}{:02}{:02}", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::error_code ec;
    std::filesystem::create_directories(reports.folder, ec);
    if (reports.dump) {
        HANDLE file = CreateFileW((reports.folder / (name + ".dmp")).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            MINIDUMP_EXCEPTION_INFORMATION info{fault.thread, fault.about, FALSE};
            reports.dump(GetCurrentProcess(), GetCurrentProcessId(), file, MINIDUMP_TYPE(MiniDumpWithDataSegs | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithThreadInfo), &info, nullptr, nullptr);
            CloseHandle(file);
        }
    }
    auto& e = *fault.about->ExceptionRecord;
    HMODULE module = nullptr;
    wchar_t path[MAX_PATH]{};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(e.ExceptionAddress), &module))
        GetModuleFileNameW(module, path, MAX_PATH);
    const auto where = std::format("{} stopped by the fault {:08x} in {} at {:x}", reports.program, uint32_t(e.ExceptionCode), std::filesystem::path(path).filename().string(), uintptr_t(e.ExceptionAddress) - uintptr_t(module));
    std::ofstream out(reports.folder / (name + ".txt"));
    out << where << "\n\n";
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
    if (HMODULE help = LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); help && !reports.dump)
        reports.dump = reinterpret_cast<decltype(reports.dump)>(GetProcAddress(help, "MiniDumpWriteDump"));
    SetUnhandledExceptionFilter(onFault);
    std::set_terminate([] { RaiseException(0xE0000001, EXCEPTION_NONCONTINUABLE, 0, nullptr); }); // An exception that nobody caught.
    ULONG spare = 64 * 1024; // So that the filter also runs after a stack overflow.
    SetThreadStackGuarantee(&spare);
    std::error_code ec;
    std::vector<std::filesystem::path> old;
    for (std::filesystem::directory_iterator it(reports.folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".dmp" && it->path().filename().string().starts_with("crash-"))
            old.push_back(it->path());
    std::ranges::sort(old, std::greater{});
    for (size_t i = 10; i < old.size(); i++)
        std::filesystem::remove(old[i], ec), std::filesystem::remove(old[i].replace_extension(".txt"), ec);
}
#else
void reportCrashes(const std::filesystem::path&, const std::string&, bool) {}
#endif
void assertionFailed(const char* expression, const char* file, int line) {
    auto text = std::format("{} failed at {}:{}", expression, std::filesystem::path(file).filename().string(), line);
    log(Severity::Error, "assert", text);
    throw AssertionError(text);
}
ProfileScope::~ProfileScope() {
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    auto& sample = s.current[name];
    sample.name = name;
    sample.milliseconds += ms;
    sample.calls++;
}
void profileFrame() {
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    s.published.clear();
    for (auto& [key, sample] : s.current)
        s.published.push_back(sample);
    s.current.clear();
}
std::vector<ProfileSample> profileResults() {
    auto& s = profileState();
    std::lock_guard guard(s.lock);
    return s.published;
}
} // namespace engine
