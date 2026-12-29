#include "kernetile/tile/dirty_tracker.hpp"
#include "kernetile/tile/tile_binner.hpp"
#include <algorithm>
#include <cstring>

namespace kernetile::tile {

static inline uint64_t fnv1a_64_step(uint64_t hash, uint64_t value) noexcept {
    constexpr uint64_t FNV_PRIME = 0x100000001b3ULL;
    hash ^= value;
    hash *= FNV_PRIME;
    return hash;
}

const DirtyTrackingResult& DirtyTracker::update(
    const TileGrid& grid,
    std::span<const core::TileHeader> headers,
    std::span<const uint32_t> indices,
    std::span<const core::UiPrimitive> primitives,
    std::span<const core::ClipRect> clips,
    std::span<const float> waveform_data)
{
    return update_impl(grid, headers, indices, primitives, clips, waveform_data, nullptr);
}

const DirtyTrackingResult& DirtyTracker::update_impl(
    const TileGrid& grid,
    std::span<const core::TileHeader> headers,
    std::span<const uint32_t> indices,
    std::span<const core::UiPrimitive> primitives,
    std::span<const core::ClipRect> clips,
    std::span<const float> waveform_data,
    const TileBinner* binner)
{
    const uint32_t total_tiles = grid.get_total_tiles();
    if (m_prev_signatures.size() < total_tiles) {
        m_prev_signatures.resize(total_tiles, 0);
    }

    // 相同的瓦片 ID 只有在网格行宽不变时才对应同一坐标。
    const uint32_t tiles_x = grid.get_num_tiles_x();
    const uint32_t tiles_y = grid.get_num_tiles_y();
    // 分箱完全一致时，每个瓦片引用的图元及其顺序均未变。只有内容签名变化
    // 的图元覆盖区需要重新计算瓦片哈希，局部直绘和全量失效仍走完整检查。
    const bool limit_scan = binner && binner->m_reused_bins && !m_force_all_dirty && !m_region_invalidated;
    uint32_t x0 = limit_scan ? tiles_x : 0;
    uint32_t y0 = limit_scan ? tiles_y : 0;
    uint32_t x1 = limit_scan ? 0 : tiles_x;
    uint32_t y1 = limit_scan ? 0 : tiles_y;
    const uint32_t reusable = m_tiles_x == tiles_x ? m_result.dirty_count : 0;
    m_tiles_x = tiles_x;
    uint32_t dirty_count = 0;

    // 0a. O(1) 增量预计算裁剪链内容签名 (父裁剪先于子裁剪入栈，直接复用父签名避免 O(depth) 重复遍历)
    const size_t clip_count = clips.size();
    if (m_clip_signatures.size() < clip_count) {
        m_clip_signatures.resize(clip_count);
    }
    for (size_t c = 0; c < clip_count; ++c) {
        const auto& cl = clips[c];
        uint64_t h = (cl.parent_index != core::INVALID_INDEX_U32 && cl.parent_index < c)
            ? m_clip_signatures[cl.parent_index]
            : 0xcbf29ce484222325ULL;
        uint64_t w0 = 0, w1 = 0, w2 = 0;
        std::memcpy(&w0, &cl.min_x, sizeof(uint64_t));          // min_x, min_y
        std::memcpy(&w1, &cl.max_x, sizeof(uint64_t));          // max_x, max_y
        uint32_t rad_bits = 0;
        std::memcpy(&rad_bits, &cl.corner_radius, sizeof(uint32_t));
        w2 = (static_cast<uint64_t>(cl.flags) << 32u) | static_cast<uint64_t>(rad_bits);
        uint64_t w3 = static_cast<uint64_t>(cl.reserved);
        h = fnv1a_64_step(h, w0);
        h = fnv1a_64_step(h, w1);
        h = fnv1a_64_step(h, w2);
        h = fnv1a_64_step(h, w3);
        m_clip_signatures[c] = h;
    }

    // 0b. 预计算每个独立图元的 64-bit 内容签名 (不混入数组索引 p，避免前序图元增删引发雪崩失效)
    const size_t prim_count = primitives.size();
    if (m_prim_signatures.size() < prim_count) {
        m_prim_signatures.resize(prim_count);
    }
    for (size_t p = 0; p < prim_count; ++p) {
        core::UiPrimitive normalized = primitives[p];
        const uint16_t clip_idx = normalized.clip_index;
        // 剥离瞬时 clip_index 偏移，改为混入实际裁剪几何链签名
        normalized.clip_index = core::INVALID_INDEX_U16;

        // 波形图元将实际高度采样存于外部 waveform_data 缓冲，图元内仅存起始下标与长度：
        // 剥离瞬时起始下标 (atlas_u0/v0) 并混入实际高度数据，避免数据刷新/切页时漏标脏或前序增删误失效
        const bool is_waveform = (normalized.flags & core::kWaveformFlagBits) == core::kWaveformFlagBits;
        uint32_t wf_base = 0;
        uint32_t wf_count = 0;
        if (is_waveform) {
            wf_base = static_cast<uint32_t>(normalized.atlas_u0) |
                      (static_cast<uint32_t>(normalized.atlas_v0) << 16u);
            wf_count = static_cast<uint32_t>(normalized.atlas_u1) |
                       (static_cast<uint32_t>(normalized.atlas_v1) << 16u);
            normalized.atlas_u0 = 0;
            normalized.atlas_v0 = 0;
        }

        uint64_t h = 0xcbf29ce484222325ULL;
        const auto* bytes = reinterpret_cast<const unsigned char*>(&normalized);
        for (size_t offset = 0; offset < sizeof(normalized); offset += sizeof(uint64_t)) {
            uint64_t field;
            std::memcpy(&field, bytes + offset, sizeof(field));
            h = fnv1a_64_step(h, field);
        }
        if (clip_idx != core::INVALID_INDEX_U16 && clip_idx < clip_count) {
            h = fnv1a_64_step(h, m_clip_signatures[clip_idx]);
        }
        if (is_waveform && wf_count > 0 && static_cast<size_t>(wf_base) < waveform_data.size()) {
            const size_t avail = std::min<size_t>(
                wf_count, waveform_data.size() - static_cast<size_t>(wf_base));
            const float* src = waveform_data.data() + wf_base;
            for (size_t i = 0; i < avail; ++i) {
                uint32_t bits = 0;
                std::memcpy(&bits, &src[i], sizeof(bits));
                h = fnv1a_64_step(h, bits);
            }
        }
        if (limit_scan && m_prim_signatures[p] != h) {
            const auto& meta = binner->m_prim_meta[p];
            if (meta.visible) {
                x0 = std::min<uint32_t>(x0, meta.tx0);
                y0 = std::min<uint32_t>(y0, meta.ty0);
                x1 = std::max(x1, meta.tx1 + 1u);
                y1 = std::max(y1, meta.ty1 + 1u);
            }
        }
        m_prim_signatures[p] = h;
    }

    const auto* signatures = m_prim_signatures.data();
    auto* previous = m_prev_signatures.data();
    const bool force_all = m_force_all_dirty;
    // 全宽区域连续扫描，局部区域逐行跳过两侧不相关的瓦片。
    const uint32_t end = y1 * tiles_x;
    const bool full_width = x0 == 0 && x1 == tiles_x;
    for (uint32_t row = y0 * tiles_x; row < end; row += tiles_x) {
        const uint32_t first = row + x0;
        const uint32_t stop = full_width ? end : row + x1;
        for (uint32_t t = first; t < stop; ++t) {
            const auto& header = headers[t];
            const uint32_t count = header.primitive_count;
            uint64_t current_hash = 0;

            if (count > 0) {
                current_hash = fnv1a_64_step(0xcbf29ce484222325ULL, count);
                const auto* ids = indices.data() + header.primitive_offset;
                // 常见的单层和双层瓦片不进入循环。
                current_hash = fnv1a_64_step(current_hash, signatures[ids[0]]);
                if (count >= 2) current_hash = fnv1a_64_step(current_hash, signatures[ids[1]]);
                for (uint32_t i = 2; i < count; ++i) {
                    current_hash = fnv1a_64_step(current_hash, signatures[ids[i]]);
                }
                if (current_hash == kInvalidSignature) current_hash ^= 1ULL;
            }

            // reset 后空背景也必须重绘，清除上一帧残影。
            if (!force_all && current_hash == previous[t]) continue;
            previous[t] = current_hash;

            // 连续滚动时脏瓦片列表常常完全一致。仅重写位置发生变化的条目。
            const uint32_t i = dirty_count++;
            if (i < reusable && m_result.dirty_tiles[i].tile_id == t) continue;

            const auto coord = grid.get_tile_coord(t);
            const DirtyTileInfo info{coord.x, coord.y, t, 0};
            if (i < m_result.dirty_tiles.size()) {
                m_result.dirty_coords[i] = coord;
                m_result.dirty_tiles[i] = info;
            } else {
                m_result.dirty_coords.push_back(coord);
                m_result.dirty_tiles.push_back(info);
            }
        }
        if (full_width) break;
    }

    m_force_all_dirty = false;
    m_region_invalidated = false;

    m_result.dirty_coords.resize(dirty_count);
    m_result.dirty_tiles.resize(dirty_count);
    m_result.dirty_count = dirty_count;
    m_result.culling_ratio = (total_tiles > 0)
        ? (1.0 - (static_cast<double>(m_result.dirty_count) / static_cast<double>(total_tiles)))
        : 1.0;
    m_result.dispatch_group_count_x = m_result.dirty_count;
    m_result.dispatch_group_count_y = 1;
    m_result.dispatch_group_count_z = 1;

    return m_result;
}

} // namespace kernetile::tile
