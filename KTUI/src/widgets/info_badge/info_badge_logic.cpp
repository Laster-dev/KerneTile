#include <ktui/widgets/info_badge/info_badge_logic.hpp>

namespace ktui {

InputMessageResult RenderInfoBadge::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderInfoBadge::perform_layout() {
    if (m_value < 0 && m_svg_path.empty()) {
        set_size(m_constraints.constrain(Vec2{10.0f, 10.0f}));
        return;
    }
    if (!m_svg_path.empty() && m_value < 0) {
        set_size(m_constraints.constrain(Vec2{18.0f, 18.0f}));
        return;
    }
    std::string txt = formatted_text();
    float tw = TextMeasure::measure_width(txt, 11.0f);
    float w = std::max(18.0f, std::ceil(tw + 10.0f));
    set_size(m_constraints.constrain(Vec2{w, 18.0f}));
}

void RenderInfoBadge::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    Color bg = resolve_bg(theme);
    Color fg = (m_severity == InfoBadgeSeverity::Caution)
        ? Color{0.08f, 0.08f, 0.08f, 1.0f}
        : Color{1.0f, 1.0f, 1.0f, 1.0f};

    const float w = size().x;
    const float h = size().y;
    float radius = std::min(w, h) * 0.5f;
    ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, w, h), bg, radius, 0.0f);

    if (m_value >= 0) {
        std::string txt = formatted_text();
        Vec2 ts = TextMeasure::measure(txt, 11.0f);
        ctx.draw_text(txt,
                      PointF{std::round((w - ts.x) * 0.5f), std::round((h - ts.y) * 0.5f)},
                      11.0f, fg);
    } else if (!m_svg_path.empty()) {
        float isz = 10.0f;
        Rect ir = Rect::from_xywh(std::round((w - isz) * 0.5f), std::round((h - isz) * 0.5f), isz, isz);
        SvgEngine::draw_svg_path(ctx, m_svg_path, 24.0f, 24.0f, ir, fg);
    }
}

Color RenderInfoBadge::resolve_bg(const Theme& theme) const noexcept {
    switch (m_severity) {
        case InfoBadgeSeverity::Attention:     return theme.colors.primary;
        case InfoBadgeSeverity::Informational: return theme.colors.info;
        case InfoBadgeSeverity::Success:       return theme.colors.success;
        case InfoBadgeSeverity::Caution:       return theme.colors.warning;
        case InfoBadgeSeverity::Critical:      return theme.colors.error;
    }
    return theme.colors.primary;
}

} // namespace ktui
