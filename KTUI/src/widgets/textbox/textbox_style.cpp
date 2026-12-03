#include <ktui/widgets/textbox/textbox_style.hpp>

namespace ktui {

ResolvedTextBoxStyle TextBoxStyleResolver::resolve(const TextBoxData& data,
                                        const TextBoxInteractiveState& state,
                                        const Theme& theme,
                                        std::optional<Color> custom_bg,
                                        std::optional<Color> custom_border,
                                        std::optional<Color> custom_focused_border,
                                        std::optional<Color> custom_text,
                                        std::optional<Color> custom_placeholder,
                                        std::optional<float> custom_height,
                                        std::optional<float> custom_radius,
                                        std::optional<EdgeInsets> custom_padding,
                                        std::optional<float> custom_font_size) {
    ResolvedTextBoxStyle style;

    style.height = 28.0f;
    style.corner_radius = 5.0f;
    style.border_width = 0.0f;
    style.underline_height = 1.0f;
    style.focus_line_height = 2.0f;
    style.padding = EdgeInsets(4.0f, 8.0f);
    style.font_size = data.font_size > 0.0f ? data.font_size : 13.0f;
    style.caret_width = 1.5f;
    style.caret_blink_ms = 530;

    Color idle_bg, hover_bg, focus_bg, disabled_bg;
    Color idle_text, disabled_text;

    if (theme.is_dark) {
        // 暗色模式 (半透明通透底色)
        idle_bg         = Color{1.0f, 1.0f, 1.0f, 0.05f};
        hover_bg        = Color{1.0f, 1.0f, 1.0f, 0.08f};
        focus_bg        = Color{1.0f, 1.0f, 1.0f, 0.11f};
        disabled_bg     = Color{1.0f, 1.0f, 1.0f, 0.025f};

        style.border           = Color::transparent();                // 无边框
        style.underline        = Color{1.0f, 1.0f, 1.0f, 0.12f};     // 底部 1px 静止底线
        style.focus_indicator  = Color{0.0f, 0.525f, 0.941f, 1.0f};  // 底部 2px 活动高亮线 (#0086F0)

        idle_text       = Color{0.95f, 0.95f, 0.98f, 1.0f};
        disabled_text   = Color{0.50f, 0.50f, 0.53f, 0.60f};
        style.placeholder = Color{0.50f, 0.50f, 0.55f, 1.0f};

        style.caret            = Color{0.0f, 0.525f, 0.941f, 1.0f};
        style.selection        = Color{0.0f, 120.0f / 255.0f, 212.0f / 255.0f, 1.0f}; // WinUI 3 Dark #0078D4
        style.selection_text   = Color{1.0f, 1.0f, 1.0f, 1.0f};
    } else {
        // 浅色模式 (半透明通透底色)
        idle_bg         = Color{0.0f, 0.0f, 0.0f, 0.04f};
        hover_bg        = Color{0.0f, 0.0f, 0.0f, 0.065f};
        focus_bg        = Color{0.0f, 0.0f, 0.0f, 0.085f};
        disabled_bg     = Color{0.0f, 0.0f, 0.0f, 0.02f};

        style.border           = Color::transparent();                // 默认绝无四周描边
        style.underline        = Color{0.0f, 0.0f, 0.0f, 0.10f};     // CUI Light InputBorder (10% 黑色半透底线)
        style.focus_indicator  = Color{0.0f, 0.47f, 0.84f, 1.0f};

        idle_text       = Color{0.12f, 0.12f, 0.15f, 1.0f};
        disabled_text   = Color{0.65f, 0.65f, 0.70f, 0.65f};
        style.placeholder = Color{0.52f, 0.52f, 0.56f, 1.0f};

        style.caret            = Color{0.0f, 0.47f, 0.84f, 1.0f};
        style.selection        = Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};  // WinUI 3 Light #005FB8
        style.selection_text   = Color{1.0f, 1.0f, 1.0f, 1.0f};
    }

    // 覆盖自定义显式参数 (若外部显式传入边框，才启用四周描边)
    if (custom_bg) {
        idle_bg  = *custom_bg;
        hover_bg = *custom_bg;
        focus_bg = *custom_bg;
        hover_bg.a = std::min(1.0f, hover_bg.a + 0.06f);
        focus_bg.a = std::min(1.0f, focus_bg.a + 0.12f);
    }
    if (custom_border) {
        style.border = *custom_border;
        style.border_width = 1.0f;
    }
    if (custom_focused_border) {
        style.focus_indicator = *custom_focused_border;
        style.caret = *custom_focused_border;
    }
    if (custom_text) idle_text = *custom_text;
    if (custom_placeholder) style.placeholder = *custom_placeholder;
    if (custom_height) style.height = *custom_height;
    if (custom_radius) style.corner_radius = *custom_radius;
    if (custom_padding) style.padding = *custom_padding;
    if (custom_font_size) style.font_size = *custom_font_size;

    // 根据状态选取最终颜色
    if (state.is_disabled) {
        style.background = disabled_bg;
        style.text = disabled_text;
        style.underline = Color::transparent();
    } else if (state.is_focused) {
        style.background = focus_bg;
        style.text = idle_text;
        // 聚焦时依然没有四周蓝框！聚焦指示 100% 由底部 Fluent 动态展开线承担
    } else if (state.is_hovered) {
        style.background = hover_bg;
        style.text = idle_text;
        if (theme.is_dark) {
            style.underline = Color{1.0f, 1.0f, 1.0f, 0.14f}; // 悬停底线微弱增强
        } else {
            style.underline = Color{0.0f, 0.0f, 0.0f, 0.16f};
        }
    } else {
        style.background = idle_bg;
        style.text = idle_text;
    }

    return style;
}

} // namespace ktui
