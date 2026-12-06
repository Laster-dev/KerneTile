#pragma once

#include "text_area_data.hpp"
#include <ktui/animation/spring_caret.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme.hpp>

#include <memory>
#include <string_view>
#include <vector>

namespace ktui {

// TextArea 解析后视觉样式快照 (Fluent 2 Resolved Visual Tokens)
struct ResolvedTextAreaStyle {
    Color background{Color::transparent()};
    Color surface{Color::transparent()};
    Color border{Color::transparent()};
    Color text_primary{Color::white()};
    Color text_secondary{Color::white()};
    Color accent{Color::transparent()};
    Color hover_overlay{Color::transparent()};
    Color active_overlay{Color::transparent()};
    Color focus_ring{Color::transparent()};
    float corner_radius{4.0f};
    float font_size{13.0f};
    EdgeInsets padding{EdgeInsets(4.0f, 8.0f)};
};

// TextArea 主题样式解析器 (Style Layer)
class TextAreaStyleResolver {
public:
    [[nodiscard]] static ResolvedTextAreaStyle resolve(const Theme& theme) noexcept;
};

// TextArea 渲染期只读状态快照 (由逻辑层传给样式层)
struct TextAreaPaintState {
    Rect box_rect{};
    float scroll_y{0.0f};
    bool has_selection{false};
    size_t sel_start{0};
    size_t sel_end{0};
    size_t caret{0};
    PointF caret_pos{};
    std::string_view ime_preedit;
    bool caret_visible{true};
    bool smooth_caret{true};
    float font_size{13.5f};
    float line_height{20.0f};
    const std::vector<TextAreaVisualLine>* lines{nullptr};
};

// =========================================================================
// TextArea 样式抽象接口 (TextArea Pluggable Style Interface)
// =========================================================================
class ITextAreaStyle {
public:
    virtual ~ITextAreaStyle() = default;

    [[nodiscard]] virtual std::unique_ptr<ITextAreaStyle> clone() const = 0;

    [[nodiscard]] virtual Vec2 measure(const TextAreaData& data,
                                       const BoxConstraints& constraints,
                                       const Theme& theme) const = 0;

    virtual void on_caret_activity() {}
    virtual void on_set_smooth_caret(bool /*enabled*/) {}

    virtual void paint(PaintContext& ctx,
                       Vec2 size,
                       const TextAreaData& data,
                       const TextAreaInteractiveState& state,
                       const TextAreaPaintState& ps,
                       const Theme& theme,
                       StyleHost& host) = 0;
};

// =========================================================================
// 默认 WinUI 3 / Fluent 2 TextArea 样式 (FluentTextAreaStyle)
// =========================================================================
class FluentTextAreaStyle : public ITextAreaStyle {
public:
    FluentTextAreaStyle() = default;
    ~FluentTextAreaStyle() override = default;

    [[nodiscard]] std::unique_ptr<ITextAreaStyle> clone() const override {
        return std::make_unique<FluentTextAreaStyle>();
    }

    [[nodiscard]] Vec2 measure(const TextAreaData& data,
                               const BoxConstraints& constraints,
                               const Theme& theme) const override;

    void on_caret_activity() override { m_spring_caret.notify_activity(); }
    void on_set_smooth_caret(bool enabled) override { m_spring_caret.set_enabled(enabled); }

    void paint(PaintContext& ctx,
               Vec2 size,
               const TextAreaData& data,
               const TextAreaInteractiveState& state,
               const TextAreaPaintState& ps,
               const Theme& theme,
               StyleHost& host) override;

private:
    float m_focus_anim{0.0f};
    SpringCaretSolver m_spring_caret;
};

} // namespace ktui
