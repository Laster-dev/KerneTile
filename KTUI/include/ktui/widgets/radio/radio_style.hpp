#pragma once

// RadioCard inspired by Uiverse.io (mahiatlinux/neat-donkey-46, MIT License)
// RadioButton follows WinUI 3 (Windows 11 Fluent 2) official specification

#include "radio_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>

namespace ktui {

// ==================== 1. 经典 WinUI 3 单选按钮样式 (RadioButton) ====================
struct ResolvedWinUIRadioStyle {
    Color outer_fill;         // 外圆填充 (未选中微透 / 选中 WinUI 强调色)
    Color outer_border;       // 未选中 1px 外圆描边 (ControlStrongStrokeColorDefault)
    Color inner_dot;          // 选中时中心圆点 (Dark: #000000 / Light: #FFFFFF)
    Color text;               // 标签文本色 (自动适配深浅色主题)

    float outer_diameter{20.0f}; // WinUI 3 RadioButton 固定 20px
    float inner_radius{5.0f};    // 静止 10px(5r) -> 悬停 12px(6r) -> 按下 8px(4r)
    float border_width{1.0f};
    float font_size{13.0f};
    float gap{8.0f};
    float row_height{28.0f};
};

class WinUIRadioStyleResolver {
public:
    static ResolvedWinUIRadioStyle resolve(const RadioButtonData& data,
                                           const RadioButtonInteractiveState& state,
                                           const Theme& theme,
                                           float hover_progress = 0.0f,
                                           float press_progress = 0.0f);
};

// ==================== 2. 单选卡片样式 (RadioCard) ====================
struct ResolvedRadioStyle {
    Color background{Color{1.0f, 1.0f, 1.0f, 0.045f}};
    Color border_idle{Color{1.0f, 1.0f, 1.0f, 0.14f}};
    Color accent{Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}};
    Color dot_bg{Color{0.14f, 0.15f, 0.18f, 1.0f}};
    Color icon_idle{Color{0.78f, 0.80f, 0.84f, 1.0f}};
    Color label_idle{Color{0.72f, 0.75f, 0.80f, 1.0f}};

    float tile_width{84.0f};
    float tile_height{68.0f};
    float corner_radius{8.0f};
    float border_width{1.5f};
    float dot_diameter{10.0f};
    float dot_margin{6.0f};
    float font_size{13.0f};
};

class RadioStyleResolver {
public:
    static ResolvedRadioStyle resolve(const RadioButtonData& data,
                                      const RadioButtonInteractiveState& state,
                                      const Theme& theme);
};

} // namespace ktui
