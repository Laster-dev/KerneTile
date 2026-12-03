#include <ktui/widgets/layout_primitives/layout_primitives_logic.hpp>

namespace ktui {

InputMessageResult RenderFlexItem::handle_input_message(const InputMessage& msg) {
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

InputMessageResult RenderSpacer::handle_input_message(const InputMessage& msg) {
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

InputMessageResult RenderAlign::handle_input_message(const InputMessage& msg) {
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

void RenderAlign::perform_layout() {
    // 仅当未指定 factor 且约束在对应轴为紧约束 (min == max) 时才撑满；
    // 在 VStack/HStack 传入的松散有界约束 (min == 0, max == 视口高/宽) 下，
    // 必须按子项尺寸收缩，避免单个 Align 撑满整页把后续控件挤出视口。
    const bool tight_w = m_constraints.has_bounded_width() &&
                         (std::abs(m_constraints.max_width - m_constraints.min_width) < 0.01f);
    const bool tight_h = m_constraints.has_bounded_height() &&
                         (std::abs(m_constraints.max_height - m_constraints.min_height) < 0.01f);
    const bool shrink_w = (m_width_factor >= 0.0f) || !tight_w;
    const bool shrink_h = (m_height_factor >= 0.0f) || !tight_h;

    if (!m_child) {
        m_size = m_constraints.constrain(Vec2{
            shrink_w ? 0.0f : m_constraints.max_width,
            shrink_h ? 0.0f : m_constraints.max_height
        });
        return;
    }

    m_child->layout(m_constraints.loosen(), true);
    Vec2 csz = m_child->size();
    float w = shrink_w ? csz.x * (m_width_factor >= 0.0f ? m_width_factor : 1.0f) : m_constraints.max_width;
    float h = shrink_h ? csz.y * (m_height_factor >= 0.0f ? m_height_factor : 1.0f) : m_constraints.max_height;
    m_size = m_constraints.constrain(Vec2{w, h});
    m_child->set_offset(m_alignment.compute_offset(m_size, csz));
}

InputMessageResult RenderPadding::handle_input_message(const InputMessage& msg) {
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

void RenderPadding::perform_layout() {
    Vec2 pad{m_insets.horizontal(), m_insets.vertical()};
    if (!m_child) {
        m_size = m_constraints.constrain(pad);
        return;
    }
    m_child->layout(m_constraints.deflate(m_insets), true);
    m_child->set_offset(Vec2{m_insets.left, m_insets.top});
    m_size = m_constraints.constrain(m_child->size() + pad);
}

InputMessageResult RenderAspectRatio::handle_input_message(const InputMessage& msg) {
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

void RenderAspectRatio::perform_layout() {
    float w = 0.0f;
    float h = 0.0f;
    if (m_constraints.is_tight()) {
        w = m_constraints.max_width;
        h = m_constraints.max_height;
    } else if (m_constraints.has_bounded_width()) {
        w = m_constraints.max_width;
        h = w / m_ratio;
        if (m_constraints.has_bounded_height() && h > m_constraints.max_height) {
            h = m_constraints.max_height;
            w = h * m_ratio;
        }
    } else if (m_constraints.has_bounded_height()) {
        h = m_constraints.max_height;
        w = h * m_ratio;
    } else {
        w = std::max(m_constraints.min_width, 100.0f);
        h = w / m_ratio;
    }
    m_size = m_constraints.constrain(Vec2{w, h});
    if (m_child) {
        m_child->layout(BoxConstraints::tight(m_size), true);
        m_child->set_offset(Vec2{0.0f, 0.0f});
    }
}

InputMessageResult RenderDivider::handle_input_message(const InputMessage& msg) {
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

void RenderDivider::perform_layout() {
    if (m_vertical) {
        float h = (m_length >= 0.0f) ? m_length
            : (m_constraints.has_bounded_height() ? m_constraints.max_height : 20.0f);
        m_size = m_constraints.constrain(Vec2{m_thickness, h});
    } else {
        float w = (m_length >= 0.0f) ? m_length
            : (m_constraints.has_bounded_width() ? m_constraints.max_width : 120.0f);
        m_size = m_constraints.constrain(Vec2{w, m_thickness});
    }
}

void RenderDivider::paint(PaintContext& context) {
    const Theme& t = ThemeContext::current();
    Color c = m_color.value_or(t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.085f}
                                         : Color{0.0f, 0.0f, 0.0f, 0.085f});
    if (m_vertical) {
        float y0 = m_indent;
        float h = std::max(0.0f, m_size.y - m_indent - m_end_indent);
        if (h > 0.0f) context.draw_rect(Rect::from_xywh(0.0f, y0, m_thickness, h), c, 0.0f, 0.0f);
    } else {
        float x0 = m_indent;
        float w = std::max(0.0f, m_size.x - m_indent - m_end_indent);
        if (w > 0.0f) context.draw_rect(Rect::from_xywh(x0, 0.0f, w, m_thickness), c, 0.0f, 0.0f);
    }
}

InputMessageResult RenderVisibility::handle_input_message(const InputMessage& msg) {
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

} // namespace ktui
