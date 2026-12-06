#pragma once

#include "text_block_data.hpp"
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>
#include <vector>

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

// TextBlock 布局计算输出
struct TextBlockLayoutResult {
    Vec2 size{0.0f, 0.0f};
    float resolved_line_height{20.0f};
    std::vector<TextBlockVisualLine> lines;
};

// =========================================================================
// TextBlock 样式抽象接口 (TextBlock Pluggable Style Interface)
// =========================================================================
class ITextBlockStyle {
public:
    virtual ~ITextBlockStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<ITextBlockStyle> clone() const = 0;

    [[nodiscard]] virtual TextBlockLayoutResult layout(
        const TextBlockData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const = 0;

    [[nodiscard]] virtual float line_start_x(
        Vec2 size,
        const TextBlockData& data,
        float line_width) const noexcept = 0;

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const TextBlockData& data,
                       const TextBlockSelectionState& sel,
                       const std::vector<TextBlockVisualLine>& lines,
                       float resolved_line_height,
                       const Theme& theme) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 TextBlock 样式 (FluentTextBlockStyle)
// =========================================================================
class FluentTextBlockStyle : public ITextBlockStyle {
public:
    FluentTextBlockStyle() = default;
    ~FluentTextBlockStyle() override = default;

    [[nodiscard]] std::unique_ptr<ITextBlockStyle> clone() const override {
        return std::make_unique<FluentTextBlockStyle>();
    }

    [[nodiscard]] TextBlockLayoutResult layout(
        const TextBlockData& data,
        const BoxConstraints& constraints,
        const Theme& theme) const override;

    [[nodiscard]] float line_start_x(
        Vec2 size,
        const TextBlockData& data,
        float line_width) const noexcept override;

    void paint(PaintContext& ctx,
               Vec2 size,
               const TextBlockData& data,
               const TextBlockSelectionState& sel,
               const std::vector<TextBlockVisualLine>& lines,
               float resolved_line_height,
               const Theme& theme) override;
};

} // namespace ktui
