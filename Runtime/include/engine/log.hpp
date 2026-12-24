#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>
#include <vector>

namespace engine {
enum class Severity : uint8_t { Trace, Info, Warning, Error };
struct LogEntry {
    double seconds; // Since the first log call.
    Severity severity;
    std::string channel, text;
};
// Thread-safe. Keeps the newest 512 entries in memory and appends every entry to the open file.
void log(Severity severity, std::string_view channel, std::string text);
std::vector<LogEntry> logHistory();
void logToFile(const std::filesystem::path& path); // Empty path closes the file.
// Windows: when the program stops by a fault, it writes crash-<date>.txt with the last lines of the log, and crash-<date>.dmp for
// Visual Studio, in this folder. tell: also a message for the person in front of it. The newest 10 reports stay.
void reportCrashes(const std::filesystem::path& folder, const std::string& program, bool tell);
template <class... A> void info(std::string_view channel, std::format_string<A...> f, A&&... a) {
    log(Severity::Info, channel, std::format(f, std::forward<A>(a)...));
}
template <class... A> void warn(std::string_view channel, std::format_string<A...> f, A&&... a) {
    log(Severity::Warning, channel, std::format(f, std::forward<A>(a)...));
}
template <class... A> void error(std::string_view channel, std::format_string<A...> f, A&&... a) {
    log(Severity::Error, channel, std::format(f, std::forward<A>(a)...));
}

struct AssertionError : std::logic_error {
    using std::logic_error::logic_error;
};
[[noreturn]] void assertionFailed(const char* expression, const char* file, int line);
#define ENGINE_ASSERT(x) ((x) ? void(0) : ::engine::assertionFailed(#x, __FILE__, __LINE__))

// Per-thread CPU timings. Scopes on any thread add to the same table.
struct ProfileSample {
    std::string name;
    double milliseconds; // Total over the last completed frame.
    uint32_t calls;
};
class ProfileScope {
    const char* name;
    std::chrono::steady_clock::time_point start;

  public:
    explicit ProfileScope(const char* n) : name(n), start(std::chrono::steady_clock::now()) {}
    ~ProfileScope();
    ProfileScope(const ProfileScope&) = delete;
    ProfileScope& operator=(const ProfileScope&) = delete;
};
void profileFrame(); // Call once per frame. Publishes the frame's totals and starts a new frame.
std::vector<ProfileSample> profileResults();
#define ENGINE_PROFILE_JOIN2(a, b) a##b
#define ENGINE_PROFILE_JOIN(a, b) ENGINE_PROFILE_JOIN2(a, b)
#define ENGINE_PROFILE(name) ::engine::ProfileScope ENGINE_PROFILE_JOIN(profileScope, __LINE__)(name)
} // namespace engine
