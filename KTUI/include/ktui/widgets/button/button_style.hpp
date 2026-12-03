#pragma once

#include "button_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <optional>

namespace ktui {

// 按钮完全解析后的视觉样式快照 (WinUI 3 / Fluent 2 Resolved Visual Tokens)
struct ResolvedButtonStyle {
    Color background{Color::transparent()};
    Color border{Color::transparent()};
    Color elevation_edge{Color::transparent()}; // WinUI 3 ControlElevationBorder 高光/暗部立体边
    bool elevation_on_top{false};               // Dark 模式高光在顶边，Light 模式暗边在底边
    Color text{Color::white()};
    Color focus_ring{Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f}};
    Color ripple{Color{1.0f, 1.0f, 1.0f, 0.14f}};

    float height{32.0f};
    float corner_radius{4.0f};      // WinUI 3 ControlCornerRadius = 4px
    float border_width{1.0f};       // WinUI 3 1px 精致轮廓描边
    float font_size{13.5f};
    float icon_gap{6.0f};
    EdgeInsets padding{EdgeInsets(5.0f, 12.0f)};
    float ripple_duration{0.55f};
};

// WinUI 3 / Fluent 2 按钮样式解析器 (Style Layer)
class ButtonStyleResolver {
public:
    static ResolvedButtonStyle resolve(const ButtonData& data,
                                       const ButtonInteractiveState& state,
                                       const Theme& theme,
                                       std::optional<Color> custom_bg = std::nullopt,
                                       std::optional<Color> custom_hover = std::nullopt,
                                       std::optional<Color> custom_active = std::nullopt,
                                       std::optional<Color> custom_text = std::nullopt,
                                       std::optional<Color> custom_border = std::nullopt,
                                       std::optional<float> custom_height = std::nullopt,
                                       std::optional<float> custom_radius = std::nullopt,
                                       std::optional<EdgeInsets> custom_padding = std::nullopt,
                                       std::optional<float> custom_font_size = std::nullopt);
};

} // namespace ktui
