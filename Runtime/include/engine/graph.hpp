#pragma once
// Frame graph in the style of Frostbite's FrameGraph (O'Donnell, GDC 2017). Passes declare the resources
// they read and write. compile() drops passes whose results no output needs, orders the rest as declared,
// and assigns transient textures to shared slots when their lifetimes do not overlap.
// The graph is API-independent. The renderer turns slots into GPU textures and passes into bgfx views.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine {
enum class TextureFormat : uint8_t { RGBA8, RGBA16F, D32F, R32F, RG16F };
struct TextureDesc {
    uint16_t width = 0, height = 0;
    TextureFormat format = TextureFormat::RGBA8;
    bool operator==(const TextureDesc&) const = default;
};
class FrameGraph {
  public:
    using Resource = uint32_t;
    struct Context {
        uint16_t view;                                    // First bgfx view of the pass.
        uint16_t framebuffer;                             // bgfx framebuffer index for the writes. UINT16_MAX: backbuffer.
        std::function<uint16_t(Resource)> texture;        // bgfx texture index of a read resource.
    };
    using Execute = std::function<void(const Context&)>;
    struct Pass {
        std::string name;
        std::vector<Resource> reads, writes;
        Execute execute;
        uint16_t views = 1;
    };
    struct ResourceInfo {
        std::string name;
        TextureDesc desc;
        bool imported = false, output = false;
        int writer = -1;
    };
    struct Plan {
        std::vector<uint32_t> passes;   // Live passes in execution order.
        std::vector<int> slot;          // Per resource. -1 for imported or unused resources.
        std::vector<TextureDesc> slots; // Transient textures to allocate.
        uint32_t culled = 0;
        uint16_t views = 0;
    };

    Resource create(std::string name, TextureDesc desc);
    // A resource owned outside the graph: the backbuffer, a host framebuffer or a persistent shadow map.
    // The importer supplies its texture or framebuffer index to execute().
    Resource import(std::string name);
    void output(Resource r); // The frame needs this resource. Passes it depends on stay alive.
    // Each created resource has one writer, declared before any reader. A pass that reads and writes the
    // same resource modifies it in place (for example depth after a prepass), and runs after its writer.
    uint32_t pass(std::string name, std::vector<Resource> reads, std::vector<Resource> writes, Execute execute,
                  uint16_t views = 1);
    const Plan& compile();
    const std::vector<Pass>& passes() const { return passList; }
    const std::vector<ResourceInfo>& resources() const { return resourceList; }

  private:
    std::vector<Pass> passList;
    std::vector<ResourceInfo> resourceList;
    Plan plan;
};
} // namespace engine
