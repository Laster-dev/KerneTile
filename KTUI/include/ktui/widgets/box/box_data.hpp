#pragma once

#include "../widget.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <ktui/layout/flex_types.hpp>
#include <array>
#include <memory>
#include <optional>

namespace ktui {

// Box 装饰数据模型 (Data Layer)
struct BoxData {
    Color background_color{Color::transparent()};
    Color border_color{Color::transparent()};
    float border_width{0.0f};
    float corner_radius{0.0f};
    std::optional<std::array<float, 4>> corner_radii{std::nullopt};
    bool draw_bottom_border{true};
    bool clip_content{true};
    bool theme_card{false};
    bool directional_rim{false};
    Vec2 rim_light_dir{-0.18f, -0.98f};
    float rim_intensity{1.0f};
    float rim_inner_glow{0.35f};
    bool acrylic_grain{false};
    float grain_amount{0.028f};
    float grain_scale{1.0f};
    bool inset_shadow{false};
    float inset_blur{6.0f};
    float inset_spread{0.0f};
    Vec2 inset_offset{0.0f, 2.0f};
    Color inset_color{Color::transparent()};
    bool pointer_reveal{false};
    bool has_on_click{false};
};

// Box 交互状态模型 (Data Layer)
struct BoxInteractiveState {
    bool is_hovered{false};
    bool is_pressed{false};
    bool is_focused{false};
    bool is_disabled{false};
    PointF hover_pos{0.0f, 0.0f};
};
} // namespace ktui
