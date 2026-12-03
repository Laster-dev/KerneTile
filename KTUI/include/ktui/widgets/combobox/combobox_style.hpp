#pragma once

#include "combobox_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>

namespace ktui {

// 下拉框解析后的视觉样式快照 (ComboBox Style Layer - WinUI 3 / Windows 11 Fluent 2 规范)
struct ResolvedComboBoxStyle {
    // 触发框 (Closed / Open Trigger Button)
    Color background;
    Color border;
    Color bottom_border;       // WinUI 3 ControlElevationBorder 底部微高光/阴影线
    Color text;
    Color placeholder_text;
    Color chevron;

    // 弹出面板 (Flyout Popup Surface)
    Color popup_bg;
    Color popup_border;
    Color popup_shadow;

    // 选项条目 (ComboBoxItem)
    Color item_hover_bg;
    Color item_selected_bg;
    Color item_pressed_bg;
    Color item_text;
    Color item_disabled_text;
    Color accent_pill;         // WinUI 3 标志性左侧 3px x 16px 强调色选中竖条
    Color scrollbar_thumb;

    float height{32.0f};
    float item_height{32.0f};
    float font_size{13.0f};
    float corner_radius{4.0f};       // WinUI 3 ControlCornerRadius = 4px
    float popup_corner_radius{8.0f}; // WinUI 3 OverlayCornerRadius = 8px
    float item_corner_radius{4.0f};
    float border_width{1.0f};
    float padding_x{11.0f};
    float popup_padding{4.0f};
};

class ComboBoxStyleResolver {
public:
    static ResolvedComboBoxStyle resolve(const ComboBoxData& data,
                                         const ComboBoxInteractiveState& state,
                                         const Theme& theme);
};

} // namespace ktui
