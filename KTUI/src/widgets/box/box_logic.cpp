#include <ktui/widgets/box/box_logic.hpp>

namespace ktui {

IBoxStyle& RenderDecoratedBox::active_style() const {
    if (!m_style) {
        m_style = StyleRegistry::create<IBoxStyle, FluentBoxStyle>();
        m_style->set_tactile_press(m_tactile_enabled, m_tactile_press_scale, m_tactile_tilt_shift);
    }
    return *m_style;
}

InputMessageResult RenderDecoratedBox::handle_input_message(const InputMessage& msg) {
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

void RenderDecoratedBox::set_properties(float w, float h, Color bg, Color border, float border_w, float radius, EdgeInsets pad, bool clip) {
    bool needs_relayout = (m_width != w || m_height != h || !(m_padding == pad));
    bool needs_repainting = (m_data.background_color != bg || m_data.border_color != border ||
                             m_data.border_width != border_w || m_data.corner_radius != radius ||
                             m_data.clip_content != clip);

    m_width = w;
    m_height = h;
    m_data.background_color = bg;
    m_data.border_color = border;
    m_data.border_width = border_w;
    m_data.corner_radius = radius;
    m_padding = pad;
    m_data.clip_content = clip;

    if (needs_relayout) {
        mark_needs_layout();
    } else if (needs_repainting) {
        mark_needs_paint();
    }
}

void RenderDecoratedBox::set_layout_bounds(float min_w, float max_w, float min_h, float max_h,
                           std::optional<Alignment> alignment) {
    bool changed = (m_min_width != min_w || m_max_width != max_w ||
                    m_min_height != min_h || m_max_height != max_h ||
                    m_alignment != alignment);
    m_min_width = min_w;
    m_max_width = max_w;
    m_min_height = min_h;
    m_max_height = max_h;
    m_alignment = alignment;
    if (changed) mark_needs_layout();
}

void RenderDecoratedBox::set_child_box(std::shared_ptr<RenderBox> child) {
    if (m_child_box == child) return;
    if (m_child_box) {
        remove_child(m_child_box.get());
    }
    m_child_box = child;
    if (m_child_box) {
        append_child(m_child_box.get());
    }
    mark_needs_layout();
}

void RenderDecoratedBox::perform_layout() {
    BoxConstraints effective = m_constraints;
    if (m_min_width >= 0.0f) {
        effective.min_width = std::clamp(m_min_width, effective.min_width, effective.max_width);
    }
    if (m_max_width >= 0.0f) {
        effective.max_width = std::max(effective.min_width, std::min(effective.max_width, m_max_width));
    }
    if (m_min_height >= 0.0f) {
        effective.min_height = std::clamp(m_min_height, effective.min_height, effective.max_height);
    }
    if (m_max_height >= 0.0f) {
        effective.max_height = std::max(effective.min_height, std::min(effective.max_height, m_max_height));
    }

    Vec2 pad_size{m_padding.horizontal(), m_padding.vertical()};
    Vec2 child_size{0.0f, 0.0f};

    if (m_child_box) {
        BoxConstraints child_constraints = effective.deflate(m_padding);
        if (m_alignment.has_value()) {
            child_constraints = child_constraints.loosen();
        }
        if (m_width >= 0.0f) {
            float inner_w = std::max(0.0f, effective.constrain_width(m_width) - pad_size.x);
            child_constraints.min_width = std::min(child_constraints.min_width, inner_w);
            child_constraints.max_width = inner_w;
        }
        if (m_height >= 0.0f) {
            float inner_h = std::max(0.0f, effective.constrain_height(m_height) - pad_size.y);
            child_constraints.min_height = std::min(child_constraints.min_height, inner_h);
            child_constraints.max_height = inner_h;
        }
        m_child_box->layout(child_constraints, true);
        child_size = m_child_box->size();
    }

    float desired_w = (m_width >= 0.0f) ? m_width : (child_size.x + pad_size.x);
    float desired_h = (m_height >= 0.0f) ? m_height : (child_size.y + pad_size.y);

    m_size = effective.constrain(Vec2{desired_w, desired_h});

    if (m_child_box) {
        if (m_alignment.has_value()) {
            Vec2 inner_sz{
                std::max(0.0f, m_size.x - pad_size.x),
                std::max(0.0f, m_size.y - pad_size.y)
            };
            Vec2 aligned = m_alignment->compute_offset(inner_sz, child_size);
            m_child_box->set_offset(Vec2{m_padding.left + aligned.x, m_padding.top + aligned.y});
        } else {
            m_child_box->set_offset(Vec2{m_padding.left, m_padding.top});
        }
    }
}

void RenderDecoratedBox::set_tactile_press(bool enabled, float press_scale, float tilt_shift) {
    const bool changed = (m_tactile_enabled != enabled);
    m_tactile_enabled = enabled;
    m_tactile_press_scale = press_scale;
    m_tactile_tilt_shift = tilt_shift;
    if (m_style) {
        m_style->set_tactile_press(enabled, press_scale, tilt_shift);
    }
    if ((enabled || m_data.pointer_reveal || m_on_click) && !m_tactile_handlers_ready) {
        setup_tactile_handlers();
    }
    if (changed) {
        mark_needs_paint();
    }
}

void RenderDecoratedBox::set_pointer_reveal(bool enabled) {
    if (m_data.pointer_reveal == enabled) return;
    m_data.pointer_reveal = enabled;
    if (enabled && !m_tactile_handlers_ready) {
        setup_tactile_handlers();
    }
    if (!enabled) {
        m_state.is_hovered = false;
        if (m_style) m_style->reset_hover();
    }
    mark_needs_paint();
}

void RenderDecoratedBox::set_on_click(std::function<void()> cb) {
    m_on_click = std::move(cb);
    m_data.has_on_click = static_cast<bool>(m_on_click);
    if (m_on_click) {
        cursor_shape = CursorShape::PointingHand;
        is_focusable = true;
        if (!m_tactile_handlers_ready) {
            setup_tactile_handlers();
        }
    } else {
        cursor_shape = CursorShape::Defer;
        is_focusable = false;
        m_state.is_hovered = false;
        if (m_style) m_style->reset_hover();
    }
}

float RenderDecoratedBox::resolve_effective_corner_radius() const noexcept {
    if (!m_concentric_inner) return m_data.corner_radius;
    Vec2 rel = m_offset;
    const RenderNode* cur = parent();
    while (cur) {
        if (auto* rb = cur->as_render_box()) {
            const float parent_r = rb->surface_corner_radius();
            if (parent_r > 0.0f) {
                const float right_gap = rb->size().x - (rel.x + m_size.x);
                const float bot_gap = rb->size().y - (rel.y + m_size.y);
                const float inset = std::max(0.0f, std::min({rel.x, rel.y, right_gap, bot_gap}));
                return concentric_radius(parent_r, inset, m_concentric_min_radius);
            }
            rel = rel + rb->offset();
        }
        cur = cur->parent();
    }
    return m_data.corner_radius;
}

void RenderDecoratedBox::paint(PaintContext& context) {
    if (m_data.pointer_reveal && !is_repaint_boundary()) {
        set_repaint_boundary(true);
    }
    const size_t pre_prims = context.recorded_primitive_count();
    const Rect base_rect = bounds();
    const float effective_r = resolve_effective_corner_radius();
    const BoxPaintResult res = active_style().paint_background(
        context, base_rect, effective_r, m_data, m_state, ThemeContext::current(), *this);
    if (res.culled) return;

    if (m_data.clip_content) {
        context.push_clip(res.paint_rect, res.eff_radius);
    }
    if (res.tactile_active) {
        const float dx = (res.paint_rect.min_x + res.paint_rect.max_x) * 0.5f - (base_rect.min_x + base_rect.max_x) * 0.5f;
        const float dy = (res.paint_rect.min_y + res.paint_rect.max_y) * 0.5f - (base_rect.min_y + base_rect.max_y) * 0.5f;
        if (std::abs(dx) > 0.001f || std::abs(dy) > 0.001f) {
            PaintContext::OffsetScope tactile_offset(context, Vec2{dx, dy});
            RenderBox::paint(context);
        } else {
            RenderBox::paint(context);
        }
    } else {
        RenderBox::paint(context);
    }
    if (m_data.clip_content) {
        context.pop_clip();
    }
    if (m_data.pointer_reveal) {
        context.register_local_widget_repaint(this, base_rect, pre_prims, context.recorded_primitive_count());
    }
}

void RenderDecoratedBox::setup_tactile_handlers() {
    m_tactile_handlers_ready = true;
    m_tactile_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return (m_tactile_enabled || static_cast<bool>(m_on_click)) && ev.button == PointerButton::Primary;
    };
    m_tactile_tap.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        active_style().on_pointer_down(ev.local_position, m_size, m_data, *this);
    };
    m_tactile_tap.on_tap = [this](const PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        active_style().on_pointer_up(m_data, *this);
        if (m_on_click) {
            m_on_click();
        }
    };
    m_tactile_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_state.is_pressed = false;
        active_style().on_pointer_cancel(m_data, *this);
    };
    add_recognizer(&m_tactile_tap);

    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (m_on_click && ev.is_down() &&
            (ev.logical_key == LogicalKey::enter || ev.logical_key == LogicalKey::space)) {
            m_on_click();
            return KeyEventResult::Handled;
        }
        return KeyEventResult::Ignored;
    };

    on_pointer_enter = [this](PointerEvent& ev) {
        m_state.is_hovered = true;
        m_state.hover_pos = ev.local_position;
        active_style().on_pointer_enter(m_data, *this);
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        if (ev.device_kind != PointerDeviceKind::Touch) {
            m_state.hover_pos = ev.local_position;
            if (m_data.pointer_reveal && !m_state.is_hovered) {
                m_state.is_hovered = true;
            }
            active_style().on_pointer_hover(ev.local_position, m_size, m_data, *this);
        }
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            active_style().on_pointer_down(ev.local_position, m_size, m_data, *this);
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (ev.button == PointerButton::Primary) {
            m_state.is_pressed = false;
            active_style().on_pointer_up(m_data, *this);
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_state.is_hovered = false;
        active_style().on_pointer_exit(m_data, *this);
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_state.is_hovered = false;
        m_state.is_pressed = false;
        active_style().on_pointer_cancel(m_data, *this);
    };
}

} // namespace ktui
