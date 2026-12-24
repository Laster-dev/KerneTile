#include "kernetile/renderer.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include "compute/ui_compute.hpp"

namespace kernetile {

class KerneTileRendererImpl : public KerneTileRenderer {
public:
    explicit KerneTileRendererImpl(const RendererConfig& config)
        : m_config(config),
          m_grid(config.width, config.height),
          m_dirty_tracker(m_grid.get_total_tiles()),
#if !defined(NDEBUG)
          m_scene_dirty_tracker(m_grid.get_total_tiles()),
#endif
          m_atlas(std::clamp(config.atlas_size, 256u, 4096u),
                  std::clamp(config.atlas_size, 256u, 4096u),
                  atlas::AtlasFormat::R8_UNORM)
    {
        m_dirty_tracker.reset();
#if !defined(NDEBUG)
        m_scene_dirty_tracker.reset();
#endif

        // 2. 初始化文本与字形图集流式通道 (按需惰性绑定 RGBA8 彩色图集以支持彩色 Emoji)
        m_text_streamer = std::make_unique<text::TextStreamer>(
            text::shared_text_engine(), m_atlas, &KerneTileRendererImpl::provide_color_atlas, this);
    }

    void resize(uint32_t new_width, uint32_t new_height) override {
        m_config.width = new_width;
        m_config.height = new_height;
        m_grid = tile::TileGrid(new_width, new_height);
        m_dirty_tracker = tile::DirtyTracker(m_grid.get_total_tiles());
        m_dirty_tracker.reset(); // 强制全量重绘 (包含空/Mica 背景瓦片)，彻底杜绝宽变步长错位花屏
#if !defined(NDEBUG)
        m_scene_dirty_tracker = tile::DirtyTracker(m_grid.get_total_tiles());
        m_scene_dirty_tracker.reset();
#endif
        m_gpu_full_frame = true;
        m_pending_gpu_scroll_blit = {};
        m_pending_chart_scroll_blits.clear();
        m_prev_reveal_boxes.clear();
    }

    [[nodiscard]] bool has_atlas_overflowed() const noexcept override {
        return m_atlas.has_overflowed() ||
               (m_color_atlas && m_color_atlas->has_overflowed()) ||
               m_color_atlas_rebuilt_this_frame;
    }

    void reset_text_atlases() override {
        m_atlas.reset();
        if (m_color_atlas) {
            m_color_atlas->reset();
        }
        m_mask_cache.clear();
        m_image_cache.clear();
        m_text_run_cache.clear();
        if (m_text_streamer) {
            m_text_streamer->clear_cache();
        }
        m_dirty_tracker.reset();
        m_gpu_full_frame = true;
        m_pending_gpu_scroll_blit = {};
        m_pending_chart_scroll_blits.clear();
        m_prev_reveal_boxes.clear();
    }

    void begin_frame() override {
        // 图集满载或发生溢出时在帧首执行安全驱逐/倍增扩容，避免高 DPI + CJK 场景单帧循环溢出丢字
        if (m_atlas.has_overflowed() || m_atlas.get_utilization() >= 0.92) {
            const bool overflowed = m_atlas.has_overflowed();
            const uint32_t cur_sz = m_atlas.get_width();
            if (overflowed && cur_sz < 4096u) {
                const uint32_t next_sz = std::min(4096u, cur_sz * 2u);
                m_atlas = atlas::DynamicAtlas(next_sz, next_sz, atlas::AtlasFormat::R8_UNORM);
                m_text_streamer = std::make_unique<text::TextStreamer>(
                    text::shared_text_engine(), m_atlas, &KerneTileRendererImpl::provide_color_atlas, this);
                m_text_streamer->set_cleartype_enabled(m_cleartype_enabled);
            } else {
                m_atlas.reset();
                if (m_text_streamer) {
                    m_text_streamer->clear_cache();
                }
            }
            m_mask_cache.clear();
            m_text_run_cache.clear();
            m_dirty_tracker.reset();
            m_gpu_full_frame = true;
        }
        if (m_color_atlas && (m_color_atlas->has_overflowed() || m_color_atlas->get_utilization() >= 0.92)) {
            const bool overflowed = m_color_atlas->has_overflowed();
            const uint32_t cur_sz = m_color_atlas->get_width();
            if (overflowed && cur_sz < 2048u) {
                const uint32_t next_sz = std::min(2048u, std::max(512u, cur_sz * 2u));
                m_color_atlas = std::make_unique<atlas::DynamicAtlas>(next_sz, next_sz, atlas::AtlasFormat::RGBA8_UNORM);
            } else {
                m_color_atlas->reset();
            }
            m_image_cache.clear();
            m_text_run_cache.clear();
            if (m_text_streamer) {
                m_text_streamer->clear_color_cache();
            }
            m_dirty_tracker.reset();
            m_gpu_full_frame = true;
        }
        if (m_color_atlas_rebuilt_this_frame) {
            // 上一帧中途发生了彩色图集扩容/重置，前序已提交字形/图标 UV 在上一帧呈现为空白；
            // 本帧必须强制清空脏瓦片哈希并全帧重绘，避免未变瓦片永久残留丢字花屏。
            m_dirty_tracker.reset();
            m_gpu_full_frame = true;
            m_color_atlas_rebuilt_this_frame = false;
        }
        m_primitives.clear();
        m_direct_images.clear();
        m_waveform_data.clear();
        m_dirty_tile_ids.clear();
        m_clip_stack.clear();
#if !defined(NDEBUG)
        m_scene_prim_count = SIZE_MAX;
        m_has_scene_split = false;
#endif
        m_frame_index++;
    }

#if !defined(NDEBUG)
    void mark_scene_end() override {
        m_scene_prim_count = m_primitives.size();
        m_has_scene_split = true;
    }
#endif

    void push_primitive(const core::UiPrimitive& prim) override {
        core::UiPrimitive p = prim;
        if (p.clip_index == core::INVALID_INDEX_U16 && m_clip_stack.depth() > 0) {
            const uint32_t ci = m_clip_stack.current_clip_index();
            if (ci < core::INVALID_INDEX_U16) {
                p.clip_index = static_cast<uint16_t>(ci);
            }
        }
        if (m_config.enable_pixel_snapping) {
            snap_primitive_in_place(p);
        }
        m_primitives.push_back(p);
    }

    uint32_t push_clip(math::Rect rect, float corner_radius) override {
        return m_clip_stack.push_clip(rect, corner_radius);
    }

    uint32_t push_feathered_clip(
        math::Rect rect,
        float corner_radius,
        float top_feather_px,
        float bottom_feather_px,
        float left_feather_px = 0.0f,
        float right_feather_px = 0.0f) override
    {
        uint32_t flags = 0u;
        const bool has_h = (left_feather_px > 0.1f) || (right_feather_px > 0.1f);
        uint32_t reserved = 0u;
        if (!has_h) {
            uint32_t top_q = 0u;
            uint32_t bot_q = 0u;
            if (top_feather_px > 0.1f) {
                flags |= core::kClipFlagFeatherTop;
                top_q = static_cast<uint32_t>(std::lround(std::clamp(top_feather_px, 0.0f, 4095.0f) * 16.0f)) & 0xFFFFu;
            }
            if (bottom_feather_px > 0.1f) {
                flags |= core::kClipFlagFeatherBottom;
                bot_q = static_cast<uint32_t>(std::lround(std::clamp(bottom_feather_px, 0.0f, 4095.0f) * 16.0f)) & 0xFFFFu;
            }
            reserved = top_q | (bot_q << 16u);
        } else {
            auto pack8 = [](float px) -> uint32_t {
                return static_cast<uint32_t>(std::lround(std::clamp(px, 0.0f, 127.5f) * 2.0f)) & 0xFFu;
            };
            uint32_t t8 = 0u, b8 = 0u, l8 = 0u, r8 = 0u;
            if (top_feather_px > 0.1f)    { flags |= core::kClipFlagFeatherTop;    t8 = pack8(top_feather_px); }
            if (bottom_feather_px > 0.1f) { flags |= core::kClipFlagFeatherBottom; b8 = pack8(bottom_feather_px); }
            if (left_feather_px > 0.1f)   { flags |= core::kClipFlagFeatherLeft;   l8 = pack8(left_feather_px); }
            if (right_feather_px > 0.1f)  { flags |= core::kClipFlagFeatherRight;  r8 = pack8(right_feather_px); }
            reserved = t8 | (b8 << 8u) | (l8 << 16u) | (r8 << 24u);
        }
        return m_clip_stack.push_clip(rect, corner_radius, flags, reserved);
    }

    void pop_clip() override {
        m_clip_stack.pop_clip();
    }

    void draw_rect(
        math::Rect rect,
        math::Color color,
        float corner_radius,
        float border_width) override
    {
        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;

        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;

        // 严格遵循 UiPrimitive 不变量契约: 转换为线性光空间预乘颜色 (0 <= C <= A <= 1)
        // 彻底杜绝半透明图元在光栅化混合时因直通色导致的 RGB 饱和白爆死
        prim.color_r = color.r * color.a;
        prim.color_g = color.g * color.a;
        prim.color_b = color.b * color.a;
        prim.color_a = color.a;

        prim.border_width = border_width;
        push_primitive(prim);
    }

    void draw_shadowed_box(
        math::Rect rect,
        math::Color color,
        float corner_radius,
        float shadow_blur,
        float shadow_spread,
        math::Vec2 shadow_offset) override
    {
        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;

        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;

        // 严格遵循 UiPrimitive 不变量契约: 转换为线性光空间预乘颜色 (0 <= C <= A <= 1)
        // 彻底杜绝半透明图元在光栅化混合时因直通色导致的 RGB 饱和白爆死
        prim.color_r = color.r * color.a;
        prim.color_g = color.g * color.a;
        prim.color_b = color.b * color.a;
        prim.color_a = color.a;

        prim.shadow_blur = shadow_blur;
        prim.shadow_spread = shadow_spread;
        prim.shadow_offset_x = shadow_offset.x;
        prim.shadow_offset_y = shadow_offset.y;

        push_primitive(prim);
    }

    void draw_text(
        std::string_view text,
        float x,
        float y,
        float font_size,
        math::Color color) override
    {
        draw_text_scaled(text, x, y, font_size, color, 1.0f);
    }

    void draw_text_scaled(std::string_view text, float x, float y, float font_size,
                          math::Color color, float scale, uint16_t font_weight = 400,
                          bool italic = false, std::string_view font_family = "",
                          bool tabular_nums = false, bool font_gamma = true) override {
        if (!m_text_streamer || text.empty()) return;
        font_family = kernetile::text::resolve_font_family(font_family);
        font_size = kernetile::text::adjust_font_size(font_size);
        font_weight = kernetile::text::adjust_font_weight(font_weight);
        uint16_t clip_idx = (m_clip_stack.depth() > 0) 
            ? static_cast<uint16_t>(m_clip_stack.current_clip_index()) 
            : core::INVALID_INDEX_U16;

        // 帧间文本字形图元切片缓存：静态文字（导航栏/标题/坐标轴/说明）免除 UTF-8 解码与字形图集查表
        if (text.size() <= 160u) {
            uint64_t h = 14695981039346656037ULL;
            auto mix_bytes = [&](const void* data, size_t len) noexcept {
                const auto* p = static_cast<const uint8_t*>(data);
                for (size_t i = 0; i < len; ++i) {
                    h ^= p[i];
                    h *= 1099511628211ULL;
                }
            };
            mix_bytes(text.data(), text.size());
            const uint32_t fs_bits = static_cast<uint32_t>(std::lround(font_size * 16.0f));
            const uint32_t sc_bits = static_cast<uint32_t>(std::lround(scale * 64.0f));
            const uint32_t meta = (static_cast<uint32_t>(font_weight) << 4) |
                                  (italic ? 1u : 0u) | (tabular_nums ? 2u : 0u) | (font_gamma ? 4u : 0u);
            mix_bytes(&fs_bits, sizeof(fs_bits));
            mix_bytes(&sc_bits, sizeof(sc_bits));
            mix_bytes(&meta, sizeof(meta));
            if (!font_family.empty()) mix_bytes(font_family.data(), font_family.size());

            const float px_x = x * scale;
            const float px_y = y * scale;
            const float fx = px_x - std::floor(px_x);
            const float fy = px_y - std::floor(px_y);
            auto it = m_text_run_cache.find(h);
            if (it != m_text_run_cache.end()) {
                const auto& entry = it->second;
                if (entry.text == text && entry.font_family == font_family &&
                    entry.fs_bits == fs_bits && entry.sc_bits == sc_bits && entry.meta == meta &&
                    std::abs(fx - entry.frac_x) < 0.01f && std::abs(fy - entry.frac_y) < 0.01f) {
                    const float dx = std::round(px_x - entry.orig_px_x);
                    const float dy = std::round(px_y - entry.orig_px_y);
                    const float pr = color.r * color.a;
                    const float pg = color.g * color.a;
                    const float pb = color.b * color.a;
                    const float pa = color.a;
                    m_primitives.reserve(m_primitives.size() + entry.prims.size());
                    for (core::UiPrimitive p : entry.prims) {
                        p.min_x += dx;
                        p.max_x += dx;
                        p.min_y += dy;
                        p.max_y += dy;
                        p.clip_index = clip_idx;
                        if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsIcon)) == 0u) {
                            p.color_r = pr;
                            p.color_g = pg;
                            p.color_b = pb;
                            p.color_a = pa;
                        } else {
                            p.color_r = pa;
                            p.color_g = pa;
                            p.color_b = pa;
                            p.color_a = pa;
                        }
                        m_primitives.push_back(p);
                    }
                    return;
                }
            }

            const size_t before = m_primitives.size();
            m_text_streamer->stream_text(
                text, x, y, font_size, color,
                m_primitives, clip_idx, scale, font_weight, italic, font_family, tabular_nums, font_gamma);
            const size_t count = m_primitives.size() - before;
            const bool color_overflow = (m_color_atlas && m_color_atlas->has_overflowed()) || m_color_atlas_rebuilt_this_frame;
            if (count > 0u && count <= 128u && !m_atlas.has_overflowed() && !color_overflow) {
                if (m_text_run_cache.size() >= 512u) {
                    m_text_run_cache.clear();
                }
                TextRunCacheEntry entry{};
                entry.text.assign(text.data(), text.size());
                entry.font_family.assign(font_family.data(), font_family.size());
                entry.fs_bits = fs_bits;
                entry.sc_bits = sc_bits;
                entry.meta = meta;
                entry.orig_px_x = px_x;
                entry.orig_px_y = px_y;
                entry.frac_x = fx;
                entry.frac_y = fy;
                entry.prims.assign(m_primitives.begin() + static_cast<std::ptrdiff_t>(before), m_primitives.end());
                m_text_run_cache[h] = std::move(entry);
            }
            return;
        }

        m_text_streamer->stream_text(
            text, x, y, font_size, color,
            m_primitives, clip_idx, scale, font_weight, italic, font_family, tabular_nums, font_gamma);
    }

    void set_dithering_enabled(bool enabled) override {
        if (m_config.enable_dithering != enabled) {
            m_config.enable_dithering = enabled;
            m_dirty_tracker.reset();
#if !defined(NDEBUG)
            m_scene_dirty_tracker.reset();
#endif
            m_gpu_full_frame = true;
        }
    }

    bool is_dithering_enabled() const noexcept override {
        return m_config.enable_dithering;
    }

    void set_pixel_snapping_enabled(bool enabled) override {
        if (m_config.enable_pixel_snapping != enabled) {
            m_config.enable_pixel_snapping = enabled;
            m_dirty_tracker.reset();
#if !defined(NDEBUG)
            m_scene_dirty_tracker.reset();
#endif
            m_gpu_full_frame = true;
        }
    }

    bool is_pixel_snapping_enabled() const noexcept override {
        return m_config.enable_pixel_snapping;
    }

    void set_font_gamma_enabled(bool enabled) override {
        if (m_config.enable_font_gamma != enabled) {
            m_config.enable_font_gamma = enabled;
            m_dirty_tracker.reset();
#if !defined(NDEBUG)
            m_scene_dirty_tracker.reset();
#endif
            m_gpu_full_frame = true;
        }
    }

    bool is_font_gamma_enabled() const noexcept override {
        return m_config.enable_font_gamma;
    }

    void set_cleartype_enabled(bool enabled) override {
        if (m_cleartype_enabled != enabled) {
            m_cleartype_enabled = enabled;
            if (m_text_streamer) {
                m_text_streamer->set_cleartype_enabled(enabled);
            }
            m_text_run_cache.clear();
            m_dirty_tracker.reset();
            m_gpu_full_frame = true;
        }
    }

    bool is_cleartype_enabled() const noexcept override {
        return m_cleartype_enabled;
    }

    void set_acrylic_grain_enabled(bool enabled) override {
        if (m_config.enable_acrylic_grain != enabled) {
            m_config.enable_acrylic_grain = enabled;
            m_dirty_tracker.reset();
#if !defined(NDEBUG)
            m_scene_dirty_tracker.reset();
#endif
            m_gpu_full_frame = true;
        }
    }

    bool is_acrylic_grain_enabled() const noexcept override {
        return m_config.enable_acrylic_grain;
    }

    void draw_linear_gradient(
        math::Rect rect,
        math::Color start_color,
        math::Color end_color,
        math::Vec2 start_pt,
        math::Vec2 end_pt,
        float corner_radius = 0.0f,
        float border_width = 0.0f,
        bool oklab = true) override
    {
        auto pack_unorm16 = [](float v) noexcept -> uint16_t {
            return static_cast<uint16_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535.0f));
        };

        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;

        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;

        prim.color_r = start_color.r * start_color.a;
        prim.color_g = start_color.g * start_color.a;
        prim.color_b = start_color.b * start_color.a;
        prim.color_a = start_color.a;

        const float er = end_color.r * end_color.a;
        const float eg = end_color.g * end_color.a;
        const float eb = end_color.b * end_color.a;
        const float ea = end_color.a;
        prim.atlas_u0 = pack_unorm16(er);
        prim.atlas_v0 = pack_unorm16(eg);
        prim.atlas_u1 = pack_unorm16(eb);
        prim.atlas_v1 = pack_unorm16(ea);

        prim.border_width = border_width;
        prim.shadow_offset_x = start_pt.x;
        prim.shadow_offset_y = start_pt.y;
        prim.shadow_blur = end_pt.x;
        prim.shadow_spread = end_pt.y;
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::HasLinearGradient);
        if (oklab) {
            prim.flags |= static_cast<uint16_t>(core::PrimitiveFlags::OkLabGradient);
        }
        if (border_width > 0.0f) {
            prim.flags |= static_cast<uint16_t>(core::PrimitiveFlags::HasBorder);
        }

        push_primitive(prim);
    }

    void draw_directional_rim(
        math::Rect rect,
        math::Color top_highlight,
        math::Color bottom_shadow,
        float corner_radius = 8.0f,
        float border_width = 1.0f,
        math::Vec2 light_dir = {0.0f, -1.0f},
        float inner_glow = 0.35f) override
    {
        if (rect.is_empty() || (top_highlight.a <= 0.0005f && bottom_shadow.a <= 0.0005f)) {
            return;
        }
        auto pack_unorm16 = [](float v) noexcept -> uint16_t {
            return static_cast<uint16_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 65535.0f));
        };

        float lx = light_dir.x;
        float ly = light_dir.y;
        const float len = std::hypot(lx, ly);
        if (len > 1e-4f) {
            lx /= len;
            ly /= len;
        } else {
            lx = 0.0f;
            ly = -1.0f;
        }

        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;

        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;

        prim.color_r = top_highlight.r * top_highlight.a;
        prim.color_g = top_highlight.g * top_highlight.a;
        prim.color_b = top_highlight.b * top_highlight.a;
        prim.color_a = top_highlight.a;

        const float br = bottom_shadow.r * bottom_shadow.a;
        const float bg = bottom_shadow.g * bottom_shadow.a;
        const float bb = bottom_shadow.b * bottom_shadow.a;
        const float ba = bottom_shadow.a;
        prim.atlas_u0 = pack_unorm16(br);
        prim.atlas_v0 = pack_unorm16(bg);
        prim.atlas_u1 = pack_unorm16(bb);
        prim.atlas_v1 = pack_unorm16(ba);

        prim.border_width = std::max(0.5f, border_width);
        prim.shadow_blur = 0.0f;
        prim.shadow_spread = std::max(0.0f, inner_glow);
        prim.shadow_offset_x = lx;
        prim.shadow_offset_y = ly;
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::HasDirectionalRim | core::PrimitiveFlags::HasBorder);

        push_primitive(prim);
    }

    void draw_acrylic_panel(
        math::Rect rect,
        math::Color tint,
        float corner_radius = 8.0f,
        float grain_amount = 0.028f,
        float grain_scale = 1.0f) override
    {
        if (rect.is_empty() || tint.a <= 0.0005f) return;
        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;
        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;
        prim.color_r = tint.r * tint.a;
        prim.color_g = tint.g * tint.a;
        prim.color_b = tint.b * tint.a;
        prim.color_a = tint.a;
        prim.border_width = 0.0f;
        prim.shadow_blur = std::max(grain_scale, 1.0f);
        prim.shadow_spread = std::clamp(grain_amount, 0.0f, 0.25f);
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::HasAcrylicGrain);
        push_primitive(prim);
    }

    void draw_backdrop_blur(
        math::Rect rect,
        math::Color tint,
        float corner_radius = 8.0f,
        float blur_radius = 36.0f) override
    {
        if (rect.is_empty() || tint.a <= 0.0005f) return;
        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;
        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;
        prim.color_r = tint.r * tint.a;
        prim.color_g = tint.g * tint.a;
        prim.color_b = tint.b * tint.a;
        prim.color_a = tint.a;
        prim.border_width = 0.0f;
        prim.shadow_blur = std::clamp(blur_radius, 4.0f, 96.0f);
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter);
        push_primitive(prim);
    }

    void draw_inset_shadow(
        math::Rect rect,
        math::Color shadow_color,
        float corner_radius = 6.0f,
        float blur_sigma = 6.0f,
        float spread = 0.0f,
        math::Vec2 offset = {0.0f, 2.0f}) override
    {
        if (rect.is_empty() || shadow_color.a <= 0.0005f) return;
        core::UiPrimitive prim{};
        prim.min_x = rect.min_x;
        prim.min_y = rect.min_y;
        prim.max_x = rect.max_x;
        prim.max_y = rect.max_y;
        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;
        prim.color_r = shadow_color.r * shadow_color.a;
        prim.color_g = shadow_color.g * shadow_color.a;
        prim.color_b = shadow_color.b * shadow_color.a;
        prim.color_a = shadow_color.a;
        prim.border_width = 0.0f;
        prim.shadow_blur = std::max(blur_sigma, 0.25f);
        prim.shadow_spread = spread;
        prim.shadow_offset_x = offset.x;
        prim.shadow_offset_y = offset.y;
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::HasInsetShadow);
        push_primitive(prim);
    }

    void draw_line(
        math::Vec2 p1,
        math::Vec2 p2,
        math::Color color,
        float stroke_width = 1.0f) override
    {
        if (color.a <= 0.0005f || stroke_width <= 0.0f) return;
        const float half_w = std::max(0.25f, stroke_width * 0.5f);
        const float pad = half_w + 1.0f;
        core::UiPrimitive prim{};
        prim.min_x = std::min(p1.x, p2.x) - pad;
        prim.min_y = std::min(p1.y, p2.y) - pad;
        prim.max_x = std::max(p1.x, p2.x) + pad;
        prim.max_y = std::max(p1.y, p2.y) + pad;
        prim.radius_top_left = p1.x;
        prim.radius_top_right = p1.y;
        prim.radius_bottom_right = p2.x;
        prim.radius_bottom_left = p2.y;
        prim.color_r = color.r * color.a;
        prim.color_g = color.g * color.a;
        prim.color_b = color.b * color.a;
        prim.color_a = color.a;
        prim.border_width = half_w;
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsLineSegment);
        push_primitive(prim);
    }

    void draw_waveform(
        math::Rect bounds,
        float x0, float dx,
        float y_base, float y_scale,
        std::span<const float> heights,
        math::Color stroke_color,
        float stroke_width,
        float fill_alpha,
        float dash_period = 0.0f,
        float dash_duty = 0.5f) override
    {
        if (heights.size() < 2 || dx <= 0.0f || stroke_color.a <= 0.0005f) return;
        const uint32_t base = static_cast<uint32_t>(m_waveform_data.size());
        const uint32_t count = static_cast<uint32_t>(heights.size());
        m_waveform_data.reserve(m_waveform_data.size() + (dash_period > 0.0f ? count * 2u : count));
        m_waveform_data.insert(m_waveform_data.end(), heights.begin(), heights.end());
        if (dash_period > 0.0f) {
            // 紧随高度采样追加等长累积弧长表 (单位: 物理像素)，保证虚线在任意陡峭斜率下保持等长
            float acc = 0.0f;
            m_waveform_data.push_back(0.0f);
            for (uint32_t i = 1u; i < count; ++i) {
                const float dy = (heights[i] - heights[i - 1u]) * y_scale;
                acc += std::hypot(dx, dy);
                m_waveform_data.push_back(acc);
            }
        }

        core::UiPrimitive prim{};
        prim.min_x = bounds.min_x;
        prim.min_y = bounds.min_y;
        prim.max_x = bounds.max_x;
        prim.max_y = bounds.max_y;
        prim.radius_top_left = x0;
        prim.radius_top_right = dx;
        prim.radius_bottom_right = y_base;
        prim.radius_bottom_left = y_scale;
        prim.color_r = stroke_color.r * stroke_color.a;
        prim.color_g = stroke_color.g * stroke_color.a;
        prim.color_b = stroke_color.b * stroke_color.a;
        prim.color_a = stroke_color.a;
        prim.border_width = std::max(0.25f, stroke_width * 0.5f);
        prim.shadow_blur = fill_alpha;
        prim.shadow_spread = dash_period;
        prim.shadow_offset_x = dash_duty;
        prim.atlas_u0 = static_cast<uint16_t>(base & 0xFFFFu);
        prim.atlas_v0 = static_cast<uint16_t>((base >> 16u) & 0xFFFFu);
        prim.atlas_u1 = static_cast<uint16_t>(count & 0xFFFFu);
        prim.atlas_v1 = static_cast<uint16_t>((count >> 16u) & 0xFFFFu);
        prim.flags = core::kWaveformFlagBits;
        push_primitive(prim);
    }

    void draw_pointer_reveal(
        math::Rect widget_bounds,
        math::Vec2 cursor_pos,
        float radius,
        math::Color color,
        float corner_radius = 0.0f,
        float border_width = 0.0f,
        float edge_intensity = 1.0f) override
    {
        draw_pointer_reveal_rounded(
            widget_bounds, cursor_pos, radius, color,
            corner_radius, corner_radius, corner_radius, corner_radius,
            border_width, edge_intensity);
    }

    void draw_pointer_reveal_rounded(
        math::Rect widget_bounds,
        math::Vec2 cursor_pos,
        float radius,
        math::Color color,
        float radius_tl,
        float radius_tr,
        float radius_br,
        float radius_bl,
        float border_width = 0.0f,
        float edge_intensity = 1.0f) override
    {
        if (radius <= 0.001f || color.a <= 0.0005f || widget_bounds.is_empty()) return;

        const math::Rect radius_box{
            cursor_pos.x - radius,
            cursor_pos.y - radius,
            cursor_pos.x + radius,
            cursor_pos.y + radius
        };
        const math::Rect clamped = radius_box.intersection(widget_bounds);
        if (clamped.is_empty()) return;

        m_clip_stack.push_clip(widget_bounds, 0.0f, core::kClipFlagRevealBounds);

        core::UiPrimitive prim{};
        prim.min_x = clamped.min_x;
        prim.min_y = clamped.min_y;
        prim.max_x = clamped.max_x;
        prim.max_y = clamped.max_y;

        prim.radius_top_left = radius_tl;
        prim.radius_top_right = radius_tr;
        prim.radius_bottom_right = radius_br;
        prim.radius_bottom_left = radius_bl;

        prim.color_r = color.r * color.a;
        prim.color_g = color.g * color.a;
        prim.color_b = color.b * color.a;
        prim.color_a = color.a;

        prim.border_width = border_width;
        prim.shadow_offset_x = cursor_pos.x;
        prim.shadow_offset_y = cursor_pos.y;
        prim.shadow_blur = radius;
        prim.shadow_spread = edge_intensity;
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsPointerReveal);
        if (border_width > 0.0f) {
            prim.flags |= static_cast<uint16_t>(core::PrimitiveFlags::HasBorder);
        }

        push_primitive(prim);
        m_clip_stack.pop_clip();
    }

    bool has_cached_mask(uint64_t cache_key) const noexcept override {
        return m_mask_cache.find(cache_key) != m_mask_cache.end();
    }

    void draw_alpha_mask(
        uint64_t cache_key,
        math::Rect dst_rect_px,
        uint32_t mask_width,
        uint32_t mask_height,
        const uint8_t* alpha_pixels,
        math::Color tint) override
    {
        if (tint.a <= 0.001f || mask_width == 0 || mask_height == 0) return;

        auto it = m_mask_cache.find(cache_key);
        if (it == m_mask_cache.end()) {
            if (!alpha_pixels) return;
            auto reg = m_atlas.allocate_and_upload(mask_width, mask_height, alpha_pixels, mask_width);
            if (!reg.has_value()) return;
            it = m_mask_cache.emplace(cache_key, *reg).first;
        }

        const auto& region = it->second;
        core::UiPrimitive prim{};
        prim.min_x = dst_rect_px.min_x;
        prim.min_y = dst_rect_px.min_y;
        prim.max_x = dst_rect_px.max_x;
        prim.max_y = dst_rect_px.max_y;

        prim.color_r = tint.r * tint.a;
        prim.color_g = tint.g * tint.a;
        prim.color_b = tint.b * tint.a;
        prim.color_a = tint.a;

        prim.atlas_u0 = region.u0;
        prim.atlas_v0 = region.v0;
        prim.atlas_u1 = region.u1;
        prim.atlas_v1 = region.v1;
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph);

        push_primitive(prim);
    }

    bool has_cached_image(uint64_t cache_key) const noexcept override {
        return m_image_cache.find(cache_key) != m_image_cache.end();
    }

    void invalidate_cached_image(uint64_t cache_key) override {
        if (m_image_cache.erase(cache_key) > 0) {
            m_dirty_tracker.reset();
#if !defined(NDEBUG)
            m_scene_dirty_tracker.reset();
#endif
            m_gpu_full_frame = true;
        }
    }

    void draw_image(
        uint64_t cache_key,
        math::Rect dst_rect_px,
        uint32_t img_width,
        uint32_t img_height,
        const uint8_t* rgba8_pixels,
        float corner_radius,
        math::Color tint,
        math::Rect uv_rect,
        uint32_t frame_revision) override
    {
        if (tint.a <= 0.001f || img_width == 0 || img_height == 0) return;

        if (!m_color_atlas) {
            uint32_t sz = std::clamp(m_config.color_atlas_size, 256u, 2048u);
            if (img_width + 2 > sz || img_height + 2 > sz) {
                sz = std::min(2048u, std::max(sz, std::max(img_width + 2, img_height + 2)));
            }
            m_color_atlas = std::make_unique<atlas::DynamicAtlas>(sz, sz, atlas::AtlasFormat::RGBA8_UNORM);
        }

        auto it = m_image_cache.find(cache_key);
        if (it != m_image_cache.end()) {
            // 同 cache_key 尺寸变化时淘汰旧槽位；尺寸一致且 frame_revision 变化时原地覆写像素（零分配、零 reset 频闪）
            auto& entry = it->second;
            if (entry.region.content_rect.w != img_width || entry.region.content_rect.h != img_height) {
                m_image_cache.erase(it);
                it = m_image_cache.end();
            } else if (entry.revision != frame_revision && rgba8_pixels) {
                m_color_atlas->update_region(entry.region, rgba8_pixels,
                                             static_cast<size_t>(img_width) * 4u, true);
                entry.revision = frame_revision;
            }
        }
        if (it == m_image_cache.end()) {
            if (!rgba8_pixels) return;
            auto reg = m_color_atlas->allocate_and_upload(img_width, img_height, rgba8_pixels,
                                                          static_cast<size_t>(img_width) * 4u, true);
            if (!reg.has_value()) {
                // 若当帧彩色图集空间不足，倍增扩容后重试，避免原地 reset 覆盖同帧已提交的图像槽位
                uint32_t cur_sz = m_color_atlas->get_width();
                uint32_t req_sz = std::max(img_width + 2, img_height + 2);
                uint32_t new_sz = std::min(2048u, std::max(cur_sz * 2u, req_sz));
                if (new_sz > cur_sz) {
                    m_color_atlas = std::make_unique<atlas::DynamicAtlas>(new_sz, new_sz, atlas::AtlasFormat::RGBA8_UNORM);
                } else {
                    m_color_atlas->reset();
                }
                m_image_cache.clear();
                m_text_run_cache.clear();
                if (m_text_streamer) {
                    m_text_streamer->clear_color_cache();
                }
                m_dirty_tracker.reset();
                m_gpu_full_frame = true;
                m_color_atlas_rebuilt_this_frame = true;
                reg = m_color_atlas->allocate_and_upload(img_width, img_height, rgba8_pixels,
                                                         static_cast<size_t>(img_width) * 4u, true);
                if (!reg.has_value()) return;
            }
            it = m_image_cache.emplace(cache_key, CachedImageEntry{*reg, frame_revision}).first;
        }

        const auto& entry = it->second;
        const auto& region = entry.region;
        const float u0_base = static_cast<float>(region.u0) * (1.0f / 65535.0f);
        const float v0_base = static_cast<float>(region.v0) * (1.0f / 65535.0f);
        const float u1_base = static_cast<float>(region.u1) * (1.0f / 65535.0f);
        const float v1_base = static_cast<float>(region.v1) * (1.0f / 65535.0f);

        const float sub_u0 = std::clamp(uv_rect.min_x, 0.0f, 1.0f);
        const float sub_v0 = std::clamp(uv_rect.min_y, 0.0f, 1.0f);
        const float sub_u1 = std::clamp(uv_rect.max_x, 0.0f, 1.0f);
        const float sub_v1 = std::clamp(uv_rect.max_y, 0.0f, 1.0f);

        const float fin_u0 = u0_base + (u1_base - u0_base) * sub_u0;
        const float fin_v0 = v0_base + (v1_base - v0_base) * sub_v0;
        const float fin_u1 = u0_base + (u1_base - u0_base) * sub_u1;
        const float fin_v1 = v0_base + (v1_base - v0_base) * sub_v1;

        core::UiPrimitive prim{};
        prim.min_x = dst_rect_px.min_x;
        prim.min_y = dst_rect_px.min_y;
        prim.max_x = dst_rect_px.max_x;
        prim.max_y = dst_rect_px.max_y;

        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;

        prim.color_r = tint.r * tint.a;
        prim.color_g = tint.g * tint.a;
        prim.color_b = tint.b * tint.a;
        prim.color_a = tint.a;

        prim.atlas_u0 = atlas::AtlasRegion::to_fixed_uv(fin_u0);
        prim.atlas_v0 = atlas::AtlasRegion::to_fixed_uv(fin_v0);
        prim.atlas_u1 = atlas::AtlasRegion::to_fixed_uv(fin_u1);
        prim.atlas_v1 = atlas::AtlasRegion::to_fixed_uv(fin_v1);
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsIcon);
        // 动图切帧时把 frame_revision 写入未用的 shadow_offset_y，使 DirtyTracker 仅标脏该图像覆盖的瓦片
        prim.shadow_offset_y = static_cast<float>(entry.revision & 0xFFFFu);

        push_primitive(prim);
    }

    void draw_direct_image(
        uint64_t cache_key,
        math::Rect dst_rect_px,
        uint32_t img_width,
        uint32_t img_height,
        const uint8_t* rgba8_pixels,
        float corner_radius,
        math::Color tint,
        math::Rect uv_rect,
        uint32_t frame_revision) override
    {
        if (m_gpu_active || compute_ready() || m_external_mode != ExternalOverlayMode::None || !rgba8_pixels) {
            draw_image(cache_key, dst_rect_px, img_width, img_height, rgba8_pixels,
                       corner_radius, tint, uv_rect, frame_revision);
            return;
        }
        if (tint.a <= 0.001f || img_width == 0 || img_height == 0) return;

        const uint32_t dir_idx = static_cast<uint32_t>(m_direct_images.size());
        m_direct_images.push_back(cpu::CpuTileRasterizer::DirectImageRef{
            rgba8_pixels, img_width, img_height, frame_revision
        });

        const float sub_u0 = std::clamp(uv_rect.min_x, 0.0f, 1.0f);
        const float sub_v0 = std::clamp(uv_rect.min_y, 0.0f, 1.0f);
        const float sub_u1 = std::clamp(uv_rect.max_x, 0.0f, 1.0f);
        const float sub_v1 = std::clamp(uv_rect.max_y, 0.0f, 1.0f);

        core::UiPrimitive prim{};
        prim.min_x = dst_rect_px.min_x;
        prim.min_y = dst_rect_px.min_y;
        prim.max_x = dst_rect_px.max_x;
        prim.max_y = dst_rect_px.max_y;

        prim.radius_top_left = corner_radius;
        prim.radius_top_right = corner_radius;
        prim.radius_bottom_right = corner_radius;
        prim.radius_bottom_left = corner_radius;

        prim.color_r = tint.r * tint.a;
        prim.color_g = tint.g * tint.a;
        prim.color_b = tint.b * tint.a;
        prim.color_a = tint.a;

        prim.atlas_u0 = atlas::AtlasRegion::to_fixed_uv(sub_u0);
        prim.atlas_v0 = atlas::AtlasRegion::to_fixed_uv(sub_v0);
        prim.atlas_u1 = atlas::AtlasRegion::to_fixed_uv(sub_u1);
        prim.atlas_v1 = atlas::AtlasRegion::to_fixed_uv(sub_v1);
        prim.flags = static_cast<uint16_t>(core::PrimitiveFlags::IsIcon);
        // shadow_spread == -2.0f 标识纯 CPU 直通外部图像 (免 DynamicAtlas 1MB 拷贝)
        // 将图像内容标识 (cache_key + 像素指针 + 尺寸 + revision) 混入未使用的 shadow_offset_y / border_width，
        // 确保 FNV-1a 脏瓦片追踪能立即感知行重排或异步图标就绪后的内容变化（即使 dir_idx 恰好相同）。
        uint64_t img_sig = cache_key ^ (reinterpret_cast<uintptr_t>(rgba8_pixels) * 0x9E3779B97F4A7C15ULL);
        img_sig ^= (static_cast<uint64_t>(img_width) << 32) | static_cast<uint64_t>(img_height);
        img_sig ^= static_cast<uint64_t>(frame_revision) * 0xBF58476D1CE4E5B9ULL;
        img_sig ^= (img_sig >> 30);
        img_sig *= 0xBF58476D1CE4E5B9ULL;
        img_sig ^= (img_sig >> 27);
        prim.shadow_spread = -2.0f;
        prim.shadow_offset_x = static_cast<float>(dir_idx);
        prim.shadow_offset_y = static_cast<float>(img_sig & 0xFFFFFFu);
        prim.border_width = static_cast<float>((img_sig >> 24) & 0xFFFFFFu);

        push_primitive(prim);
    }

    void end_frame() override {
        auto t0 = std::chrono::high_resolution_clock::now();

        // 0. 剥离完全包含图元的冗余裁剪链：避免 GPU 端对每个图元/像素沿 3~6 层父裁剪链访存与圆角 SDF 运算
        const auto& clips = m_clip_stack.get_clips();
        if (!clips.empty()) {
            const uint32_t clip_count = static_cast<uint32_t>(clips.size());
            auto clip_fully_covers = [](const core::ClipRect& c, float px0, float py0, float px1, float py1) noexcept -> bool {
                float top_f = 0.0f, bot_f = 0.0f, left_f = 0.0f, right_f = 0.0f;
                if ((c.flags & 30u) != 0u) {
                    if ((c.flags & 24u) == 0u) {
                        if ((c.flags & 2u) != 0u) top_f = static_cast<float>(c.reserved & 65535u) * (1.0f / 16.0f) + 1.0f;
                        if ((c.flags & 4u) != 0u) bot_f = static_cast<float>(c.reserved >> 16u) * (1.0f / 16.0f) + 1.0f;
                    } else {
                        if ((c.flags & 2u) != 0u) top_f = static_cast<float>(c.reserved & 255u) * 0.5f + 1.0f;
                        if ((c.flags & 4u) != 0u) bot_f = static_cast<float>((c.reserved >> 8u) & 255u) * 0.5f + 1.0f;
                        if ((c.flags & 8u) != 0u) left_f = static_cast<float>((c.reserved >> 16u) & 255u) * 0.5f + 1.0f;
                        if ((c.flags & 16u) != 0u) right_f = static_cast<float>((c.reserved >> 24u) & 255u) * 0.5f + 1.0f;
                    }
                }
                if (px0 < c.min_x + left_f + 0.5f || px1 > c.max_x - right_f - 0.5f ||
                    py0 < c.min_y + top_f + 0.5f  || py1 > c.max_y - bot_f - 0.5f) {
                    return false;
                }
                if (c.corner_radius > 0.001f) {
                    const float r = c.corner_radius + 0.5f;
                    const bool clear_x = (px0 >= c.min_x + r && px1 <= c.max_x - r);
                    const bool clear_y = (py0 >= c.min_y + r && py1 <= c.max_y - r);
                    if (!clear_x && !clear_y) return false;
                }
                return true;
            };
            for (auto& p : m_primitives) {
                uint32_t cur = p.clip_index;
                if (cur == core::INVALID_INDEX_U16 || cur >= clip_count) continue;
                if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsPointerReveal)) != 0u) continue;
                float px0 = p.min_x - 1.0f;
                float py0 = p.min_y - 1.0f;
                float px1 = p.max_x + 1.0f;
                float py1 = p.max_y + 1.0f;
                if ((p.flags & 0xF672u) == 0u && (p.shadow_blur > 0.0f || p.shadow_spread > 0.0f)) {
                    const float pad = p.shadow_blur * 3.0f + p.shadow_spread + 1.0f;
                    px0 = std::min(px0, p.min_x + p.shadow_offset_x - pad);
                    py0 = std::min(py0, p.min_y + p.shadow_offset_y - pad);
                    px1 = std::max(px1, p.max_x + p.shadow_offset_x + pad);
                    py1 = std::max(py1, p.max_y + p.shadow_offset_y + pad);
                }
                for (uint32_t depth = 0; depth < 64u && cur != core::INVALID_INDEX_U32 && cur < clip_count; ++depth) {
                    const auto& c = clips[cur];
                    if (!clip_fully_covers(c, px0, py0, px1, py1)) break;
                    cur = c.parent_index;
                }
                p.clip_index = (cur == core::INVALID_INDEX_U32 || cur >= clip_count)
                    ? core::INVALID_INDEX_U16
                    : static_cast<uint16_t>(cur);
            }
        }

        // 1. 瓦片网格图元分箱、裁剪链求交与实心遮挡剔除
        m_last_binning = m_binner.bin_primitives(
            m_grid,
            m_primitives,
            m_config.enable_occlusion_culling,
            clips);

        auto t1 = std::chrono::high_resolution_clock::now();

        // 2. FNV-1a 脏瓦片哈希追踪 (按图元内容、裁剪几何链与波形采样数据精确局部标脏)
        m_last_dirty_result = m_dirty_tracker.update(
            m_grid,
            m_last_binning.headers,
            m_last_binning.indices,
            m_primitives,
            clips,
            m_waveform_data);

        // 记录性能与帧指标
        // 累积尚未被 GPU 呈现消费的脏瓦片：同一次 present 之前若发生多次 end_frame()，
        // DirtyTracker 的签名已被前一次推进，后一次结果只含增量；仅取最后一次会永久丢失前序脏瓦片 (花屏/残缺)。
        {
            const uint32_t total_t = m_grid.get_total_tiles();
            if (m_pending_dirty_mask.size() != total_t) {
                m_pending_dirty_mask.assign(total_t, 1u);
            }
            for (const auto& dt : m_last_dirty_result.dirty_tiles) {
                if (dt.tile_id < total_t) m_pending_dirty_mask[dt.tile_id] = 1u;
            }
        }

        m_last_stats.frame_index = m_frame_index;
        m_last_stats.total_primitives = static_cast<uint32_t>(m_primitives.size());
        m_last_stats.total_tiles = m_grid.get_total_tiles();
        m_last_stats.dirty_tiles = m_last_dirty_result.dirty_count;
        m_last_stats.culling_ratio = m_last_dirty_result.culling_ratio * 100.0;
        m_last_stats.cpu_binning_time_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

#if !defined(NDEBUG)
        // 仅 Debug 模式：对纯业务场景图元独立计算脏瓦片，彻底消除调试浮层自反馈循环
        if (m_has_scene_split && m_scene_prim_count <= m_primitives.size()) {
            std::span<const core::UiPrimitive> scene_prims{m_primitives.data(), m_scene_prim_count};
            auto scene_bin = m_scene_binner.bin_primitives(
                m_grid,
                scene_prims,
                m_config.enable_occlusion_culling,
                clips);
            m_last_scene_dirty_result = m_scene_dirty_tracker.update(
                m_grid,
                scene_bin.headers,
                scene_bin.indices,
                scene_prims,
                clips,
                m_waveform_data);
            m_last_scene_stats = m_last_stats;
            m_last_scene_stats.total_primitives = static_cast<uint32_t>(m_scene_prim_count);
            m_last_scene_stats.dirty_tiles = m_last_scene_dirty_result.dirty_count;
            m_last_scene_stats.culling_ratio = m_last_scene_dirty_result.culling_ratio * 100.0;
        } else {
            m_last_scene_stats = m_last_stats;
        }
#endif
        m_has_pending_gpu_frame = true;
    }

    void set_gpu_scroll_blit(uint32_t vx0, uint32_t vy0, uint32_t vx1, uint32_t vy1, int32_t dy_px,
                             const float* extra_dirty_ltrb = nullptr, uint32_t extra_dirty_count = 0) override {
        if (vx1 > vx0 && vy1 > vy0 && dy_px != 0) {
            compute::ScrollBlitOp op{};
            op.vx0 = vx0; op.vy0 = vy0; op.vx1 = vx1; op.vy1 = vy1;
            op.dy_px = dy_px; op.valid = true;
            if (extra_dirty_ltrb && extra_dirty_count > 0) {
                const uint32_t n = std::min<uint32_t>(extra_dirty_count, 2u);
                for (uint32_t i = 0; i < n; ++i) {
                    const float x0 = std::max(static_cast<float>(vx0), extra_dirty_ltrb[i * 4 + 0]);
                    const float y0 = std::max(static_cast<float>(vy0), extra_dirty_ltrb[i * 4 + 1]);
                    const float x1 = std::min(static_cast<float>(vx1), extra_dirty_ltrb[i * 4 + 2]);
                    const float y1 = std::min(static_cast<float>(vy1), extra_dirty_ltrb[i * 4 + 3]);
                    if (x1 > x0 && y1 > y0) {
                        const uint8_t dst_idx = op.extra_dirty_count++;
                        op.extra_dirty_ltrb.push_back(static_cast<uint32_t>(std::floor(x0)));
                        op.extra_dirty_ltrb.push_back(static_cast<uint32_t>(std::floor(y0)));
                        op.extra_dirty_ltrb.push_back(static_cast<uint32_t>(std::ceil(x1)));
                        op.extra_dirty_ltrb.push_back(static_cast<uint32_t>(std::ceil(y1)));
                        (void)dst_idx;
                    }
                }
            }
            m_pending_gpu_scroll_blit = std::move(op);
        } else {
            m_pending_gpu_scroll_blit = {};
        }
    }

    void set_gpu_chart_scroll_blits(const ChartScrollRegionPx* regions, size_t count) override {
        m_pending_chart_scroll_blits.clear();
        if (!regions || count == 0) return;
        const size_t n = std::min<size_t>(count, 8u);
        for (size_t i = 0; i < n; ++i) {
            const auto& r = regions[i];
            if (r.x1 <= r.x0 || r.y1 <= r.y0 || r.dx_px == 0) continue;
            compute::ScrollBlitOp op{};
            op.vx0 = r.x0; op.vy0 = r.y0; op.vx1 = r.x1; op.vy1 = r.y1;
            op.dx_px = r.dx_px;
            op.valid = true;
            if (r.extra_ltrb && r.extra_count > 0) {
                const uint32_t ec = std::min<uint32_t>(r.extra_count, 16u);
                for (uint32_t j = 0; j < ec; ++j) {
                    const uint32_t ex0 = r.extra_ltrb[j * 4 + 0];
                    const uint32_t ey0 = r.extra_ltrb[j * 4 + 1];
                    const uint32_t ex1 = r.extra_ltrb[j * 4 + 2];
                    const uint32_t ey1 = r.extra_ltrb[j * 4 + 3];
                    if (ex1 <= ex0 || ey1 <= ey0) continue;
                    op.extra_dirty_ltrb.push_back(ex0);
                    op.extra_dirty_ltrb.push_back(ey0);
                    op.extra_dirty_ltrb.push_back(ex1);
                    op.extra_dirty_ltrb.push_back(ey1);
                    op.extra_dirty_count++;
                }
            }
            m_pending_chart_scroll_blits.push_back(std::move(op));
        }
    }

    void set_compute_target(void* window, void* display) override {
        m_compute_window = window;
        m_compute_display = display;
        m_external_mode = ExternalOverlayMode::None;
        m_backend = m_config.force_cpu_fallback ? nullptr : compute::create(window, display, m_config.prefer_warp, m_config.transparent_swapchain);
        m_gpu_full_frame = true;
        m_gpu_active = false;
        m_pending_gpu_scroll_blit = {};
        m_pending_chart_scroll_blits.clear();
        m_prev_reveal_boxes.clear();
    }

    bool compute_ready() const noexcept override {
        return m_external_mode == ExternalOverlayMode::None && m_backend && m_backend->ready();
    }

    void set_external_d3d12_target(const ExternalD3D12Target& target) override {
        m_compute_window = nullptr;
        m_compute_display = nullptr;
        m_external_mode = ExternalOverlayMode::D3D12;
        m_backend = m_config.force_cpu_fallback ? nullptr : compute::create_external_d3d12(target);
        m_gpu_full_frame = true;
        m_gpu_active = false;
    }

    bool external_d3d12_ready() const noexcept override {
        return m_external_mode == ExternalOverlayMode::D3D12 && m_backend && m_backend->ready();
    }

    void set_external_d3d11_target(const ExternalD3D11Target& target) override {
        m_compute_window = nullptr;
        m_compute_display = nullptr;
        m_external_mode = ExternalOverlayMode::D3D11;
        m_backend = m_config.force_cpu_fallback ? nullptr : compute::create_external_d3d11(target);
        m_gpu_full_frame = true;
        m_gpu_active = false;
    }

    bool external_d3d11_ready() const noexcept override {
        return m_external_mode == ExternalOverlayMode::D3D11 && m_backend && m_backend->ready();
    }

    void set_external_d3d9_target(const ExternalD3D9Target& target) override {
        m_compute_window = nullptr;
        m_compute_display = nullptr;
        m_external_mode = ExternalOverlayMode::D3D9;
        m_backend = m_config.force_cpu_fallback ? nullptr : compute::create_external_d3d9(target);
        m_d3d9_rgba_buffer.clear();
        m_gpu_full_frame = true;
        m_gpu_active = false;
    }

    bool external_d3d9_ready() const noexcept override {
        return m_external_mode == ExternalOverlayMode::D3D9 && m_backend && m_backend->ready();
    }

    void invalidate_external_device_objects() override {
        if (m_backend) {
            m_backend->invalidate_device_objects();
        }
    }

    void set_mica_backdrop(bool enabled, const std::array<uint32_t, 16>& grid) override {
        bool changed = (m_mica_enabled != enabled);
        if (!changed && enabled) {
            for (size_t i = 0; i < 16; ++i) {
                const uint32_t a = m_mica_grid[i];
                const uint32_t b = grid[i];
                if (a == b) continue;
                auto ch_diff = [](uint32_t x, uint32_t y, unsigned shift) noexcept {
                    int dx = static_cast<int>((x >> shift) & 0xFFu) - static_cast<int>((y >> shift) & 0xFFu);
                    return dx < 0 ? -dx : dx;
                };
                if (ch_diff(a, b, 0) > 2 || ch_diff(a, b, 8) > 2 || ch_diff(a, b, 16) > 2 || ch_diff(a, b, 24) > 2) {
                    changed = true;
                    break;
                }
            }
        }
        if (changed) {
            m_mica_enabled = enabled;
            m_mica_grid = grid;
            m_dirty_tracker.reset();
#if !defined(NDEBUG)
            m_scene_dirty_tracker.reset();
#endif
            m_gpu_full_frame = true;
        }
    }

    compute::Frame build_compute_frame(bool force_all_tiles, bool consume_dirty) {
        m_compute_tiles.clear();
        const uint32_t total_tiles = m_grid.get_total_tiles();
        bool has_backdrop_filter = false;
        std::vector<math::Rect> cur_reveal_boxes;
        for (const auto& p : m_primitives) {
            if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0) {
                has_backdrop_filter = true;
            }
            if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsPointerReveal)) != 0 &&
                p.shadow_blur > 0.001f) {
                const float pad = p.shadow_blur + 2.0f;
                cur_reveal_boxes.push_back(math::Rect{
                    std::max(p.min_x, p.shadow_offset_x - pad),
                    std::max(p.min_y, p.shadow_offset_y - pad),
                    std::min(p.max_x, p.shadow_offset_x + pad),
                    std::min(p.max_y, p.shadow_offset_y + pad)
                });
            }
        }
        const bool full_frame = force_all_tiles || m_gpu_full_frame || has_backdrop_filter;
        compute::ScrollBlitOp active_scroll_blit{};
        std::vector<compute::ScrollBlitOp> active_chart_ops;
        if (!full_frame && consume_dirty && m_gpu_active && m_config.width > 0 && m_config.height > 0) {
            if (m_pending_gpu_scroll_blit.valid) {
                active_scroll_blit = std::move(m_pending_gpu_scroll_blit);
            }
            for (auto& op : m_pending_chart_scroll_blits) {
                const uint32_t k = static_cast<uint32_t>(std::abs(op.dx_px));
                if (op.valid && op.dx_px != 0 && op.vx1 > op.vx0 && op.vy1 > op.vy0 &&
                    k > 0 && k < (op.vx1 - op.vx0) / 2) {
                    active_chart_ops.push_back(std::move(op));
                }
            }
        }
        m_pending_gpu_scroll_blit = {};
        m_pending_chart_scroll_blits.clear();

        if (m_last_binning.headers.size() == total_tiles) {
            auto append = [this](uint32_t x, uint32_t y, uint32_t id) {
                const auto& tile = m_last_binning.headers[id];
                m_compute_tiles.push_back({x, y, tile.primitive_offset, tile.primitive_count});
            };
            if (full_frame) {
                for (uint32_t id = 0; id < total_tiles; ++id) {
                    const auto coord = m_grid.get_tile_coord(id);
                    append(coord.x, coord.y, id);
                }
            } else if (consume_dirty) {
                struct SkipRect { uint32_t x0, y0, x1, y1; };
                std::vector<SkipRect> skip_rects;
                if (active_scroll_blit.valid) {
                    const uint32_t shift = static_cast<uint32_t>(std::abs(active_scroll_blit.dy_px));
                    const uint32_t vh = active_scroll_blit.vy1 - active_scroll_blit.vy0;
                    if (shift > 0 && shift < vh) {
                        SkipRect sr{active_scroll_blit.vx0, 0u, active_scroll_blit.vx1, 0u};
                        if (active_scroll_blit.dy_px < 0) {
                            sr.y0 = active_scroll_blit.vy0;
                            sr.y1 = active_scroll_blit.vy1 - shift;
                        } else {
                            sr.y0 = active_scroll_blit.vy0 + shift;
                            sr.y1 = active_scroll_blit.vy1;
                        }
                        if (sr.x1 > sr.x0 && sr.y1 > sr.y0) skip_rects.push_back(sr);
                    } else {
                        active_scroll_blit = {};
                    }
                }
                for (auto& op : active_chart_ops) {
                    const uint32_t k = static_cast<uint32_t>(std::abs(op.dx_px));
                    SkipRect sr{};
                    sr.y0 = op.vy0;
                    sr.y1 = op.vy1;
                    if (op.dx_px < 0) {
                        sr.x0 = op.vx0;
                        sr.x1 = op.vx1 - k;
                    } else {
                        sr.x0 = op.vx0 + k;
                        sr.x1 = op.vx1;
                    }
                    if (sr.x1 > sr.x0 && sr.y1 > sr.y0) {
                        skip_rects.push_back(sr);
                    } else {
                        op.valid = false;
                    }
                }
                std::vector<uint32_t> all_extra_ltrb;
                auto collect_extra = [&](const compute::ScrollBlitOp& op) {
                    if (!op.valid || op.extra_dirty_count == 0) return;
                    for (uint32_t i = 0; i < op.extra_dirty_count; ++i) {
                        all_extra_ltrb.push_back(op.extra_dirty_ltrb[i * 4 + 0]);
                        all_extra_ltrb.push_back(op.extra_dirty_ltrb[i * 4 + 1]);
                        all_extra_ltrb.push_back(op.extra_dirty_ltrb[i * 4 + 2]);
                        all_extra_ltrb.push_back(op.extra_dirty_ltrb[i * 4 + 3]);
                    }
                };
                collect_extra(active_scroll_blit);
                for (const auto& op : active_chart_ops) collect_extra(op);
                const uint32_t extra_count = static_cast<uint32_t>(all_extra_ltrb.size() / 4u);
                const bool has_skip_rect = !skip_rects.empty();
                auto hits_reveal = [&](float px0, float py0, float px1, float py1) noexcept -> bool {
                    for (const auto& rb : cur_reveal_boxes) {
                        if (px1 > rb.min_x && px0 < rb.max_x && py1 > rb.min_y && py0 < rb.max_y) return true;
                    }
                    for (const auto& rb : m_prev_reveal_boxes) {
                        if (px1 > rb.min_x && px0 < rb.max_x && py1 > rb.min_y && py0 < rb.max_y) return true;
                    }
                    return false;
                };
                auto hits_extra_dirty = [&](uint32_t px0, uint32_t py0, uint32_t px1, uint32_t py1) noexcept -> bool {
                    for (uint32_t i = 0; i < extra_count; ++i) {
                        const uint32_t ex0 = all_extra_ltrb[i * 4 + 0];
                        const uint32_t ey0 = all_extra_ltrb[i * 4 + 1];
                        const uint32_t ex1 = all_extra_ltrb[i * 4 + 2];
                        const uint32_t ey1 = all_extra_ltrb[i * 4 + 3];
                        if (px1 > ex0 && px0 < ex1 && py1 > ey0 && py0 < ey1) return true;
                    }
                    return false;
                };
                const bool has_extra_dirty = has_skip_rect && extra_count > 0;
                uint32_t dbg_kept_outside = 0, dbg_kept_straddle = 0, dbg_kept_reveal = 0, dbg_skipped = 0;
                const std::vector<tile::DirtyTileInfo> pending_dirty = collect_pending_dirty_tiles();
                for (const auto& tile : pending_dirty) {
                    const uint32_t px0 = tile.tx * 16u;
                    const uint32_t py0 = tile.ty * 16u;
                    const uint32_t px1 = std::min(px0 + 16u, m_config.width);
                    const uint32_t py1 = std::min(py0 + 16u, m_config.height);
                    if (has_extra_dirty && hits_extra_dirty(px0, py0, px1, py1)) {
                        // 交由下方去重补发通道统一强制发射（确保搬移带入的空列旧悬停色也一并覆写）
                        continue;
                    }
                    if (has_skip_rect) {
                        bool fully_inside = false;
                        bool intersects = false;
                        for (const auto& sr : skip_rects) {
                            if (px0 >= sr.x0 && py0 >= sr.y0 && px1 <= sr.x1 && py1 <= sr.y1) {
                                fully_inside = true;
                                break;
                            }
                            if (px1 > sr.x0 && px0 < sr.x1 && py1 > sr.y0 && py0 < sr.y1) {
                                intersects = true;
                            }
                        }
                        if (fully_inside) {
                            if (!hits_reveal(static_cast<float>(px0), static_cast<float>(py0),
                                             static_cast<float>(px1), static_cast<float>(py1))) {
                                ++dbg_skipped;
                                continue;
                            } else {
                                ++dbg_kept_reveal;
                            }
                        } else if (intersects) {
                            ++dbg_kept_straddle;
                        } else {
                            ++dbg_kept_outside;
                        }
                    }
                    append(tile.tx, tile.ty, tile.tile_id);
                }
                uint64_t dbg_refs = 0, dbg_maxp = 0;
                for (const auto& t : m_compute_tiles) {
                    dbg_refs += t.count;
                    if (t.count > dbg_maxp) dbg_maxp = t.count;
                }
                if (has_extra_dirty) {
                    const uint32_t tiles_x = m_grid.get_num_tiles_x();
                    const uint32_t tiles_y = m_grid.get_num_tiles_y();
                    if (tiles_x > 0 && tiles_y > 0) {
                        std::vector<uint32_t> extra_tile_ids;
                        for (uint32_t i = 0; i < extra_count; ++i) {
                            const uint32_t ex0 = all_extra_ltrb[i * 4 + 0];
                            const uint32_t ey0 = all_extra_ltrb[i * 4 + 1];
                            const uint32_t ex1 = std::min(m_config.width, all_extra_ltrb[i * 4 + 2]);
                            const uint32_t ey1 = std::min(m_config.height, all_extra_ltrb[i * 4 + 3]);
                            if (ex1 <= ex0 || ey1 <= ey0) continue;
                            const uint32_t tx0 = std::min(ex0 / 16u, tiles_x - 1u);
                            const uint32_t ty0 = std::min(ey0 / 16u, tiles_y - 1u);
                            const uint32_t tx1 = std::min((ex1 + 15u) / 16u, tiles_x);
                            const uint32_t ty1 = std::min((ey1 + 15u) / 16u, tiles_y);
                            for (uint32_t ty = ty0; ty < ty1; ++ty) {
                                for (uint32_t tx = tx0; tx < tx1; ++tx) {
                                    extra_tile_ids.push_back(ty * tiles_x + tx);
                                }
                            }
                        }
                        if (!extra_tile_ids.empty()) {
                            std::sort(extra_tile_ids.begin(), extra_tile_ids.end());
                            extra_tile_ids.erase(std::unique(extra_tile_ids.begin(), extra_tile_ids.end()), extra_tile_ids.end());
                            for (uint32_t id : extra_tile_ids) {
                                if (id < total_tiles) {
                                    const uint32_t tx = id % tiles_x;
                                    const uint32_t ty = id / tiles_x;
                                    append(tx, ty, id);
                                }
                            }
                        }
                    }
                }
            }
        }
        m_prev_reveal_boxes = std::move(cur_reveal_boxes);
        const uint32_t atlas_width = m_atlas.get_width();
        const uint32_t atlas_height = m_atlas.get_height();
        const uint32_t color_atlas_width = m_color_atlas ? m_color_atlas->get_width() : 0u;
        const uint32_t color_atlas_height = m_color_atlas ? m_color_atlas->get_height() : 0u;
        const std::span<const uint8_t> color_atlas_span = m_color_atlas
            ? std::span<const uint8_t>{m_color_atlas->get_pixels(), size_t(color_atlas_width) * color_atlas_height * 4u}
            : std::span<const uint8_t>{};
        const std::span<const atlas::RectU32> color_atlas_updates = m_color_atlas
            ? m_color_atlas->get_dirty_rects()
            : std::span<const atlas::RectU32>{};
        const uint32_t render_flags =
            (m_config.enable_dithering ? compute::kRenderFlagIgnDithering : 0u) |
            (m_config.enable_font_gamma ? compute::kRenderFlagFontGamma : 0u) |
            (m_config.enable_acrylic_grain ? compute::kRenderFlagAcrylicGrain : 0u);
        uint64_t waveform_hash = 0xcbf29ce484222325ULL;
        for (float v : m_waveform_data) {
            uint32_t bits;
            std::memcpy(&bits, &v, sizeof(bits));
            waveform_hash ^= bits;
            waveform_hash *= 0x100000001b3ULL;
        }
        return compute::Frame{m_config.width, m_config.height, m_primitives,
            m_last_binning.indices, m_compute_tiles, m_clip_stack.get_clips(),
            {m_atlas.get_pixels(), size_t(atlas_width) * atlas_height}, atlas_width,
            atlas_height, m_atlas.get_dirty_rects(), m_mica_enabled, m_mica_grid,
            color_atlas_span, color_atlas_width, color_atlas_height, color_atlas_updates,
            render_flags, m_waveform_data, waveform_hash, active_scroll_blit, full_frame,
            std::move(active_chart_ops)};
    }

    bool present_computed_frame(bool force_present) override {
        if (compute_ready()) {
            const std::vector<tile::DirtyTileInfo> dirty = collect_pending_dirty_tiles();
            if (!m_gpu_full_frame && dirty.empty() && !force_present) {
                m_pending_gpu_scroll_blit = {};
                m_pending_chart_scroll_blits.clear();
                return m_gpu_active;
            }
            const compute::Frame frame = build_compute_frame(false, true);
            const auto start = std::chrono::steady_clock::now();
            if (m_backend->submit(frame)) {
                m_atlas.clear_dirty_rects();
                if (m_color_atlas) m_color_atlas->clear_dirty_rects();
                clear_pending_dirty_tiles();
                m_gpu_full_frame = false;
                m_has_pending_gpu_frame = false;
                m_gpu_active = true;
                m_last_stats.render_time_us =
                    std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
                return true;
            }
            // 若 GPU 设备发生异常重置/TDR，立即原地重建 D3D12 后端并重试，绝不让旧交换链冻结卡死在窗口上
            if (m_compute_window && !m_config.force_cpu_fallback) {
                m_backend.reset();
                m_backend = compute::create(m_compute_window, m_compute_display, m_config.prefer_warp, m_config.transparent_swapchain);
                m_gpu_full_frame = true;
                m_pending_gpu_scroll_blit = {};
                m_pending_chart_scroll_blits.clear();
                m_prev_reveal_boxes.clear();
                if (m_backend && m_backend->ready()) {
                    const compute::Frame retry_frame = build_compute_frame(true, true);
                    if (m_backend->submit(retry_frame)) {
                        m_atlas.clear_dirty_rects();
                        if (m_color_atlas) m_color_atlas->clear_dirty_rects();
                        clear_pending_dirty_tiles();
                        m_gpu_full_frame = false;
                        m_has_pending_gpu_frame = false;
                        m_gpu_active = true;
                        return true;
                    }
                }
            }
        }
        m_pending_gpu_scroll_blit = {};
        m_pending_chart_scroll_blits.clear();
        m_prev_reveal_boxes.clear();
        if (m_gpu_active) {
            m_dirty_tracker.reset();
            m_last_dirty_result = m_dirty_tracker.update(m_grid, m_last_binning.headers,
                m_last_binning.indices, m_primitives, m_clip_stack.get_clips(), m_waveform_data);
            m_last_stats.dirty_tiles = m_last_dirty_result.dirty_count;
        }
        m_gpu_full_frame = true;
        m_gpu_active = false;
        return false;
    }

    template <typename SubmitFn>
    bool present_external_gpu_frame(SubmitFn&& submit_fn) {
        // 即使当前帧 UI 无脏瓦片 (m_has_pending_gpu_frame == false)，宿主每一帧重绘游戏画面后仍需将缓存的 m_output 叠加上去
        const compute::Frame frame = build_compute_frame(false, m_has_pending_gpu_frame);
        const auto start = std::chrono::steady_clock::now();
        if (submit_fn(*m_backend, frame)) {
            if (m_has_pending_gpu_frame || m_gpu_full_frame) {
                m_atlas.clear_dirty_rects();
                if (m_color_atlas) m_color_atlas->clear_dirty_rects();
                clear_pending_dirty_tiles();
                if (!m_compute_tiles.empty()) {
                    m_gpu_full_frame = false;
                }
                m_has_pending_gpu_frame = false;
            }
            m_gpu_active = true;
            m_last_stats.render_time_us =
                std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
            return true;
        }
        return false;
    }

    bool present_external_d3d12_frame(const ExternalD3D12DrawParams& params) override {
        if (!external_d3d12_ready()) return false;
        return present_external_gpu_frame([&](compute::Backend& b, const compute::Frame& f) {
            return b.submit_external_d3d12(f, params);
        });
    }

    bool present_external_d3d11_frame(const ExternalD3D11DrawParams& params) override {
        if (!external_d3d11_ready()) return false;
        return present_external_gpu_frame([&](compute::Backend& b, const compute::Frame& f) {
            return b.submit_external_d3d11(f, params);
        });
    }

    bool present_external_d3d9_frame(const ExternalD3D9DrawParams& params) override {
        if (!external_d3d9_ready() || m_config.width == 0 || m_config.height == 0) return false;
        const size_t needed = static_cast<size_t>(m_config.width) * m_config.height * 4u;
        const bool resized_buf = (m_d3d9_rgba_buffer.size() != needed);
        if (resized_buf) {
            m_d3d9_rgba_buffer.assign(needed, 0);
        }
        bool updated = false;
        if (m_has_pending_gpu_frame || m_gpu_full_frame || resized_buf) {
            if (m_last_dirty_result.dirty_count > 0) {
                render_to_rgba8(m_d3d9_rgba_buffer.data());
                updated = true;
            } else if (resized_buf) {
                updated = true;
            }
            m_has_pending_gpu_frame = false;
            m_gpu_full_frame = false;
        }
        const auto start = std::chrono::steady_clock::now();
        const bool ok = m_backend->submit_external_d3d9(
            m_config.width, m_config.height, m_d3d9_rgba_buffer.data(), updated, params);
        if (ok) {
            m_last_stats.render_time_us =
                std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count();
        }
        return ok;
    }

    void render_to_rgba8(uint8_t* dst_buffer) override {
        render_cpu_internal(dst_buffer, false);
    }

    void render_to_bgra8(uint8_t* dst_buffer) override {
        render_cpu_internal(dst_buffer, true);
    }

    void render_region_to_bgra8(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h) override
    {
        render_region_internal(dst_buffer, dirty_x, dirty_y, dirty_w, dirty_h, true, m_mica_enabled, m_mica_grid);
    }

    void render_region_to_rgba8(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h) override
    {
        render_region_internal(dst_buffer, dirty_x, dirty_y, dirty_w, dirty_h, false, m_mica_enabled, m_mica_grid);
    }

    void render_region_with_mica(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h,
        bool output_bgra8,
        bool mica_enabled,
        const std::array<uint32_t, 16>& mica_grid) override
    {
        render_region_internal(dst_buffer, dirty_x, dirty_y, dirty_w, dirty_h, output_bgra8, mica_enabled, mica_grid);
    }

    void render_region_internal(
        uint8_t* dst_buffer,
        uint32_t dirty_x, uint32_t dirty_y,
        uint32_t dirty_w, uint32_t dirty_h,
        bool output_bgra8,
        bool mica_enabled,
        const std::array<uint32_t, 16>& mica_grid)
    {
        if (!dst_buffer || dirty_w == 0u || dirty_h == 0u) return;
        if (dirty_x >= m_config.width || dirty_y >= m_config.height) return;
        dirty_w = std::min(dirty_w, m_config.width - dirty_x);
        dirty_h = std::min(dirty_h, m_config.height - dirty_y);

        const uint32_t tiles_x = m_grid.get_num_tiles_x();
        const uint32_t tiles_y = m_grid.get_num_tiles_y();
        if (tiles_x == 0u || tiles_y == 0u) return;

        const uint32_t tx0 = dirty_x / 16u;
        const uint32_t ty0 = dirty_y / 16u;
        const uint32_t tx1 = std::min(tiles_x - 1u, (dirty_x + dirty_w - 1u) / 16u);
        const uint32_t ty1 = std::min(tiles_y - 1u, (dirty_y + dirty_h - 1u) / 16u);
        const uint32_t local_tx = tx1 - tx0 + 1u;
        const uint32_t local_ty = ty1 - ty0 + 1u;
        const uint32_t local_tile_count = local_tx * local_ty;

        // 仅对落入 [tx0..tx1] x [ty0..ty1] 的局部瓦片建立轻量级紧凑分箱，彻底跳过全屏瓦片清零、分箱与 Hash！
        const uint32_t total_tiles = tiles_x * tiles_y;
        if (m_region_headers.size() < total_tiles) {
            m_region_headers.resize(total_tiles);
        }
        m_region_counts.assign(local_tile_count, 0u);
        m_region_dirty_ids.clear();
        m_region_dirty_ids.reserve(local_tile_count);

        const uint32_t prim_count = static_cast<uint32_t>(m_primitives.size());
        const auto clips = m_clip_stack.get_clips();
        m_region_prim_meta.clear();
        m_region_prim_meta.reserve(prim_count);
        const int reg_px0 = static_cast<int>(tx0 * 16u);
        const int reg_py0 = static_cast<int>(ty0 * 16u);
        const int reg_px1 = static_cast<int>((tx1 + 1u) * 16u);
        const int reg_py1 = static_cast<int>((ty1 + 1u) * 16u);

        for (uint32_t pi = 0; pi < prim_count; ++pi) {
            const auto& p = m_primitives[pi];
            const bool is_reveal = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsPointerReveal)) != 0u;
            const bool is_glyph_or_icon = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph | core::PrimitiveFlags::IsIcon)) != 0u;
            float bmin_x = p.min_x;
            float bmin_y = p.min_y;
            float bmax_x = p.max_x;
            float bmax_y = p.max_y;
            float pad = 1.0f;
            if (is_reveal) {
                const float rr = p.shadow_blur;
                if (rr <= 0.001f) continue;
                bmin_x = std::max(bmin_x, p.shadow_offset_x - rr - 1.0f);
                bmin_y = std::max(bmin_y, p.shadow_offset_y - rr - 1.0f);
                bmax_x = std::min(bmax_x, p.shadow_offset_x + rr + 1.0f);
                bmax_y = std::min(bmax_y, p.shadow_offset_y + rr + 1.0f);
                if (bmin_x >= bmax_x || bmin_y >= bmax_y) continue;
            } else if (p.shadow_blur > 0.0f && !is_glyph_or_icon) {
                pad = p.shadow_blur * 3.0f + std::max(std::abs(p.shadow_offset_x), std::abs(p.shadow_offset_y)) +
                      std::max(0.0f, p.shadow_spread) + 2.0f;
            }
            if (p.clip_index != core::INVALID_INDEX_U16 && p.clip_index < clips.size()) {
                uint32_t curr = p.clip_index;
                uint32_t safety = 0;
                while (curr != core::INVALID_INDEX_U32 && curr < clips.size() && safety < 32) {
                    ++safety;
                    const auto& cl = clips[curr];
                    bmin_x = std::max(bmin_x, cl.min_x);
                    bmin_y = std::max(bmin_y, cl.min_y);
                    bmax_x = std::min(bmax_x, cl.max_x);
                    bmax_y = std::min(bmax_y, cl.max_y);
                    curr = cl.parent_index;
                }
                if (bmin_x >= bmax_x || bmin_y >= bmax_y) continue;
            }
            const int px0 = std::max<int>(reg_px0, static_cast<int>(std::floor(bmin_x - pad)));
            const int py0 = std::max<int>(reg_py0, static_cast<int>(std::floor(bmin_y - pad)));
            const int px1 = std::min<int>(reg_px1, static_cast<int>(std::ceil(bmax_x + pad)));
            const int py1 = std::min<int>(reg_py1, static_cast<int>(std::ceil(bmax_y + pad)));
            if (px1 <= px0 || py1 <= py0) continue;

            RegionPrimMeta meta{};
            meta.prim_idx = pi;
            meta.ptx0 = static_cast<uint16_t>(static_cast<uint32_t>(px0) / 16u);
            meta.pty0 = static_cast<uint16_t>(static_cast<uint32_t>(py0) / 16u);
            meta.ptx1 = static_cast<uint16_t>(std::min(tx1, static_cast<uint32_t>(px1 - 1) / 16u));
            meta.pty1 = static_cast<uint16_t>(std::min(ty1, static_cast<uint32_t>(py1 - 1) / 16u));

            // 空心边框内部瓦片剔除（与全屏 TileBinner 保持一致）
            if (p.border_width > 0.0f && !is_glyph_or_icon && !is_reveal && p.shadow_blur <= 0.0f &&
                (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter | core::PrimitiveFlags::HasInsetShadow | core::PrimitiveFlags::IsLineSegment)) == 0u) {
                const float cap_r = std::min((p.max_x - p.min_x) * 0.5f, (p.max_y - p.min_y) * 0.5f);
                const float max_r = std::max({p.radius_top_left, p.radius_top_right, p.radius_bottom_right, p.radius_bottom_left});
                const float corner_reach = std::min(cap_r, std::min(max_r, cap_r) * 1.36f);
                const float inset = p.border_width + corner_reach + 1.0f;
                const float ix0_f = p.min_x + inset;
                const float iy0_f = p.min_y + inset;
                const float ix1_f = p.max_x - inset;
                const float iy1_f = p.max_y - inset;
                if (ix1_f - ix0_f >= 32.0f && iy1_f - iy0_f >= 32.0f) {
                    const int htx0 = static_cast<int>(std::ceil(ix0_f / 16.0f));
                    const int hty0 = static_cast<int>(std::ceil(iy0_f / 16.0f));
                    const int htx1 = static_cast<int>(std::floor(ix1_f / 16.0f)) - 1;
                    const int hty1 = static_cast<int>(std::floor(iy1_f / 16.0f)) - 1;
                    if (htx0 <= htx1 && hty0 <= hty1) {
                        meta.hollow = 1u;
                        meta.htx0 = static_cast<uint16_t>(std::max<int>(0, htx0));
                        meta.hty0 = static_cast<uint16_t>(std::max<int>(0, hty0));
                        meta.htx1 = static_cast<uint16_t>(std::max<int>(0, htx1));
                        meta.hty1 = static_cast<uint16_t>(std::max<int>(0, hty1));
                    }
                }
            }
            m_region_prim_meta.push_back(meta);

            for (uint32_t ty = meta.pty0; ty <= meta.pty1; ++ty) {
                const uint32_t row = (ty - ty0) * local_tx;
                if (meta.hollow && ty >= meta.hty0 && ty <= meta.hty1) {
                    const uint32_t left_end = std::min<uint32_t>(meta.ptx1 + 1u, meta.htx0);
                    for (uint32_t tx = meta.ptx0; tx < left_end; ++tx) {
                        m_region_counts[row + (tx - tx0)]++;
                    }
                    const uint32_t right_start = std::max<uint32_t>(meta.ptx0, static_cast<uint32_t>(meta.htx1) + 1u);
                    for (uint32_t tx = right_start; tx <= meta.ptx1; ++tx) {
                        m_region_counts[row + (tx - tx0)]++;
                    }
                } else {
                    for (uint32_t tx = meta.ptx0; tx <= meta.ptx1; ++tx) {
                        m_region_counts[row + (tx - tx0)]++;
                    }
                }
            }
        }

        uint32_t total_refs = 0u;
        m_region_write_pos.resize(local_tile_count);
        for (uint32_t ly = 0; ly < local_ty; ++ly) {
            for (uint32_t lx = 0; lx < local_tx; ++lx) {
                const uint32_t li = ly * local_tx + lx;
                const uint32_t tid = (ty0 + ly) * tiles_x + (tx0 + lx);
                m_region_headers[tid].primitive_offset = total_refs;
                m_region_headers[tid].primitive_count = static_cast<uint16_t>(std::min<uint32_t>(m_region_counts[li], 0xFFFFu));
                m_region_write_pos[li] = total_refs;
                total_refs += m_region_counts[li];
                m_region_dirty_ids.push_back(tid);
            }
        }
        m_region_indices.resize(total_refs);
        for (const auto& meta : m_region_prim_meta) {
            for (uint32_t ty = meta.pty0; ty <= meta.pty1; ++ty) {
                const uint32_t row = (ty - ty0) * local_tx;
                if (meta.hollow && ty >= meta.hty0 && ty <= meta.hty1) {
                    const uint32_t left_end = std::min<uint32_t>(meta.ptx1 + 1u, meta.htx0);
                    for (uint32_t tx = meta.ptx0; tx < left_end; ++tx) {
                        m_region_indices[m_region_write_pos[row + (tx - tx0)]++] = meta.prim_idx;
                    }
                    const uint32_t right_start = std::max<uint32_t>(meta.ptx0, static_cast<uint32_t>(meta.htx1) + 1u);
                    for (uint32_t tx = right_start; tx <= meta.ptx1; ++tx) {
                        m_region_indices[m_region_write_pos[row + (tx - tx0)]++] = meta.prim_idx;
                    }
                } else {
                    for (uint32_t tx = meta.ptx0; tx <= meta.ptx1; ++tx) {
                        m_region_indices[m_region_write_pos[row + (tx - tx0)]++] = meta.prim_idx;
                    }
                }
            }
        }

        cpu::CpuTileRasterizer::RenderParams params{};
        params.width = m_config.width;
        params.height = m_config.height;
        params.primitives = m_primitives;
        params.tile_indices = m_region_indices;
        params.tile_headers = m_region_headers;
        params.dirty_tiles = m_region_dirty_ids;
        params.clip_rects = clips;
        params.atlas_pixels = m_atlas.get_pixels();
        params.atlas_width = m_atlas.get_width();
        params.atlas_height = m_atlas.get_height();
        params.color_atlas_pixels = m_color_atlas ? m_color_atlas->get_pixels() : nullptr;
        params.color_atlas_width = m_color_atlas ? m_color_atlas->get_width() : 0u;
        params.color_atlas_height = m_color_atlas ? m_color_atlas->get_height() : 0u;
        params.direct_images = m_direct_images;
        params.waveform_data = m_waveform_data;
        params.mica_enabled = mica_enabled;
        params.mica_grid = mica_grid;
        params.enable_dithering = m_config.enable_dithering;
        params.enable_font_gamma = m_config.enable_font_gamma;
        params.enable_acrylic_grain = m_config.enable_acrylic_grain;
        params.output_bgra8 = output_bgra8;

        cpu::CpuTileRasterizer::render(params, dst_buffer);
        m_atlas.clear_dirty_rects();
        if (m_color_atlas) m_color_atlas->clear_dirty_rects();
    }

    [[nodiscard]] size_t recorded_primitive_count() const noexcept override {
        return m_primitives.size();
    }

    void capture_backdrop_primitives(
        math::Rect region_px, size_t max_prim_index, std::vector<core::UiPrimitive>& out) const override
    {
        out.clear();
        const size_t lim = std::min(max_prim_index, m_primitives.size());
        for (size_t i = 0; i < lim && out.size() < 8u; ++i) {
            core::UiPrimitive p = m_primitives[i];
            if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph | core::PrimitiveFlags::IsIcon | core::PrimitiveFlags::IsBackdropFilter)) != 0u) continue;
            if (p.border_width > 0.0f) continue;
            if (p.min_x <= region_px.min_x + 1.0f && p.max_x >= region_px.max_x - 1.0f &&
                p.min_y <= region_px.min_y + 1.0f && p.max_y >= region_px.max_y - 1.0f) {
                // 输出已严格限制在滚动视口内部，清除外层容器裁剪索引以免引用失效
                p.clip_index = core::INVALID_INDEX_U16;
                out.push_back(p);
            }
        }
    }

    [[nodiscard]] bool has_overlapping_primitives_after(
        math::Rect region_px, size_t min_prim_index) const override
    {
        for (size_t i = min_prim_index; i < m_primitives.size(); ++i) {
            const auto& p = m_primitives[i];
            float pad = 1.0f;
            if (p.shadow_blur > 0.0f &&
                (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph | core::PrimitiveFlags::IsIcon |
                                                 core::PrimitiveFlags::IsPointerReveal)) == 0u) {
                pad = p.shadow_blur * 3.0f + std::max(std::abs(p.shadow_offset_x), std::abs(p.shadow_offset_y)) +
                      std::max(0.0f, p.shadow_spread) + 2.0f;
            }
            if (p.max_x + pad <= region_px.min_x || p.min_x - pad >= region_px.max_x ||
                p.max_y + pad <= region_px.min_y || p.min_y - pad >= region_px.max_y) {
                continue;
            }
            // 空心外描边（如无边框窗口末尾绘制的全屏 1px paint_outer_border）：
            // 若 region_px 严格位于空心内部，不构成遮挡！
            if (p.border_width > 0.0f && p.shadow_blur <= 0.0f &&
                (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph | core::PrimitiveFlags::IsIcon |
                                                 core::PrimitiveFlags::IsBackdropFilter | core::PrimitiveFlags::HasInsetShadow |
                                                 core::PrimitiveFlags::IsLineSegment)) == 0u) {
                const float max_r = std::max({p.radius_top_left, p.radius_top_right, p.radius_bottom_right, p.radius_bottom_left});
                const float inset = p.border_width + max_r + 1.0f;
                if (p.min_x + inset <= region_px.min_x && p.max_x - inset >= region_px.max_x &&
                    p.min_y + inset <= region_px.min_y && p.max_y - inset >= region_px.max_y) {
                    continue;
                }
            }
            return true;
        }
        return false;
    }

    [[nodiscard]] bool capture_intersecting_backdrop_primitives(
        math::Rect region_px, size_t max_prim_index, std::vector<core::UiPrimitive>& out) const override
    {
        out.clear();
        const size_t lim = std::min(max_prim_index, m_primitives.size());
        const auto clips = m_clip_stack.get_clips();
        for (size_t i = 0; i < lim; ++i) {
            core::UiPrimitive p = m_primitives[i];
            float pad = 1.0f;
            if (p.shadow_blur > 0.0f &&
                (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph | core::PrimitiveFlags::IsIcon |
                                                 core::PrimitiveFlags::IsPointerReveal)) == 0u) {
                pad = p.shadow_blur * 3.0f + std::max(std::abs(p.shadow_offset_x), std::abs(p.shadow_offset_y)) +
                      std::max(0.0f, p.shadow_spread) + 2.0f;
            }
            if (p.max_x + pad <= region_px.min_x || p.min_x - pad >= region_px.max_x ||
                p.max_y + pad <= region_px.min_y || p.min_y - pad >= region_px.max_y) {
                continue;
            }
            if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0u) {
                out.clear();
                return false;
            }
            if (p.clip_index != core::INVALID_INDEX_U16 && p.clip_index < clips.size()) {
                // 若背景图元本身依赖裁剪链且该裁剪的内接平直区未完全覆盖 region_px，安全回退全帧
                uint32_t curr = p.clip_index;
                uint32_t safety = 0;
                while (curr != core::INVALID_INDEX_U32 && curr < clips.size() && safety < 32) {
                    ++safety;
                    const auto& cl = clips[curr];
                    const float cr = (cl.corner_radius > 0.001f) ? (cl.corner_radius + 0.5f) : -0.01f;
                    if (cl.min_x + cr > region_px.min_x || cl.max_x - cr < region_px.max_x ||
                        cl.min_y + cr > region_px.min_y || cl.max_y - cr < region_px.max_y) {
                        out.clear();
                        return false;
                    }
                    curr = cl.parent_index;
                }
            }
            if (out.size() >= 64u) {
                out.clear();
                return false;
            }
            p.clip_index = core::INVALID_INDEX_U16;
            out.push_back(p);
        }
        return true;
    }

    void invalidate_dirty_region(uint32_t x, uint32_t y, uint32_t w, uint32_t h) override {
        if (w == 0u || h == 0u) return;
        const uint32_t tiles_x = m_grid.get_num_tiles_x();
        const uint32_t tiles_y = m_grid.get_num_tiles_y();
        if (tiles_x == 0u || tiles_y == 0u) return;
        if (x >= m_config.width || y >= m_config.height) return;
        w = std::min(w, m_config.width - x);
        h = std::min(h, m_config.height - y);
        const uint32_t tx0 = x / 16u;
        const uint32_t ty0 = y / 16u;
        const uint32_t tx1 = std::min(tiles_x - 1u, (x + w - 1u) / 16u);
        const uint32_t ty1 = std::min(tiles_y - 1u, (y + h - 1u) / 16u);
        m_dirty_tracker.invalidate_region(tiles_x, tx0, ty0, tx1, ty1);
    }

    void push_raw_primitives(std::span<const core::UiPrimitive> prims) override {
        m_primitives.insert(m_primitives.end(), prims.begin(), prims.end());
    }

    void set_scroll_blit_skip_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h) override {
        m_skip_x = x;
        m_skip_y = y;
        m_skip_w = w;
        m_skip_h = h;
    }

    void render_cpu_internal(uint8_t* dst_buffer, bool output_bgra8) {
        const uint32_t skip_x0 = m_skip_x;
        const uint32_t skip_y0 = m_skip_y;
        const uint32_t skip_x1 = m_skip_x + m_skip_w;
        const uint32_t skip_y1 = m_skip_y + m_skip_h;
        const bool has_skip_rect = (m_skip_w > 0u && m_skip_h > 0u);
        m_skip_x = m_skip_y = m_skip_w = m_skip_h = 0u;

        if (!dst_buffer) return;
        if (m_last_dirty_result.dirty_count == 0) return; // 零脏瓦片直接跳过，零开销！

        auto t0 = std::chrono::high_resolution_clock::now();

        // 仅收集真正发生几何、色彩或层叠变化的脏瓦片 (复用持久内存，零堆分配)
        // 若存在 IsBackdropFilter（弹出层毛玻璃），Pass 2 会读取并覆盖其 [rx0..rx1] x [ry0..ry1] 区域，
        // 必须将该区域内的全部瓦片纳入 Pass 1（重绘干净背景）与 Pass 3（补绘弹出层前景），防止二次模糊与丢字。
        m_dirty_tile_ids.clear();
        bool has_backdrop_filter = false;
        for (const auto& p : m_primitives) {
            if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0) {
                has_backdrop_filter = true;
                break;
            }
        }
        const uint32_t grid_tiles_x = m_grid.get_num_tiles_x();
        auto is_tile_skipped = [&](uint32_t tid) noexcept -> bool {
            if (!has_skip_rect || grid_tiles_x == 0u) return false;
            const uint32_t tx = tid % grid_tiles_x;
            const uint32_t ty = tid / grid_tiles_x;
            const uint32_t px0 = tx * 16u;
            const uint32_t py0 = ty * 16u;
            const uint32_t px1 = std::min(px0 + 16u, m_config.width);
            const uint32_t py1 = std::min(py0 + 16u, m_config.height);
            return (px0 >= skip_x0 && py0 >= skip_y0 && px1 <= skip_x1 && py1 <= skip_y1);
        };
        if (!has_backdrop_filter) {
            m_dirty_tile_ids.reserve(m_last_dirty_result.dirty_count);
            for (const auto& dt : m_last_dirty_result.dirty_tiles) {
                if (!is_tile_skipped(dt.tile_id)) {
                    m_dirty_tile_ids.push_back(dt.tile_id);
                }
            }
        } else {
            const uint32_t total_tiles = m_grid.get_total_tiles();
            const uint32_t tiles_x = m_grid.get_num_tiles_x();
            const uint32_t tiles_y = m_grid.get_num_tiles_y();
            m_backdrop_tile_marks.assign(total_tiles, 0u);
            for (const auto& dt : m_last_dirty_result.dirty_tiles) {
                if (dt.tile_id < total_tiles) {
                    m_backdrop_tile_marks[dt.tile_id] = 1u;
                }
            }
            struct BackdropTileBox {
                uint32_t tx0, ty0, tx1, ty1;
                bool active{false};
            };
            std::vector<BackdropTileBox> bd_boxes;
            for (const auto& p : m_primitives) {
                if ((p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) == 0) continue;
                const int bx0 = std::clamp(static_cast<int>(std::floor(p.min_x)), 0, static_cast<int>(m_config.width));
                const int by0 = std::clamp(static_cast<int>(std::floor(p.min_y)), 0, static_cast<int>(m_config.height));
                const int bx1 = std::clamp(static_cast<int>(std::ceil(p.max_x)), 0, static_cast<int>(m_config.width));
                const int by1 = std::clamp(static_cast<int>(std::ceil(p.max_y)), 0, static_cast<int>(m_config.height));
                if (bx1 <= bx0 || by1 <= by0) continue;
                const int pad = std::clamp(static_cast<int>(std::ceil(p.shadow_blur * 1.0f)), 24, 56);
                const uint32_t rx0 = static_cast<uint32_t>(std::max(0, bx0 - pad));
                const uint32_t ry0 = static_cast<uint32_t>(std::max(0, by0 - pad));
                const uint32_t rx1 = static_cast<uint32_t>(std::min(static_cast<int>(m_config.width), bx1 + pad));
                const uint32_t ry1 = static_cast<uint32_t>(std::min(static_cast<int>(m_config.height), by1 + pad));
                if (rx1 <= rx0 || ry1 <= ry0 || tiles_x == 0 || tiles_y == 0) continue;
                bd_boxes.push_back(BackdropTileBox{
                    rx0 / 16u,
                    ry0 / 16u,
                    std::min(tiles_x - 1u, (rx1 - 1u) / 16u),
                    std::min(tiles_y - 1u, (ry1 - 1u) / 16u),
                    false
                });
            }
            // 按需不动点扩散：仅当某个 IsBackdropFilter 的采样区域与当前脏瓦片相交时，才将其扩边区域标脏，
            // 避免屏幕另一角完全静止的 Toast/弹窗被迫全量重绘并拉大 GDI 提交外接矩形
            bool expanded = true;
            while (expanded) {
                expanded = false;
                for (auto& b : bd_boxes) {
                    if (b.active) continue;
                    bool hit_dirty = false;
                    for (uint32_t ty = b.ty0; ty <= b.ty1 && !hit_dirty; ++ty) {
                        const uint32_t row_base = ty * tiles_x;
                        for (uint32_t tx = b.tx0; tx <= b.tx1; ++tx) {
                            if (m_backdrop_tile_marks[row_base + tx] != 0u) {
                                hit_dirty = true;
                                break;
                            }
                        }
                    }
                    if (!hit_dirty) continue;
                    b.active = true;
                    expanded = true;
                    for (uint32_t ty = b.ty0; ty <= b.ty1; ++ty) {
                        const uint32_t row_base = ty * tiles_x;
                        for (uint32_t tx = b.tx0; tx <= b.tx1; ++tx) {
                            m_backdrop_tile_marks[row_base + tx] = 1u;
                        }
                    }
                }
            }
            for (uint32_t id = 0; id < total_tiles; ++id) {
                if (m_backdrop_tile_marks[id] != 0u) {
                    m_dirty_tile_ids.push_back(id);
                }
            }
        }

        // 调用 CPU 软件光栅引擎 (即使在无 GPU 硬件环境下依然能以极致速度精准渲染)
        cpu::CpuTileRasterizer::RenderParams params{};
        params.width = m_config.width;
        params.height = m_config.height;
        params.primitives = m_primitives;
        params.tile_indices = m_last_binning.indices;
        params.tile_headers = m_last_binning.headers;
        params.dirty_tiles = m_dirty_tile_ids;
        params.clip_rects = m_clip_stack.get_clips();
        params.atlas_pixels = m_atlas.get_pixels();
        params.atlas_width = m_atlas.get_width();
        params.atlas_height = m_atlas.get_height();
        params.color_atlas_pixels = m_color_atlas ? m_color_atlas->get_pixels() : nullptr;
        params.color_atlas_width = m_color_atlas ? m_color_atlas->get_width() : 0u;
        params.color_atlas_height = m_color_atlas ? m_color_atlas->get_height() : 0u;
        params.direct_images = m_direct_images;
        params.waveform_data = m_waveform_data;
        params.mica_enabled = m_mica_enabled;
        params.mica_grid = m_mica_grid;
        params.enable_dithering = m_config.enable_dithering;
        params.enable_font_gamma = m_config.enable_font_gamma;
        params.enable_acrylic_grain = m_config.enable_acrylic_grain;
        params.output_bgra8 = output_bgra8;

        cpu::CpuTileRasterizer::render(params, dst_buffer);

        // CPU 渲染路径下同样消费掉图集脏矩形记录，防止动图播放时 m_dirty_rects 无限累积
        m_atlas.clear_dirty_rects();
        if (m_color_atlas) m_color_atlas->clear_dirty_rects();

        auto t1 = std::chrono::high_resolution_clock::now();
        m_last_stats.render_time_us = std::chrono::duration<double, std::micro>(t1 - t0).count();
    }

    bool get_last_dirty_bounds(uint32_t& out_x, uint32_t& out_y, uint32_t& out_w, uint32_t& out_h) const override {
        if (m_last_dirty_result.dirty_count == 0) return false;
        uint32_t min_tx = UINT32_MAX, min_ty = UINT32_MAX;
        uint32_t max_tx = 0, max_ty = 0;
        if (!m_dirty_tile_ids.empty()) {
            const uint32_t tiles_x = m_grid.get_num_tiles_x();
            if (tiles_x == 0) return false;
            for (uint32_t id : m_dirty_tile_ids) {
                const uint32_t tx = id % tiles_x;
                const uint32_t ty = id / tiles_x;
                min_tx = std::min(min_tx, tx);
                min_ty = std::min(min_ty, ty);
                max_tx = std::max(max_tx, tx);
                max_ty = std::max(max_ty, ty);
            }
        } else {
            for (const auto& dt : m_last_dirty_result.dirty_tiles) {
                min_tx = std::min(min_tx, dt.tx);
                min_ty = std::min(min_ty, dt.ty);
                max_tx = std::max(max_tx, dt.tx);
                max_ty = std::max(max_ty, dt.ty);
            }
        }
        out_x = min_tx * 16;
        out_y = min_ty * 16;
        out_w = std::min((max_tx + 1) * 16, m_config.width) - out_x;
        out_h = std::min((max_ty + 1) * 16, m_config.height) - out_y;
        return true;
    }

    const std::vector<tile::DirtyTileInfo>& get_last_dirty_tiles() const override {
        return m_last_dirty_result.dirty_tiles;
    }

    const FrameStats& get_last_frame_stats() const override {
        return m_last_stats;
    }

#if !defined(NDEBUG)
    const std::vector<tile::DirtyTileInfo>& get_last_scene_dirty_tiles() const override {
        return m_has_scene_split ? m_last_scene_dirty_result.dirty_tiles : m_last_dirty_result.dirty_tiles;
    }

    const FrameStats& get_last_scene_stats() const override {
        return m_has_scene_split ? m_last_scene_stats : m_last_stats;
    }
#endif

    hal::GraphicsDevice* get_device() const override {
        if (!m_config.force_cpu_fallback && !m_device) {
            m_device = hal::create_default_device(m_config.prefer_warp);
        }
        return m_device.get();
    }

    bool is_hardware_accelerated() const override {
        return m_gpu_active && compute_ready();
    }

private:
    static atlas::DynamicAtlas* provide_color_atlas(void* ctx) {
        auto* self = static_cast<KerneTileRendererImpl*>(ctx);
        if (!self) return nullptr;
        if (!self->m_color_atlas) {
            const uint32_t sz = std::clamp(self->m_config.color_atlas_size, 256u, 2048u);
            self->m_color_atlas = std::make_unique<atlas::DynamicAtlas>(sz, sz, atlas::AtlasFormat::RGBA8_UNORM);
        }
        return self->m_color_atlas.get();
    }

    static void snap_primitive_in_place(core::UiPrimitive& p) noexcept {
        constexpr uint16_t kSkipMask =
            static_cast<uint16_t>(core::PrimitiveFlags::IsGlyph) |
            static_cast<uint16_t>(core::PrimitiveFlags::IsIcon) |
            static_cast<uint16_t>(core::PrimitiveFlags::IsPointerReveal) |
            static_cast<uint16_t>(core::PrimitiveFlags::IsLineSegment);
        if ((p.flags & kSkipMask) != 0) return;

        const bool is_gradient = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::HasLinearGradient)) != 0;
        const bool is_rim = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::HasDirectionalRim)) != 0;
        const bool is_acrylic = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::HasAcrylicGrain)) != 0;
        const bool is_backdrop = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::IsBackdropFilter)) != 0;
        const bool is_inset = (p.flags & static_cast<uint16_t>(core::PrimitiveFlags::HasInsetShadow)) != 0;
        if (!is_gradient && !is_rim && !is_acrylic && !is_backdrop && !is_inset && p.shadow_blur > 0.0f) return;

        const float w_orig = p.max_x - p.min_x;
        const float h_orig = p.max_y - p.min_y;
        if (w_orig <= 0.0f || h_orig <= 0.0f) return;

        if (p.border_width <= 0.0f &&
            p.radius_top_left >= w_orig * 0.499f &&
            std::abs(w_orig - h_orig) < 0.01f) {
            return;
        }

        if (p.border_width > 0.0f) {
            p.border_width = std::max(1.0f, std::round(p.border_width));
        }

        auto snap_axis = [&](float& a, float& b) {
            const float ext = b - a;
            if (p.border_width <= 0.0f && ext < 2.0f) {
                const float w = std::max(1.0f, std::round(ext));
                const float mid = (a + b) * 0.5f;
                const int w_int = static_cast<int>(w);
                const float center = (w_int & 1) ? (std::floor(mid) + 0.5f) : std::round(mid);
                a = center - w * 0.5f;
                b = center + w * 0.5f;
            } else {
                a = std::round(a);
                b = std::round(b);
                const float min_ext = (p.border_width > 0.0f) ? std::max(1.0f, p.border_width) : 1.0f;
                if (b - a < min_ext) {
                    b = a + min_ext;
                }
            }
        };

        snap_axis(p.min_x, p.max_x);
        snap_axis(p.min_y, p.max_y);
    }

    RendererConfig m_config{};
    tile::TileGrid m_grid;
    tile::TileBinner m_binner{};
    tile::DirtyTracker m_dirty_tracker;
#if !defined(NDEBUG)
    tile::TileBinner m_scene_binner{};
    tile::DirtyTracker m_scene_dirty_tracker;
#endif
    fx::ClipStack m_clip_stack{};
    atlas::DynamicAtlas m_atlas;
    std::unique_ptr<atlas::DynamicAtlas> m_color_atlas{};
    bool m_color_atlas_rebuilt_this_frame{false};
    bool m_cleartype_enabled{false};
    struct CachedImageEntry {
        atlas::AtlasRegion region;
        uint32_t revision{0};
    };
    std::unordered_map<uint64_t, atlas::AtlasRegion> m_mask_cache{};
    std::unordered_map<uint64_t, CachedImageEntry> m_image_cache{};
    struct TextRunCacheEntry {
        std::string text;
        std::string font_family;
        uint32_t fs_bits{0};
        uint32_t sc_bits{0};
        uint32_t meta{0};
        float orig_px_x{0.0f};
        float orig_px_y{0.0f};
        float frac_x{0.0f};
        float frac_y{0.0f};
        std::vector<core::UiPrimitive> prims;
    };
    std::unordered_map<uint64_t, TextRunCacheEntry> m_text_run_cache{};
    std::vector<cpu::CpuTileRasterizer::DirectImageRef> m_direct_images{};
    std::vector<float> m_waveform_data{};

    std::unique_ptr<text::TextStreamer> m_text_streamer{};
    mutable std::unique_ptr<hal::GraphicsDevice> m_device;
    std::unique_ptr<compute::Backend> m_backend;
    void* m_compute_window{nullptr};
    void* m_compute_display{nullptr};
    enum class ExternalOverlayMode { None, D3D12, D3D11, D3D9 };

    std::vector<compute::Tile> m_compute_tiles;
    compute::ScrollBlitOp m_pending_gpu_scroll_blit{};
    std::vector<compute::ScrollBlitOp> m_pending_chart_scroll_blits{};
    std::vector<math::Rect> m_prev_reveal_boxes{};
    std::vector<uint8_t> m_d3d9_rgba_buffer;
    bool m_gpu_full_frame = true;
    bool m_has_pending_gpu_frame = false;
    ExternalOverlayMode m_external_mode = ExternalOverlayMode::None;
    bool m_gpu_active = false;
    bool m_mica_enabled = false;
    std::array<uint32_t, 16> m_mica_grid{};

    std::vector<core::UiPrimitive> m_primitives{};
    std::vector<uint32_t> m_dirty_tile_ids{};
    std::vector<uint8_t> m_backdrop_tile_marks{};
    struct RegionPrimMeta {
        uint32_t prim_idx{0};
        uint16_t ptx0{0}, pty0{0}, ptx1{0}, pty1{0};
        uint16_t htx0{0}, hty0{0}, htx1{0}, hty1{0};
        uint8_t hollow{0};
    };
    std::vector<core::TileHeader> m_region_headers{};
    std::vector<uint32_t> m_region_counts{};
    std::vector<uint32_t> m_region_write_pos{};
    std::vector<uint32_t> m_region_indices{};
    std::vector<uint32_t> m_region_dirty_ids{};
    std::vector<RegionPrimMeta> m_region_prim_meta{};
    uint32_t m_skip_x{0}, m_skip_y{0}, m_skip_w{0}, m_skip_h{0};
    tile::BinningResult m_last_binning{};
    tile::DirtyTrackingResult m_last_dirty_result{};
    std::vector<uint8_t> m_pending_dirty_mask;

    [[nodiscard]] std::vector<tile::DirtyTileInfo> collect_pending_dirty_tiles() const {
        std::vector<tile::DirtyTileInfo> out;
        const uint32_t total_t = m_grid.get_total_tiles();
        for (uint32_t t = 0; t < total_t && t < m_pending_dirty_mask.size(); ++t) {
            if (m_pending_dirty_mask[t]) {
                const auto c = m_grid.get_tile_coord(t);
                out.push_back(tile::DirtyTileInfo{c.x, c.y, t, 0u});
            }
        }
        return out;
    }
    void clear_pending_dirty_tiles() noexcept {
        std::fill(m_pending_dirty_mask.begin(), m_pending_dirty_mask.end(), uint8_t{0});
    }
#if !defined(NDEBUG)
    tile::DirtyTrackingResult m_last_scene_dirty_result{};
    size_t m_scene_prim_count{SIZE_MAX};
    bool m_has_scene_split{false};
#endif

    uint32_t m_frame_index{0};

    FrameStats m_last_stats{};
#if !defined(NDEBUG)
    FrameStats m_last_scene_stats{};
#endif
};

std::unique_ptr<KerneTileRenderer> KerneTileRenderer::create(const RendererConfig& config) {
    return std::make_unique<KerneTileRendererImpl>(config);
}

void KerneTileRenderer::prewarm_gpu_async(void* native_handle, bool prefer_warp) {
    compute::prewarm(native_handle, prefer_warp);
}

} // namespace kernetile
