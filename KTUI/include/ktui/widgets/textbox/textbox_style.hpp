#pragma once

// From Uiverse.io by WhiteNervosa - https://uiverse.io/WhiteNervosa/bad-mole-33
// MIT License, Copyright (c) WhiteNervosa (WhiteNervosa)

#include "textbox_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <optional>

namespace ktui {

// 文本框完全解析后的视觉样式快照 (Resolved Visual Tokens)
// 保留当前 KTUI 主题配色与背景色，样式与动效适配自 Uiverse.io (WhiteNervosa/bad-mole-33)：
// 顶部 5px / 底部 0px 圆角、柔和底投影、全宽 1px 底线变色、2px 中心展开聚焦条、占位符渐隐
struct ResolvedTextBoxStyle {
    Color background{Color{0.14f, 0.14f, 0.16f, 1.0f}};
    Color border{Color::transparent()};                // 四周描边默认完全透明 (无左/右/顶边框)
    Color underline{Color{1.0f, 1.0f, 1.0f, 0.08f}};   // 底部 1px 静止底线 (:before)
    Color text{Color{0.95f, 0.95f, 0.98f, 1.0f}};
    Color placeholder{Color{0.50f, 0.50f, 0.55f, 1.0f}};
    Color caret{Color{0.0f, 0.525f, 0.941f, 1.0f}};
    Color selection{Color{0.0f, 120.0f / 255.0f, 212.0f / 255.0f, 1.0f}};
    Color selection_text{Color{1.0f, 1.0f, 1.0f, 1.0f}};
    Color focus_indicator{Color{0.0f, 0.525f, 0.941f, 1.0f}}; // 底部 2px 扩展高光线 (:after)

    float height{28.0f};            // 恢复原基准高度 28px
    float corner_radius{5.0f};      // 顶部圆角 5px (5px 5px 0px 0px)
    float border_width{0.0f};       // 默认无左/右/顶描边
    float underline_height{1.0f};   // 底部静止底线厚度 1px (:before)
    float focus_line_height{2.0f};  // 底部活动高亮线厚度 2px (:after)
    EdgeInsets padding{EdgeInsets(4.0f, 8.0f)};
    float font_size{13.0f};         // 恢复原基准字号 13px
    float caret_width{1.5f};        // 1.5px 精致光标
    uint32_t caret_blink_ms{530};   // 530ms 工业标准光标闪烁周期
};

// 文本框样式解析器 (TextBox Style Layer)
class TextBoxStyleResolver {
public:
    static ResolvedTextBoxStyle resolve(const TextBoxData& data,
                                        const TextBoxInteractiveState& state,
                                        const Theme& theme,
                                        std::optional<Color> custom_bg = std::nullopt,
                                        std::optional<Color> custom_border = std::nullopt,
                                        std::optional<Color> custom_focused_border = std::nullopt,
                                        std::optional<Color> custom_text = std::nullopt,
                                        std::optional<Color> custom_placeholder = std::nullopt,
                                        std::optional<float> custom_height = std::nullopt,
                                        std::optional<float> custom_radius = std::nullopt,
                                        std::optional<EdgeInsets> custom_padding = std::nullopt,
                                        std::optional<float> custom_font_size = std::nullopt);
};

} // namespace ktui
