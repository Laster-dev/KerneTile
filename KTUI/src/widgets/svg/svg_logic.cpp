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
    const Color draw_col = (m_tint.a < 0.0f) ? ThemeContext::current().colors.text_primary : m_tint;
    if (draw_col.a <= 0.001f) return;

    Rect r = bounds();
    if (!m_xml.empty()) {
        SvgEngine::draw_svg_xml(ctx, m_xml, r, draw_col, m_rotation);
    } else if (!m_path.empty()) {
        SvgEngine::draw_svg_path(ctx, m_path, m_viewbox, m_viewbox, r, draw_col, m_stroke_width, m_fill, m_rotation);
    } else if (!m_src.empty()) {
        SvgEngine::draw_svg_file(ctx, m_src, r, draw_col, m_rotation);
    }
}

} // namespace ktui
