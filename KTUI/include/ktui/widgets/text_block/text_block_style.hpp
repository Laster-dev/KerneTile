#pragma once

#include "text_block_data.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>

namespace ktui {

// TextBlock 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedTextBlockStyle {
    Color text_color{Color::white()};
    Color selection_bg{Color{0.0f, 0.47f, 0.84f, 0.35f}};
};

// TextBlock 主题样式解析器 (Style Layer)
class TextBlockStyleResolver {
public:
    [[nodiscard]] static ResolvedTextBlockStyle resolve(
        const Theme& theme, TextRole role,
        Color explicit_color, Color explicit_selection_bg) noexcept {
        ResolvedTextBlockStyle st;
        if (explicit_color.a >= 0.0f) {
            st.text_color = explicit_color;
        } else {
            switch (role) {
                case TextRole::Secondary:
                case TextRole::Subtitle:
                    st.text_color = theme.colors.text_secondary;
                    break;
                case TextRole::Muted:
                case TextRole::Caption:
                    st.text_color = theme.colors.text_muted;
                    break;
                case TextRole::Accent:
                    st.text_color = theme.colors.primary;
                    break;
                case TextRole::Primary:
                case TextRole::Title:
                default:
                    st.text_color = theme.colors.text_primary;
                    break;
            }
        }
        if (explicit_selection_bg.a >= 0.0f) {
            st.selection_bg = explicit_selection_bg;
        } else {
            Color c = theme.colors.primary;
            c.a = theme.is_dark ? 0.38f : 0.28f;
            st.selection_bg = c;
        }
        return st;
    }
};

} // namespace ktui
