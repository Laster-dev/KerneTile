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
    if (!m_style) {
        m_style = StyleRegistry::create<IInfoBadgeStyle, FluentInfoBadgeStyle>();
    }
    set_size(m_style->measure(m_data, m_constraints));
}

void RenderInfoBadge::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<IInfoBadgeStyle, FluentInfoBadgeStyle>();
    }
    m_style->paint(ctx, size(), m_data, ThemeContext::current());
}

} // namespace ktui
