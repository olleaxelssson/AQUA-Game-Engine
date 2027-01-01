#pragma once
#include <bx/hash.h>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <array>
#ifdef _WIN32
#include <process.h>
#endif

namespace engine {
// bgfx D3D12 asks for size, then data, then returns the driver blob.
// Index by slot to bound storage. Compare the full key before handing data to bgfx.
class PipelineCache {
    struct Header {
        uint64_t key;
        uint32_t bytes, checksum;
    };
    static constexpr uint32_t maxBytes = 1024 * 1024;
    std::filesystem::path folder;
    std::mutex mutex;
    // bgfx sends the blob back even after a hit. Avoid rewriting the same data.
    std::array<Header, 512> loaded{};
    size_t slot(uint64_t key) const { return (key ^ (key >> 32)) % loaded.size(); }
    std::filesystem::path file(uint64_t key) const {
        return folder / (std::to_string(slot(key)) + ".pso");
    }
    static uint32_t checksum(const void* data, uint32_t size) {
        bx::HashAdler32 hash;
        hash.begin();
        hash.add(data, int32_t(size));
        return hash.end();
    }
    static bool valid(std::ifstream& in, uint64_t key, Header& h) {
        return in.read(reinterpret_cast<char*>(&h), sizeof(h)) && h.key == key && h.bytes && h.bytes <= maxBytes;
    }
  public:
    explicit PipelineCache(bool enabled) {
#ifdef _WIN32
        if (!enabled) return;
        try {
            const auto* local = _wgetenv(L"LOCALAPPDATA");
            if (!local || !*local) return;
            auto dir = std::filesystem::path(local) / "AQUA" / "D3D12" / "v1";
            if (!dir.is_absolute()) return;
            std::filesystem::create_directories(dir);
            folder = std::move(dir);
        } catch (...) {} // The graphics device also works on read-only machines.
#endif
    }
    uint32_t size(uint64_t key) noexcept try {
        if (folder.empty()) return 0;
        std::lock_guard guard(mutex);
        std::ifstream in(file(key), std::ios::binary);
        Header h{};
        return valid(in, key, h) ? h.bytes : 0;
    } catch (...) { return 0; }
    bool read(uint64_t key, void* data, uint32_t bytes) noexcept try {
        if (folder.empty() || !data) return false;
        std::lock_guard guard(mutex);
        std::ifstream in(file(key), std::ios::binary);
        Header h{};
        if (!valid(in, key, h) || bytes != h.bytes || !in.read(static_cast<char*>(data), bytes) ||
            in.peek() != EOF || checksum(data, bytes) != h.checksum) return false;
        loaded[slot(key)] = h;
        return true;
    } catch (...) { return false; }
    void write(uint64_t key, const void* data, uint32_t bytes) noexcept try {
#ifdef _WIN32
        if (folder.empty() || !data || !bytes || bytes > maxBytes) return;
        std::lock_guard guard(mutex);
        Header h{key, bytes, checksum(data, bytes)};
        auto& last = loaded[slot(key)];
        if (last.key == key && last.bytes == bytes && last.checksum == h.checksum) return;
        auto dst = file(key), tmp = dst;
        tmp += "." + std::to_string(_getpid()) + ".tmp";
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(reinterpret_cast<const char*>(&h), sizeof(h));
        out.write(static_cast<const char*>(data), bytes);
        out.close();
        std::error_code ec;
        if (out) std::filesystem::rename(tmp, dst, ec);
        if (!out || ec) std::filesystem::remove(tmp, ec);
        else last = h;
#endif
    } catch (...) {}
};
}
