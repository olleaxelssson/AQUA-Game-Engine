#include <engine/log.hpp>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>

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
