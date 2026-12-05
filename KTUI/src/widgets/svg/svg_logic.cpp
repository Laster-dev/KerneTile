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
    if (!m_preserve_color && draw_col.a <= 0.001f) return;

    Rect r = bounds();
    if (!m_xml.empty()) {
        if (m_preserve_color) {
            const float opacity = (m_tint.a >= 0.0f) ? std::clamp(m_tint.a, 0.0f, 1.0f) : 1.0f;
            SvgEngine::draw_svg_xml_color(ctx, m_xml, r, opacity);
        } else {
            SvgEngine::draw_svg_xml(ctx, m_xml, r, draw_col, m_rotation);
        }
    } else if (!m_path.empty()) {
        SvgEngine::draw_svg_path(ctx, m_path, m_viewbox, m_viewbox, r, draw_col, m_stroke_width, m_fill, m_rotation);
    } else if (!m_src.empty()) {
        if (m_preserve_color) {
            const float opacity = (m_tint.a >= 0.0f) ? std::clamp(m_tint.a, 0.0f, 1.0f) : 1.0f;
            SvgEngine::draw_svg_file_color(ctx, m_src, r, opacity);
        } else {
            SvgEngine::draw_svg_file(ctx, m_src, r, draw_col, m_rotation);
        }
    }
}

} // namespace ktui
