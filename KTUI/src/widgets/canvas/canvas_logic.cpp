#include <ktui/widgets/canvas/canvas_logic.hpp>

namespace ktui {

RenderCanvas::RenderCanvas() noexcept {
    setup_handlers();
}

InputMessageResult RenderCanvas::handle_input_message(const InputMessage& msg) {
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

void RenderCanvas::set_data(const CanvasData& data) {
    const bool size_changed = (m_data.width != data.width || m_data.height != data.height);
    m_data = data;
    cursor_shape = m_data.cursor;
    if (size_changed) {
        mark_needs_layout();
    } else {
        mark_needs_paint();
    }
}

void RenderCanvas::perform_layout() {
    float desired_w = (m_data.width >= 0.0f)
        ? m_data.width
        : (m_constraints.has_bounded_width() ? m_constraints.max_width : 480.0f);
    float desired_h = (m_data.height >= 0.0f)
        ? m_data.height
        : (m_constraints.has_bounded_height() ? m_constraints.max_height : 240.0f);
    set_size(m_constraints.constrain(Vec2{desired_w, desired_h}));
}

void RenderCanvas::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    const Rect r = bounds();
    if (r.is_empty()) return;

    const uint32_t pre_prims = ctx.recorded_primitive_count();
    const Color bg = CanvasStyle::resolve_background(m_data.background_color, theme);
    const Color bd = CanvasStyle::resolve_border(m_data.border_color, theme);

    if (bg.a > 0.001f) {
        ctx.draw_rect(r, bg, m_data.corner_radius, 0.0f);
    }
    if (m_data.on_paint) {
        if (m_data.clip_content) {
            ctx.push_clip(r, m_data.corner_radius);
        }
        m_data.on_paint(ctx, m_size);
        if (m_data.clip_content) {
            ctx.pop_clip();
        }
    }
    if (m_data.border_width > 0.0f && bd.a > 0.001f) {
        ctx.draw_rect(r, bd, m_data.corner_radius, m_data.border_width);
    }
    ctx.register_local_widget_repaint(this, r, pre_prims, ctx.recorded_primitive_count());
}

void RenderCanvas::setup_handlers() {
    // 交互式画布（绑定了按下或移动回调）立即抢占 GestureArena，防止在画布上涂鸦/拖拽时触发外层 ScrollView 滚动
    m_pan.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return ev.button == PointerButton::Primary &&
               static_cast<bool>(m_data.on_pointer_down || m_data.on_pointer_move);
    };
    m_pan.should_eager_accept_on_down = [this](const PointerEvent& ev) {
        return ev.button == PointerButton::Primary &&
               static_cast<bool>(m_data.on_pointer_down || m_data.on_pointer_move);
    };
    m_pan.on_start = [](const DragStartDetails&) {};
    add_recognizer(&m_pan);

    on_pointer_down = [this](PointerEvent& ev) {
        if (m_data.on_pointer_down) {
            if (ev.button == PointerButton::Primary) {
                m_dragging = true;
            }
            m_data.on_pointer_down(ev, m_size);
            if (ev.button == PointerButton::Primary) {
                ev.stop_propagation();
            }
            if (m_data.auto_repaint_on_input) mark_needs_paint();
        }
    };
    on_pointer_move = [this](PointerEvent& ev) {
        if ((m_dragging || !m_data.on_pointer_down) && m_data.on_pointer_move) {
            m_data.on_pointer_move(ev, m_size);
            ev.stop_propagation();
            if (m_data.auto_repaint_on_input) mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_dragging || !m_data.on_pointer_down) {
            m_dragging = false;
            if (m_data.on_pointer_up) {
                m_data.on_pointer_up(ev, m_size);
                ev.stop_propagation();
                if (m_data.auto_repaint_on_input) mark_needs_paint();
            }
        }
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        if (m_data.on_pointer_hover) {
            m_data.on_pointer_hover(ev, m_size);
            if (m_data.auto_repaint_on_input) mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_data.on_pointer_exit) {
            m_data.on_pointer_exit();
            if (m_data.auto_repaint_on_input) mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_dragging = false;
    };
}

} // namespace ktui
