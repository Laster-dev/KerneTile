#include <ktui/widgets/text/text_logic.hpp>

namespace ktui {

InputMessageResult RenderText::handle_input_message(const InputMessage& msg) {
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

void RenderText::perform_layout() {
    if (!m_style) {
        m_size = m_constraints.constrain(Vec2{0.0f, 0.0f});
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_size = m_style->layout(m_data, m_constraints, theme);
}

void RenderText::paint(PaintContext& context) {
    if (!m_style) {
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_style->paint(context, m_size, m_data, theme);
}

} // namespace ktui
