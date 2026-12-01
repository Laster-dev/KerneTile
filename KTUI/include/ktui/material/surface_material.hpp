#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ktui {

// 表面材质类型 (Surface Material Kind)
enum class SurfaceKind : uint8_t {
    Solid = 0,         // 纯色/半透明矢量表面
    ElevatedCard = 1,  // 带立体阴影与高光边缘的卡片表面
    AcrylicFlyout = 2, // 实时背景模糊亚克力浮层
    GlassPanel = 3,    // 带方向性高光内描边的玻璃态表面
    InputField = 4     // Fluent 2 输入框表面（含底部强调边）
};

// 统一表面材质描述结构体 (Header-only POD 聚合体，支持任意控件注入)
struct SurfaceMaterial {
    SurfaceKind kind{SurfaceKind::Solid};

    Color fill{0.0f, 0.0f, 0.0f, 0.0f};
    Color border{0.0f, 0.0f, 0.0f, 0.0f};
    float border_width{0.0f};
    std::array<float, 4> corner_radii{0.0f, 0.0f, 0.0f, 0.0f}; // TL, TR, BR, BL

    // Elevation & Fluent Highlight
    float shadow_elevation{0.0f};
    float shadow_alpha{1.0f};
    Color elevation_edge{0.0f, 0.0f, 0.0f, 0.0f};
    bool elevation_on_top{true};

    // Backdrop Blur / Acrylic / Glass
    float backdrop_blur_radius{0.0f};
    float acrylic_grain{0.0f};
    float glass_rim_intensity{1.0f};
    bool is_dark{true};

    constexpr void set_uniform_radius(float r) noexcept {
        corner_radii = {r, r, r, r};
    }

    [[nodiscard]] constexpr float max_radius() const noexcept {
        return std::max({corner_radii[0], corner_radii[1], corner_radii[2], corner_radii[3]});
    }

    [[nodiscard]] bool has_per_corner_radius() const noexcept {
        return std::abs(corner_radii[0] - corner_radii[1]) > 0.01f ||
               std::abs(corner_radii[1] - corner_radii[2]) > 0.01f ||
               std::abs(corner_radii[2] - corner_radii[3]) > 0.01f;
    }

    [[nodiscard]] static constexpr SurfaceMaterial solid(Color fill_color,
                                                         float radius = 0.0f,
                                                         Color border_color = Color{0.0f, 0.0f, 0.0f, 0.0f},
                                                         float border_w = 0.0f) noexcept {
        SurfaceMaterial m;
        m.kind = SurfaceKind::Solid;
        m.fill = fill_color;
        m.border = border_color;
        m.border_width = border_w;
        m.corner_radii = {radius, radius, radius, radius};
        return m;
    }

    [[nodiscard]] static SurfaceMaterial from_flyout(const Theme& theme,
                                                     float alpha = 1.0f,
                                                     float radius = 8.0f) noexcept {
        SurfaceMaterial m;
        m.kind = SurfaceKind::AcrylicFlyout;
        m.fill = theme.colors.flyout_surface;
        m.fill.a *= alpha;
        m.border = theme.colors.flyout_stroke;
        m.border.a *= alpha;
        m.border_width = 1.0f;
        m.corner_radii = {radius, radius, radius, radius};
        m.shadow_elevation = 32.0f;
        m.shadow_alpha = alpha;
        m.backdrop_blur_radius = 44.0f;
        m.is_dark = theme.is_dark;
        return m;
    }

    [[nodiscard]] static SurfaceMaterial from_card(const Theme& theme,
                                                   float radius = 8.0f,
                                                   float elevation = 0.0f) noexcept {
        SurfaceMaterial m;
        m.kind = SurfaceKind::ElevatedCard;
        m.fill = theme.colors.card_surface;
        m.border = theme.colors.card_stroke;
        m.border_width = 1.0f;
        m.corner_radii = {radius, radius, radius, radius};
        m.shadow_elevation = elevation;
        m.is_dark = theme.is_dark;
        return m;
    }

    [[nodiscard]] static SurfaceMaterial from_input(const Theme& theme,
                                                    bool disabled,
                                                    bool hovered,
                                                    bool focused,
                                                    float radius = 4.0f) noexcept {
        SurfaceMaterial m;
        m.kind = SurfaceKind::InputField;
        m.fill = disabled ? theme.colors.control_fill_disabled
               : (focused ? theme.colors.control_fill_input_active
                          : (hovered ? theme.colors.control_fill_secondary
                                     : theme.colors.control_fill_default));
        m.border = theme.colors.control_stroke_default;
        m.border_width = 1.0f;
        m.corner_radii = {radius, radius, radius, radius};
        m.elevation_edge = theme.colors.control_stroke_bottom;
        m.elevation_on_top = false;
        m.is_dark = theme.is_dark;
        return m;
    }

    [[nodiscard]] static SurfaceMaterial from_glass(const Theme& theme,
                                                    Color fill_color,
                                                    float radius = 8.0f,
                                                    float rim_intensity = 1.0f) noexcept {
        SurfaceMaterial m;
        m.kind = SurfaceKind::GlassPanel;
        m.fill = fill_color;
        m.corner_radii = {radius, radius, radius, radius};
        m.glass_rim_intensity = rim_intensity;
        m.border_width = 1.0f;
        m.is_dark = theme.is_dark;
        return m;
    }
};

} // namespace ktui
