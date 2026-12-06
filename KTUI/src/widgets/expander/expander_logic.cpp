#include <ktui/widgets/expander/expander_logic.hpp>

namespace ktui {

bool RenderExpander::perform_a11y_action(const A11yAction& action) {
    if (m_data.disabled) return false;
    if (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle ||
        action.kind == A11yActionKind::Expand || action.kind == A11yActionKind::Collapse) {
        bool next = (action.kind == A11yActionKind::Expand) ? true
                  : (action.kind == A11yActionKind::Collapse) ? false : !m_data.is_expanded;
        set_expanded_value(next);
        if (m_on_expanded_changed) m_on_expanded_changed(m_data.is_expanded);
        return true;
    }
    return false;
}

InputMessageResult RenderExpander::handle_input_message(const InputMessage& msg) {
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

void RenderExpander::set_properties(const std::string& header,
                                    const std::string& subtitle,
                                    const std::string& svg_path,
                                    bool expanded,
                                    bool disabled,
                                    EdgeInsets content_padding,
                                    Fn<void(bool)> on_expanded_changed,
                                    bool compact) {
    bool relayout = (m_data.header != header || m_data.subtitle != subtitle ||
                     !(m_style_config.content_padding == content_padding) ||
                     m_style_config.compact != compact);
    m_data.header = header;
    m_data.subtitle = subtitle;
    m_data.svg_path = svg_path;
    m_data.disabled = disabled;
    m_style_config.content_padding = content_padding;
    m_on_expanded_changed = std::move(on_expanded_changed);
    m_style_config.compact = compact;

    if (!m_style) {
        m_style = StyleRegistry::create<IExpanderStyle, FluentExpanderStyle>();
    }

    if (!m_initialized) {
        m_initialized = true;
        m_data.is_expanded = expanded;
        m_style->sync_expanded(expanded, true, *this);
        relayout = true;
    } else if (m_data.is_expanded != expanded) {
        m_data.is_expanded = expanded;
        m_style->sync_expanded(expanded, false, *this);
        relayout = true;
    }

    if (relayout) mark_needs_layout();
    else mark_needs_paint();
}

void RenderExpander::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IExpanderStyle, FluentExpanderStyle>();
    }
    float w = std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 420.0f;
    w = m_constraints.constrain_width(w);
    m_header_h = m_style->header_height(m_data, m_style_config);

    float content_h = 0.0f;
    if (m_content_box) {
        const auto& pad = m_style_config.content_padding;
        float inner_w = std::max(0.0f, w - pad.horizontal());
        BoxConstraints cc;
        cc.min_width = inner_w;
        cc.max_width = inner_w;
        cc.min_height = 0.0f;
        cc.max_height = std::numeric_limits<float>::infinity();
        m_content_box->layout(cc, true);
        m_content_box->set_offset(Vec2{pad.left, m_header_h + pad.top});
        content_h = m_content_box->size().y + pad.vertical();
    }
    m_full_content_h = content_h;

    float visible_content_h = std::round(m_full_content_h * m_style->expand_progress());
    float total_h = m_header_h + visible_content_h;
    set_size(m_constraints.constrain(Vec2{w, total_h}));
}

bool RenderExpander::hit_test(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }
    const float progress = m_style ? m_style->expand_progress() : (m_data.is_expanded ? 1.0f : 0.0f);
    if (m_content_box && progress > 0.5f && local_position.y >= m_header_h) {
        PointF cp = local_position - m_content_box->offset();
        if (m_content_box->hit_test(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderExpander::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (local_position.x < 0.0f || local_position.y < 0.0f ||
        local_position.x > size().x || local_position.y > size().y) {
        return false;
    }
    const float progress = m_style ? m_style->expand_progress() : (m_data.is_expanded ? 1.0f : 0.0f);
    if (m_content_box && progress > 0.5f && local_position.y >= m_header_h) {
        PointF cp = local_position - m_content_box->offset();
        if (m_content_box->hit_test_touch(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderExpander::paint(PaintContext& ctx) {
    if (!m_style) {
        m_style = StyleRegistry::create<IExpanderStyle, FluentExpanderStyle>();
    }

    ExpanderInteractiveState state{
        .is_hovered = m_header_hovered,
        .is_pressed = m_pressed,
        .is_focused = false,
        .is_disabled = m_data.disabled,
        .pointer_in_header = m_pointer_in_header,
        .pointer_local_pos = m_pointer_local_pos
    };
    m_style->paint_frame_and_header(
        ctx, size(), m_header_h, m_full_content_h, m_data, state, m_style_config, ThemeContext::current(), *this);

    const float progress = m_style->expand_progress();
    const bool show_body = (progress > 0.005f && m_full_content_h > 0.5f);
    if (show_body && m_content_box) {
        const float w = size().x;
        const float h = size().y;
        Rect body_clip = Rect::from_xywh(1.0f, m_header_h + 1.0f,
                                         std::max(0.0f, w - 2.0f),
                                         std::max(0.0f, h - m_header_h - 2.0f));
        ctx.push_clip(body_clip, 0.0f);
        {
            PaintContext::OffsetScope scope(ctx, m_content_box->offset());
            m_content_box->paint(ctx);
        }
        ctx.pop_clip();
    }
}

void RenderExpander::setup_behavior() {
    m_header_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return !m_data.disabled && e.button == PointerButton::Primary &&
               e.local_position.y >= 0.0f && e.local_position.y <= m_header_h;
    };
    m_header_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_pressed = true;
        mark_needs_paint();
    };
    m_header_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = false;
        if (e.is_touch()) {
            m_header_hovered = false;
            m_pointer_in_header = false;
        }
        if (!m_data.disabled && e.local_position.y >= 0.0f && e.local_position.y <= m_header_h) {
            toggle();
        } else {
            mark_needs_paint();
        }
    };
    m_header_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed) {
            m_pressed = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_header_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        if (m_data.disabled) return;
        bool hh = (e.local_position.y >= 0.0f && e.local_position.y <= m_header_h);
        bool need_paint = false;
        if (hh && e.device_kind != PointerDeviceKind::Touch) {
            m_pointer_local_pos = e.local_position;
            m_pointer_in_header = true;
            if (ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal)) {
                need_paint = true;
            }
        } else if (!hh && m_pointer_in_header) {
            m_pointer_in_header = false;
            need_paint = true;
        }
        if (hh != m_header_hovered) {
            m_header_hovered = hh;
            cursor_shape = hh ? CursorShape::PointingHand : CursorShape::Defer;
            need_paint = true;
        }
        if (need_paint) mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_header_hovered || m_pressed || m_pointer_in_header) {
            m_header_hovered = false;
            m_pressed = false;
            m_pointer_in_header = false;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (m_data.disabled || e.button != PointerButton::Primary) return;
        if (e.local_position.y >= 0.0f && e.local_position.y <= m_header_h) {
            m_pressed = true;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (m_pressed) {
            m_pressed = false;
            if (e.local_position.y >= 0.0f && e.local_position.y <= m_header_h) {
                toggle();
            } else {
                mark_needs_paint();
            }
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_header_hovered || m_pressed || m_pointer_in_header) {
            m_header_hovered = false;
            m_pressed = false;
            m_pointer_in_header = false;
            cursor_shape = CursorShape::Defer;
            mark_needs_paint();
        }
    };
}

} // namespace ktui
