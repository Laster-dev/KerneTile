#include <ktui/widgets/svg/svg_logic.hpp>

namespace ktui {

InputMessageResult RenderSvg::handle_input_message(const InputMessage& msg) {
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

void RenderSvg::paint(PaintContext& ctx) {
    if (!m_style) {
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, m_size, m_data, theme);
}

} // namespace ktui
