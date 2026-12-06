#include <ktui/widgets/progress_ring/progress_ring_logic.hpp>

namespace ktui {

InputMessageResult RenderProgressRing::handle_input_message(const InputMessage& msg) {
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

void RenderProgressRing::set_value(float val, bool animate) {
    float clamped = std::clamp(val, 0.0f, 1.0f);
    if (std::abs(m_data.value - clamped) > 0.0001f) {
        m_data.value = clamped;
        if (m_style) {
            m_style->on_value_changed(clamped, animate, *this);
        }
        mark_needs_paint();
    }
}

void RenderProgressRing::paint(PaintContext& ctx) {
    if (ctx.is_invisible() || !m_style) {
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, size(), m_data, m_state, theme, *this);
}

} // namespace ktui
