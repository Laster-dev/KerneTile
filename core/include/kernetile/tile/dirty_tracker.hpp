#pragma once

#include "kernetile/core/primitives.hpp"
#include "kernetile/core/tile_header.hpp"
#include "kernetile/tile/tile_grid.hpp"
#include <span>
#include <vector>

namespace kernetile { class KerneTileRendererImpl; }

namespace kernetile::tile {

class TileBinner;

struct DirtyTileInfo {
    uint32_t tx{0};
    uint32_t ty{0};
    uint32_t tile_id{0};
    uint32_t pad{0};
};

struct DirtyTrackingResult {
    std::vector<TileCoord> dirty_coords;    // 脏瓦片二维坐标 (tx, ty) 列表
    std::vector<DirtyTileInfo> dirty_tiles; // GPU 消费的 16 字节对齐结构化元数据列表
    uint32_t dirty_count{0};                // 脏瓦片数量
    double culling_ratio{0.0};              // 脏块剔除率 (0.0 ~ 1.0)
    
    // 间接派发参数 (D3D12_DISPATCH_ARGUMENTS / VkDispatchIndirectCommand 镜像)
    uint32_t dispatch_group_count_x{0};
    uint32_t dispatch_group_count_y{1};
    uint32_t dispatch_group_count_z{1};
};

class DirtyTracker {
public:
    explicit DirtyTracker(size_t initial_tile_capacity = 32400) {
        m_prev_signatures.resize(initial_tile_capacity, 0);
    }

    // 更新帧图元并检测脏瓦片 (支持传入裁剪栈与波形高度数据以精确追踪局部变化，避免漏标脏或全屏失效)
    [[nodiscard]] const DirtyTrackingResult& update(
        const TileGrid& grid,
        std::span<const core::TileHeader> headers,
        std::span<const uint32_t> indices,
        std::span<const core::UiPrimitive> primitives,
        std::span<const core::ClipRect> clips = {},
        std::span<const float> waveform_data = {});

    [[nodiscard]] const DirtyTrackingResult& get_result() const noexcept {
        return m_result;
    }

    void reset() {
        std::fill(m_prev_signatures.begin(), m_prev_signatures.end(), 0);
        m_force_all_dirty = true;
    }

    static constexpr uint64_t kInvalidSignature = 0x5A5A5A5A5A5A5A5AULL;

    // 仅使局部瓦片区域的缓存签名失效（供纯 CPU 局部直通重绘后保持后续全帧 DirtyTracker 一致）
    // 必须使用幂等哨兵赋值而非 ^= 异或，防止偶数次局部重绘后签名自我抵消还原导致残影
    void invalidate_region(uint32_t tiles_x, uint32_t tx0, uint32_t ty0, uint32_t tx1, uint32_t ty1) noexcept {
        m_region_invalidated = true;
        for (uint32_t ty = ty0; ty <= ty1; ++ty) {
            const size_t row = static_cast<size_t>(ty) * tiles_x;
            for (uint32_t tx = tx0; tx <= tx1; ++tx) {
                const size_t tid = row + tx;
                if (tid < m_prev_signatures.size()) {
                    m_prev_signatures[tid] = kInvalidSignature;
                }
            }
        }
    }

private:
    // 渲染器固定配对分箱器与追踪器，每次分箱后立即更新。独立调用 update 时没有此保证。
    friend class kernetile::KerneTileRendererImpl;
    [[nodiscard]] const DirtyTrackingResult& update_impl(
        const TileGrid& grid,
        std::span<const core::TileHeader> headers,
        std::span<const uint32_t> indices,
        std::span<const core::UiPrimitive> primitives,
        std::span<const core::ClipRect> clips,
        std::span<const float> waveform_data,
        const TileBinner* binner);

    std::vector<uint64_t> m_prev_signatures;
    std::vector<uint64_t> m_prim_signatures;
    std::vector<uint64_t> m_clip_signatures;
    DirtyTrackingResult m_result;
    uint32_t m_tiles_x{0};
    bool m_force_all_dirty{false};
    bool m_region_invalidated{false};
};

} // namespace kernetile::tile
