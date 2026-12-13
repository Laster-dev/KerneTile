#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>

#include "kernetile/core/primitives.hpp"
#include "kernetile/atlas/atlas_types.hpp"

namespace kernetile {
struct ExternalD3D12Target;
struct ExternalD3D12DrawParams;
struct ExternalD3D11Target;
struct ExternalD3D11DrawParams;
struct ExternalD3D9Target;
struct ExternalD3D9DrawParams;
}

namespace kernetile::compute {

inline constexpr uint32_t kRenderFlagIgnDithering = 0x1u;
inline constexpr uint32_t kRenderFlagFontGamma    = 0x2u;
inline constexpr uint32_t kRenderFlagAcrylicGrain = 0x4u;

struct Tile {
    uint32_t x;
    uint32_t y;
    uint32_t offset;
    uint32_t count;
};
static_assert(sizeof(Tile) == 16);

struct Frame {
    uint32_t width;
    uint32_t height;
    std::span<const core::UiPrimitive> primitives;
    std::span<const uint32_t> indices;
    std::span<const Tile> tiles;
    std::span<const core::ClipRect> clips;
    std::span<const uint8_t> atlas;
    uint32_t atlas_width;
    uint32_t atlas_height;
    std::span<const atlas::RectU32> atlas_updates;
    bool mica_enabled{false};
    std::array<uint32_t, 16> mica_grid{};
    std::span<const uint8_t> color_atlas{};
    uint32_t color_atlas_width{0};
    uint32_t color_atlas_height{0};
    std::span<const atlas::RectU32> color_atlas_updates{};
    uint32_t render_flags{0};
};

class Backend {
public:
    virtual ~Backend() = default;
    virtual bool ready() const noexcept = 0;
    virtual bool submit(const Frame& frame) = 0;
    virtual bool submit_external_d3d12(const Frame& frame, const ExternalD3D12DrawParams& params) {
        (void)frame;
        (void)params;
        return false;
    }
    virtual bool submit_external_d3d11(const Frame& frame, const ExternalD3D11DrawParams& params) {
        (void)frame;
        (void)params;
        return false;
    }
    virtual bool submit_external_d3d9(uint32_t width, uint32_t height, const uint8_t* rgba8_pixels,
                                      bool dirty_updated, const ExternalD3D9DrawParams& params) {
        (void)width;
        (void)height;
        (void)rgba8_pixels;
        (void)dirty_updated;
        (void)params;
        return false;
    }
    virtual void invalidate_device_objects() {}
};

std::unique_ptr<Backend> create(void* window, void* display, bool prefer_warp = false, bool transparent_swapchain = false);
void prewarm(void* window, bool prefer_warp = false);
std::unique_ptr<Backend> create_external_d3d12(const ExternalD3D12Target& target);
std::unique_ptr<Backend> create_external_d3d11(const ExternalD3D11Target& target);
std::unique_ptr<Backend> create_external_d3d9(const ExternalD3D9Target& target);

} // namespace kernetile::compute
