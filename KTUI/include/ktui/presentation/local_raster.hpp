#pragma once

#include <kernetile/renderer.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace ktui::detail {

// The CPU rasterizer writes whole 16x16 tiles. Save disjoint margins only
// after paint callbacks finish, so a nested window paint cannot overwrite them.
inline void raster_bgra_strip(kernetile::KerneTileRenderer& renderer, uint8_t* dst,
                              uint32_t width, uint32_t height,
                              int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    const int32_t left = x0 & ~15, top = y0 & ~15;
    const int32_t right = std::min<int32_t>(width, (x1 + 15) & ~15);
    const int32_t bottom = std::min<int32_t>(height, (y1 + 15) & ~15);
    struct Margin { int32_t x, y, w, h; };
    const std::array<Margin, 4> margins{{
        {left, top, right - left, y0 - top},
        {left, y1, right - left, bottom - y1},
        {left, y0, x0 - left, y1 - y0},
        {x1, y0, right - x1, y1 - y0}
    }};
    size_t size = 0;
    for (const auto& m : margins) size += size_t(m.w) * m.h * 4u;
    thread_local std::vector<uint8_t> saved;
    saved.resize(size);
    auto transfer = [&](bool restore) {
        size_t offset = 0;
        for (const auto& m : margins) {
            if (!m.w) continue;
            const size_t bytes = size_t(m.w) * 4u;
            for (int32_t row = 0; row < m.h; ++row) {
                auto* line = dst + (size_t(m.y + row) * width + m.x) * 4u;
                if (restore) std::memcpy(line, saved.data() + offset, bytes);
                else std::memcpy(saved.data() + offset, line, bytes);
                offset += bytes;
            }
        }
    };
    transfer(false);
    renderer.render_region_to_bgra8(dst, x0, y0, x1 - x0, y1 - y0);
    transfer(true);
}

} // namespace ktui::detail
