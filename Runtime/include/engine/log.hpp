#pragma once
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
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
uint64_t logCount(); // Of all entries until now, also of those that logHistory() no longer has.
void logToFile(const std::filesystem::path& path); // Empty path closes the file.
// Windows: when the program stops by a fault, it writes crash-<date>.txt with the last lines of the log, and crash-<date>.dmp for
// Visual Studio, in this folder. tell: also a message for the person in front of it. The newest 10 reports stay. It says what each
// thread was in, see Doing. Call it after what sets a handler for SIGABRT: a stopped graphics driver ends the program that way.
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

// CPU timings. Each thread writes its own scopes. profileFrame() gathers them: sums by name, and each scope of the last 300 frames.
struct ProfileSample {
    std::string name;
    double milliseconds; // Total over the last completed frame.
    uint32_t calls;
};
struct ProfileSpan {
    const char* name;   // Lives as long as the program.
    int64_t start, end; // Nanoseconds, as those of ProfileFrame.
    uint16_t depth;     // 0: in no other scope.
    uint16_t thread;    // See profileThreads.
};
struct ProfileFrame {
    int64_t start, end;
    std::vector<ProfileSpan> spans; // Of all scopes that ended in it, by thread and then by start. One that took long can begin in an earlier frame.
};
// What this thread does, for a crash report. Costs two writes. name lives as long as the scope.
class Doing {
  public:
    explicit Doing(const char* name);
    ~Doing();
    Doing(const Doing&) = delete;
    Doing& operator=(const Doing&) = delete;
};
class ProfileScope {
    const char* name;
    int64_t start;
    Doing doing;

  public:
    explicit ProfileScope(const char* name); // A name in quotes: it is read again at the end of the frame.
    ~ProfileScope();
    ProfileScope(const ProfileScope&) = delete;
    ProfileScope& operator=(const ProfileScope&) = delete;
};
void profileFrame(); // Call once per frame. Publishes the frame's totals and starts a new frame.
std::vector<ProfileSample> profileResults();
std::vector<std::shared_ptr<const ProfileFrame>> profileFrames(); // The newest last. Without the one that runs.
std::vector<std::string> profileThreads();       // Their names. One that ends gives its place to the next new one.
void nameProfileThread(const std::string& name); // The one that calls.
void saveProfile(const std::vector<std::shared_ptr<const ProfileFrame>>& frames, const std::filesystem::path& file); // In the trace format of Chrome, for chrome://tracing and ui.perfetto.dev.
#define ENGINE_PROFILE_JOIN2(a, b) a##b
#define ENGINE_PROFILE_JOIN(a, b) ENGINE_PROFILE_JOIN2(a, b)
#define ENGINE_PROFILE(name) ::engine::ProfileScope ENGINE_PROFILE_JOIN(profileScope, __LINE__)(name)
} // namespace engine
