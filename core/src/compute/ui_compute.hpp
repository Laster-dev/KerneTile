#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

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

struct ScrollBlitOp {
    uint32_t vx0{0};
    uint32_t vy0{0};
    uint32_t vx1{0};
    uint32_t vy1{0};
    int32_t dx_px{0};
    int32_t dy_px{0};
    bool valid{false};
    std::vector<uint32_t> extra_dirty_ltrb{};
    uint8_t extra_dirty_count{0};
};

// A frame borrows CPU storage until submit returns. Tiles describe writes to a
// persistent output. Empty tiles only present its previous contents. The first
// frame after a size/device change must cover the grid, including empty tiles.
// Atlas rectangles are deltas against the last successful composition. A new
// texture must always start from the complete pixel span, even with deltas.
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
    // 原生波形图元的 1D 归一化高度数据 (所有序列扁平拼接，值的范围 [0,1])
    std::span<const float> waveform_data{};
    uint64_t waveform_hash{0}; // 数据内容签名，用于后端跳过未变化的 GPU 上传
    ScrollBlitOp scroll_blit{};
    bool full_frame{false};
    // 图表水平增量滚动：多区域整数像素平移 + 每区域额外强制重绘矩形
    std::vector<ScrollBlitOp> chart_scroll_blits{};
    uint32_t backdrop_split{UINT32_MAX}; // first filter, shared by all compute passes

    [[nodiscard]] bool covers_output() const noexcept {
        return width && height && tiles.size() == ((uint64_t(width) + 15) / 16) * ((uint64_t(height) + 15) / 16);
    }
};

class Backend {
public:
    virtual ~Backend() = default;
    virtual bool ready() const noexcept = 0;
    // Distinguish an asynchronous device failure from a backend still starting up.
    virtual bool device_lost() const noexcept { return false; }
    virtual bool supports_scroll_blit() const noexcept { return false; }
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
