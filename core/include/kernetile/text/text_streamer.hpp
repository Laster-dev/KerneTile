#pragma once

#include "kernetile/text/font_engine.hpp"
#include "kernetile/atlas/dynamic_atlas.hpp"
#include "kernetile/core/primitives.hpp"
#include "kernetile/math/color.hpp"
#include <unordered_map>
#include <string_view>
#include <vector>

namespace kernetile::text {

struct CachedGlyph {
    atlas::AtlasRegion region;
    uint32_t width{0};
    uint32_t height{0};
    int32_t bearing_x{0};
    int32_t bearing_y{0};
    bool is_color{false};
    bool is_subpixel{false};
};

struct TextStreamStats {
    uint32_t total_glyphs{0};
    uint32_t cache_hits{0};
    uint32_t cache_misses{0};

    [[nodiscard]] double get_hit_rate() const noexcept {
        return total_glyphs == 0 ? 1.0 : static_cast<double>(cache_hits) / static_cast<double>(total_glyphs);
    }
};

class TextStreamer {
public:
    using ColorAtlasProvider = atlas::DynamicAtlas* (*)(void*);

    TextStreamer(ITextEngine& engine, atlas::DynamicAtlas& atlas,
                 ColorAtlasProvider color_provider = nullptr, void* color_ctx = nullptr)
        : m_engine(engine), m_atlas(atlas), m_color_provider(color_provider), m_color_ctx(color_ctx) {}

    void set_color_atlas_provider(ColorAtlasProvider provider, void* ctx) noexcept {
        m_color_provider = provider;
        m_color_ctx = ctx;
    }

    void set_cleartype_enabled(bool enabled) noexcept {
        m_cleartype_enabled = enabled;
    }
    [[nodiscard]] bool is_cleartype_enabled() const noexcept {
        return m_cleartype_enabled;
    }

    ~TextStreamer() = default;

    TextStreamStats stream_text(
        std::string_view utf8_text,
        float x,
        float y,
        float font_size,
        const math::Color& color,
        std::vector<core::UiPrimitive>& out_primitives,
        uint16_t clip_index = core::INVALID_INDEX_U16,
        float render_scale = 1.0f,
        uint16_t font_weight = 400,
        bool italic = false,
        std::string_view font_family = "",
        bool tabular_nums = false,
        bool enable_stem_darkening = true)
    {
        TextStreamStats stats;
        font_family = resolve_font_family(font_family);
        const float raster_size = font_size * render_scale;
        const auto layout = &m_engine == &shared_text_engine()
            ? layout_text(utf8_text, font_size, font_weight, italic, font_family, tabular_nums)
            : std::make_shared<const TextLayoutResult>(m_engine.shape_text(utf8_text, font_size, font_family, font_weight, italic, tabular_nums));

        for (const auto& gp : layout->glyphs) {
            stats.total_glyphs++;

            // 跳过无形控制字形
            // 光栅化字形并灌入图集
            const float raw_x = (x + gp.x) * render_scale;
            const float raw_y = (y + gp.y) * render_scale;
            const bool use_cleartype = (m_cleartype_enabled && m_engine.supports_cleartype() &&
                                        raster_size <= 32.0f && m_color_provider != nullptr);
            uint32_t sub_phase = 0;
            float base_x = std::floor(raw_x + 0.5f);
            float subpixel_x = 0.0f;
            if (use_cleartype) {
                // 3 相位水平亚像素定位 (0, 1/3, 2/3 px)，精确对齐 LCD R/G/B 三个物理子像素，兼顾锐利笔画与均匀字距
                const float shifted = raw_x + (1.0f / 6.0f);
                base_x = std::floor(shifted);
                sub_phase = std::min<uint32_t>(2u, static_cast<uint32_t>((shifted - base_x) * 3.0f));
                subpixel_x = static_cast<float>(sub_phase) * (1.0f / 3.0f);
            } else if (raster_size <= 32.0f) {
                const float shifted = raw_x + 0.125f;
                base_x = std::floor(shifted);
                sub_phase = static_cast<uint32_t>((shifted - base_x) * 4.0f) & 3u;
                subpixel_x = static_cast<float>(sub_phase) * 0.25f;
            }

            // 64 位复合缓存键: (位 63 为 ClearType 标志，高 29 位为缩放字号，中 2 位为水平亚像素相位，低 32 位为字形 ID)
            const uint64_t size_q = static_cast<uint64_t>(std::max(0L, std::lround(raster_size * 100.0f))) & 0x1FFFFFFFULL;
            const uint64_t ct_bit = use_cleartype ? (1ULL << 63) : 0ULL;
            const uint64_t key = ct_bit | (size_q << 34) | (static_cast<uint64_t>(sub_phase) << 32) | gp.glyph_id;

            auto it = m_glyph_cache.find(key);
            if (it == m_glyph_cache.end()) {
                // 缓存未命中：光栅化字形并灌入图集
                stats.cache_misses++;
                auto raster = use_cleartype
                    ? m_engine.rasterize_glyph_cleartype(gp.glyph_id, raster_size, subpixel_x, enable_stem_darkening)
                    : ((sub_phase != 0)
                        ? m_engine.rasterize_glyph_subpixel(gp.glyph_id, raster_size, subpixel_x, enable_stem_darkening)
                        : m_engine.rasterize_glyph(gp.glyph_id, raster_size, enable_stem_darkening));

                if ((raster.is_color || raster.is_subpixel) && raster.width > 0 && raster.height > 0 && !raster.rgba8_bitmap.empty() && m_color_provider) {
                    if (auto* color_atlas = m_color_provider(m_color_ctx)) {
                        auto region_opt = color_atlas->allocate_and_upload(
                            raster.width,
                            raster.height,
                            raster.rgba8_bitmap.data()
                        );
                        if (region_opt.has_value()) {
                            CachedGlyph cg{
                                .region = *region_opt,
                                .width = raster.width,
                                .height = raster.height,
                                .bearing_x = raster.bearing_x,
                                .bearing_y = raster.bearing_y,
                                .is_color = raster.is_color,
                                .is_subpixel = raster.is_subpixel
                            };
                            it = m_glyph_cache.emplace(key, cg).first;
                        }
                    }
                } else if (raster.width > 0 && raster.height > 0 && !raster.r8_bitmap.empty()) {
                    auto region_opt = m_atlas.allocate_and_upload(
                        raster.width, 
                        raster.height, 
                        raster.r8_bitmap.data()
                    );

                    if (region_opt.has_value()) {
                        CachedGlyph cg{
                            .region = *region_opt,
                            .width = raster.width,
                            .height = raster.height,
                            .bearing_x = raster.bearing_x,
                            .bearing_y = raster.bearing_y,
                            .is_color = false,
                            .is_subpixel = false
                        };
                        it = m_glyph_cache.emplace(key, cg).first;
                    }
                } else {
                    it = m_glyph_cache.emplace(key, CachedGlyph{}).first;
                }
            } else {
                stats.cache_hits++;
            }

            // 若成功获取/缓存字形，发射 80 字节 UiPrimitive
            if (it != m_glyph_cache.end() && it->second.width > 0) {
                const auto& cg = it->second;

                float min_x = base_x + static_cast<float>(cg.bearing_x);
                float min_y = std::floor(raw_y + 0.5f) - static_cast<float>(cg.bearing_y);
                float max_x = min_x + static_cast<float>(cg.width);
                float max_y = min_y + static_cast<float>(cg.height);

                core::UiPrimitive prim{};
                prim.min_x = min_x;
                prim.min_y = min_y;
                prim.max_x = max_x;
                prim.max_y = max_y;

                // 绑定图集定点化 UV
                prim.atlas_u0 = cg.region.u0;
                prim.atlas_v0 = cg.region.v0;
                prim.atlas_u1 = cg.region.u1;
                prim.atlas_v1 = cg.region.v1;

                if (cg.is_color) {
                    // 彩色 Emoji 直通 RGBA8 彩色图集，仅继承外部透明度 color.a
                    prim.color_r = color.a;
                    prim.color_g = color.a;
                    prim.color_b = color.a;
                    prim.color_a = color.a;
                    prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsIcon);
                } else {
                    // 注入预乘颜色
                    prim.color_r = color.r * color.a;
                    prim.color_g = color.g * color.a;
                    prim.color_b = color.b * color.a;
                    prim.color_a = color.a;
                    // 在未使用的 border_width 槽位传入逻辑字号 (供光栅器按感知字号自适应光渗补偿)；
                    // 不能传 raster_size：高 DPI / App 缩放会把物理字号推到 28px 以上，导致浅色模式补偿完全失效
                    prim.border_width = font_size;
                    prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph) |
                        (cg.is_subpixel ? static_cast<uint16_t>(core::PrimitiveFlags::IsSubpixelGlyph) : 0u) |
                        (enable_stem_darkening ? static_cast<uint16_t>(core::PrimitiveFlags::StemDarkening) : 0u);
                }
                prim.clip_index = clip_index;

                out_primitives.push_back(prim);
            }
        }

        return stats;
    }

    void clear_cache() noexcept {
        m_glyph_cache.clear();
    }

    void clear_color_cache() noexcept {
        for (auto it = m_glyph_cache.begin(); it != m_glyph_cache.end(); ) {
            if (it->second.is_color || it->second.is_subpixel) {
                it = m_glyph_cache.erase(it);
            } else {
                ++it;
            }
        }
    }

    [[nodiscard]] size_t get_cached_glyph_count() const noexcept {
        return m_glyph_cache.size();
    }

private:
    ITextEngine& m_engine;
    atlas::DynamicAtlas& m_atlas;
    ColorAtlasProvider m_color_provider{nullptr};
    void* m_color_ctx{nullptr};
    bool m_cleartype_enabled{false};
    std::unordered_map<uint64_t, CachedGlyph> m_glyph_cache;
};

} // namespace kernetile::text
