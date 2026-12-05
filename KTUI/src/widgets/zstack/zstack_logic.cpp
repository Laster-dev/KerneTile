#include <ktui/widgets/zstack/zstack_logic.hpp>

namespace ktui {

InputMessageResult RenderPositioned::handle_input_message(const InputMessage& msg) {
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

InputMessageResult RenderZStack::handle_input_message(const InputMessage& msg) {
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

void RenderZStack::set_child_boxes(std::vector<std::shared_ptr<RenderBox>> boxes) {
    while (first_child()) {
        remove_child(first_child());
    }
    m_child_boxes = std::move(boxes);
    for (auto& child : m_child_boxes) {
        if (child) {
            append_child(child.get());
        }
    }
    mark_needs_layout();
}

void RenderZStack::perform_layout() {
    BoxConstraints effective = m_constraints;
    if (m_width >= 0.0f) {
        const float w = effective.constrain_width(m_width);
        effective.min_width = w;
        effective.max_width = w;
    }
    if (m_height >= 0.0f) {
        const float h = effective.constrain_height(m_height);
        effective.min_height = h;
        effective.max_height = h;
    }

    BoxConstraints inner = effective.deflate(m_padding);
    BoxConstraints child_constraints = inner.loosen();
    if (m_fit == StackFit::Expand) {
        child_constraints = BoxConstraints(
            inner.has_bounded_width() ? inner.max_width : 0.0f,
            inner.max_width,
            inner.has_bounded_height() ? inner.max_height : 0.0f,
            inner.max_height);
    }

    float max_w = 0.0f;
    float max_h = 0.0f;

    // Pass 1: 先测量非 Positioned 子项确定基础容器尺寸
    for (auto& child : m_child_boxes) {
        if (!child) continue;
        if (child->as_positioned() != nullptr) {
            continue;
        }
        child->layout(child_constraints, true);
        max_w = std::max(max_w, child->size().x);
        max_h = std::max(max_h, child->size().y);
    }

    // 仅在 Expand 模式下才按父容器有界尺寸撑满；
    // Loose 模式下非 Positioned 子项决定包裹尺寸，紧约束或显式宽/高已通过 effective.constrain 生效。
    if (m_fit == StackFit::Expand) {
        if (inner.has_bounded_width())  max_w = std::max(max_w, inner.max_width);
        if (inner.has_bounded_height()) max_h = std::max(max_h, inner.max_height);
    }

    Vec2 pad_sz{m_padding.horizontal(), m_padding.vertical()};
    m_size = effective.constrain(Vec2{max_w + pad_sz.x, max_h + pad_sz.y});
    Vec2 inner_size{
        std::max(0.0f, m_size.x - pad_sz.x),
        std::max(0.0f, m_size.y - pad_sz.y)
    };

    // Pass 2: 定位普通子项 & 按边角约束测量并定位 Positioned 子项
    for (auto& child : m_child_boxes) {
        if (!child) continue;
        if (auto* pos = child->as_positioned()) {
            BoxConstraints pc = BoxConstraints::loose(inner_size);
            if (pos->left().has_value() && pos->right().has_value()) {
                float w = std::max(0.0f, inner_size.x - *pos->left() - *pos->right());
                pc.min_width = w; pc.max_width = w;
            } else if (pos->fixed_width().has_value()) {
                float w = std::max(0.0f, *pos->fixed_width());
                pc.min_width = w; pc.max_width = w;
            }
            if (pos->top().has_value() && pos->bottom().has_value()) {
                float h = std::max(0.0f, inner_size.y - *pos->top() - *pos->bottom());
                pc.min_height = h; pc.max_height = h;
            } else if (pos->fixed_height().has_value()) {
                float h = std::max(0.0f, *pos->fixed_height());
                pc.min_height = h; pc.max_height = h;
            }
            pos->layout(pc, true);
            Vec2 fallback = m_alignment.compute_offset(inner_size, pos->size());
            float ox = fallback.x;
            float oy = fallback.y;
            if (pos->left().has_value())       ox = *pos->left();
            else if (pos->right().has_value()) ox = inner_size.x - *pos->right() - pos->size().x;
            if (pos->top().has_value())        oy = *pos->top();
            else if (pos->bottom().has_value()) oy = inner_size.y - *pos->bottom() - pos->size().y;
            pos->set_offset(Vec2{m_padding.left + ox, m_padding.top + oy});
        } else {
            Vec2 aligned = m_alignment.compute_offset(inner_size, child->size());
            child->set_offset(Vec2{m_padding.left + aligned.x, m_padding.top + aligned.y});
        }
    }
}

} // namespace ktui
