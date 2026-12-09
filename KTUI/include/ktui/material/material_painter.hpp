#pragma once

#include "surface_material.hpp"
#include <ktui/presentation/mica_backdrop.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <kernetile/math/color_space.hpp>
#include <algorithm>
#include <array>
#include <cstdint>

namespace ktui {

// 统一材质渲染管线 (MaterialPainter)
// 职责：
// 1. 将 SurfaceMaterial 描述统一转化为“阴影 -> 背景模糊/填充 -> 描边 -> 高光边”的渲染图元序列；
// 2. 统一调度窗口级 MicaBackdropEngine 采样与主题色场混合。
class MaterialPainter {
public:
    static void paint_surface(PaintContext& ctx, Rect rect, const SurfaceMaterial& mat) {
        if (rect.is_empty()) return;

        const float r_tl = mat.corner_radii[0];
        const float r_tr = mat.corner_radii[1];
        const float r_br = mat.corner_radii[2];
        const float r_bl = mat.corner_radii[3];
        const float max_r = mat.max_radius();
        const bool per_corner = mat.has_per_corner_radius();

        // 1. 立体投影 (Elevation Shadow)
        if (mat.shadow_elevation > 0.0f && mat.shadow_alpha > 0.001f) {
            ctx.draw_elevation_shadow(rect, max_r, mat.is_dark, mat.shadow_elevation, mat.shadow_alpha);
        }

        // 2. 主表面填充 / 背景模糊 / 亚克力 / 玻璃态
        if (mat.kind == SurfaceKind::GlassPanel) {
            ctx.draw_glass_panel(rect,
                                 mat.fill,
                                 max_r,
                                 mat.is_dark,
                                 Vec2{-0.18f, -0.98f},
                                 mat.glass_rim_intensity,
                                 0.35f,
                                 mat.border_width > 0.0f ? mat.border_width : 1.0f);
        } else if (mat.backdrop_blur_radius > 0.0f && !ctx.os_popup_surface() && mat.fill.a > 0.001f) {
            ctx.draw_backdrop_blur(rect, mat.fill, max_r, mat.backdrop_blur_radius);
        } else if (mat.acrylic_grain > 0.0f && mat.fill.a > 0.001f) {
            ctx.draw_acrylic_panel(rect, mat.fill, max_r, mat.acrylic_grain);
        } else if (mat.fill.a > 0.001f) {
            if (per_corner) {
                ctx.draw_rounded_rect(rect, mat.fill, r_tl, r_tr, r_br, r_bl);
            } else {
                ctx.draw_rect(rect, mat.fill, max_r, 0.0f);
            }
        }

        // 3. 轮廓描边
        if (mat.border_width > 0.0f && mat.border.a > 0.001f) {
            if (per_corner) {
                ctx.draw_rounded_rect(rect, mat.border, r_tl, r_tr, r_br, r_bl,
                                      0.0f, Vec2{0.0f, 0.0f}, mat.border_width);
            } else {
                ctx.draw_rect(rect, mat.border, max_r, mat.border_width);
            }
        }

        // 4. Fluent 2 立体高光/底边 (ControlElevationBorder)
        if (mat.elevation_edge.a > 0.001f) {
            const float ey = mat.elevation_on_top ? rect.min_y : (rect.max_y - 1.0f);
            const float inset_l = (r_tl > 0.0f || r_bl > 0.0f) ? 3.0f : 0.0f;
            const float inset_r = (r_tr > 0.0f || r_br > 0.0f) ? 3.0f : 0.0f;
            const float ew = std::max(0.0f, rect.width() - inset_l - inset_r);
            if (ew > 1.0f) {
                ctx.draw_rect(Rect::from_xywh(rect.min_x + inset_l, ey, ew, 1.0f),
                              mat.elevation_edge, 0.0f, 0.0f);
            }
        }
    }

    // 采样窗口级云母色场（统一收口 MicaBackdropEngine 调用）
    [[nodiscard]] static bool sample_window_backdrop(WindowBackdrop backdrop,
                                                     bool is_dark,
                                                     float active_factor,
                                                     Rect monitor_uv_rect,
                                                     bool transparent_background,
                                                     std::array<uint32_t, 16>& out_grid) {
        if (transparent_background) return false;
        return MicaBackdropEngine::build_mica_grid(
            backdrop, is_dark, active_factor, monitor_uv_rect, out_grid);
    }

    // 对两个 4x4 云母色场进行 OKLab 感知均匀色彩混合（用于主题 Crossfade 转场）
    [[nodiscard]] static bool blend_window_backdrop(WindowBackdrop backdrop,
                                                    bool old_dark,
                                                    bool new_dark,
                                                    Color old_fallback,
                                                    Color new_fallback,
                                                    float active_factor,
                                                    Rect monitor_uv_rect,
                                                    float t,
                                                    bool transparent_background,
                                                    std::array<uint32_t, 16>& out_grid) {
        if (transparent_background) return false;
        std::array<uint32_t, 16> old_grid{};
        std::array<uint32_t, 16> new_grid{};
        const bool old_mica = MicaBackdropEngine::build_mica_grid(
            backdrop, old_dark, active_factor, monitor_uv_rect, old_grid);
        const bool new_mica = MicaBackdropEngine::build_mica_grid(
            backdrop, new_dark, active_factor, monitor_uv_rect, new_grid);
        if (!old_mica && !new_mica) return false;

        auto unpack = [](uint32_t p) noexcept -> Color {
            return Color{
                static_cast<float>(p & 0xFFu) / 255.0f,
                static_cast<float>((p >> 8) & 0xFFu) / 255.0f,
                static_cast<float>((p >> 16) & 0xFFu) / 255.0f,
                static_cast<float>((p >> 24) & 0xFFu) / 255.0f
            };
        };
        auto pack = [](Color c) noexcept -> uint32_t {
            auto ch = [](float v) noexcept -> uint32_t {
                return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
            };
            return ch(c.r) | (ch(c.g) << 8) | (ch(c.b) << 16) | (ch(c.a) << 24);
        };

        for (size_t i = 0; i < 16; ++i) {
            Color c0 = old_mica ? unpack(old_grid[i]) : old_fallback;
            Color c1 = new_mica ? unpack(new_grid[i]) : new_fallback;
            out_grid[i] = pack(kernetile::math::lerp_oklab(c0, c1, t));
        }
        return true;
    }
};

} // namespace ktui
